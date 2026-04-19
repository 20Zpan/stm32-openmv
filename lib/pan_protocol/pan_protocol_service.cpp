/**
 * @file pan_protocol_service.c
 * @brief PAN 串口协议服务实现
 * @version 1.0
 * 
 * 职责：
 * - 初始化 UART 外设 (通过 BSP)
 * - 提供帧打包与发送接口
 * - 运行独立接收任务，完成帧同步、校验与解析
 * - 通过回调函数将有效帧通知上层
 */

#include "pan_protocol_service.h"
#include "pan_osal.h"
#include "pan_bsp.h"
#include <Arduino.h>                // 提供 Serial 对象 (基于 UART)
#include <string.h>

/*============================================================================
 * 内部常量与宏
 *============================================================================*/

#define PAN_FRAME_HEADER1       0xAA    ///< 帧头第一字节
#define PAN_FRAME_HEADER2       0x55    ///< 帧头第二字节
#define PAN_FRAME_MIN_LEN       5       ///< 最小帧长度：头(2)+cmd(1)+len(1)+chk(1)

#define PAN_UART_OBJ            Serial3 ///< 映射到 UART3 (与 OpenMV 通信)

/*============================================================================
 * 内部数据结构
 *============================================================================*/

/**
 * @brief 接收状态机状态
 */
typedef enum {
    RX_STATE_WAIT_HEADER1,          ///< 等待帧头 0xAA
    RX_STATE_WAIT_HEADER2,          ///< 等待帧头 0x55
    RX_STATE_WAIT_CMD,              ///< 等待命令字
    RX_STATE_WAIT_LEN,              ///< 等待数据长度
    RX_STATE_READ_DATA,             ///< 读取数据域
    RX_STATE_WAIT_CHECKSUM          ///< 等待校验和
} PAN_RxState_t;

/**
 * @brief 接收上下文（包含状态机及缓冲区）
 */
typedef struct {
    PAN_RxState_t state;            ///< 当前解析状态
    uint8_t cmd;                    ///< 当前帧的命令字
    uint8_t data_len;               ///< 当前帧数据长度
    uint8_t data_buf[256];          ///< 数据域缓冲区（最大 255 字节）
    uint8_t data_index;             ///< 已接收数据字节数
    uint8_t checksum_calc;          ///< 实时计算的校验和
} PAN_RxContext_t;

/*============================================================================
 * 静态变量
 *============================================================================*/

static PAN_ProtocolCallback_t s_callback = NULL;    ///< 用户回调函数
static PAN_RxContext_t s_rx_ctx;                    ///< 接收上下文
static TaskHandle_t s_task_handle = NULL;           ///< 协议服务任务句柄

/*============================================================================
 * 内部辅助函数声明
 *============================================================================*/

static void process_rx_byte(uint8_t byte);
static void frame_received(uint8_t cmd, const uint8_t *data, uint8_t len);
static uint8_t calculate_checksum(uint8_t cmd, uint8_t len, const uint8_t *data);

/*============================================================================
 * 对外接口实现
 *============================================================================*/

/**
 * @brief 初始化协议服务
 * @return true  成功
 * @return false 失败（队列或任务创建失败）
 */
bool PAN_ProtocolService_Init(void)
{
    /* UART 初始化由 BSP 层完成，此处仅确认串口对象可用 */
    PAN_UART_OBJ.begin(PAN_BSP_UART_BAUDRATE);
    while (!PAN_UART_OBJ) {
        PAN_DelayMs(10);
    }

    /* 初始化接收状态机 */
    memset(&s_rx_ctx, 0, sizeof(s_rx_ctx));
    s_rx_ctx.state = RX_STATE_WAIT_HEADER1;

    /* 创建接收解析任务 */
    if (!PAN_TaskCreate(PAN_ProtocolService_Task,
                        "PAN_Proto",
                        256,               /* 栈深度，单位字 (通常 4 字节) */
                        NULL,
                        2,                 /* 优先级中 */
                        &s_task_handle)) {
        return false;
    }

    return true;
}

/**
 * @brief 设置帧接收回调函数
 * @param cb 回调函数指针，可为 NULL 注销回调
 */
void PAN_ProtocolService_SetCallback(PAN_ProtocolCallback_t cb)
{
    s_callback = cb;
}

/**
 * @brief 发送一帧数据
 * @param cmd  命令字
 * @param data 数据域指针（可为 NULL）
 * @param len  数据长度（字节）
 * @return true  发送成功
 * @return false 参数无效或发送失败
 */
bool PAN_ProtocolService_SendFrame(uint8_t cmd, uint8_t *data, uint8_t len)
{
    if (len > 0 && data == NULL) {
        return false;
    }

    uint8_t frame[5 + len];  // 头(2) + cmd(1) + len(1) + data(N) + chk(1)
    uint8_t idx = 0;

    /* 组装帧 */
    frame[idx++] = PAN_FRAME_HEADER1;
    frame[idx++] = PAN_FRAME_HEADER2;
    frame[idx++] = cmd;
    frame[idx++] = len;

    if (len > 0) {
        memcpy(&frame[idx], data, len);
        idx += len;
    }

    /* 计算并填充校验和 */
    uint8_t checksum = calculate_checksum(cmd, len, data);
    frame[idx++] = checksum;

    /* 通过 UART 发送 */
    size_t written = PAN_UART_OBJ.write(frame, idx);
    PAN_UART_OBJ.flush();  // 等待发送完成

    return (written == idx);
}

/*============================================================================
 * 接收解析任务（独立 FreeRTOS 任务）
 *============================================================================*/

/**
 * @brief 协议接收任务
 * @param pvParameters 未使用
 */
void PAN_ProtocolService_Task(void *pvParameters)
{
    (void)pvParameters;

    for (;;) {
        /* 检查 UART 是否有数据，若有则逐个字节处理 */
        while (PAN_UART_OBJ.available() > 0) {
            uint8_t byte = PAN_UART_OBJ.read();
            process_rx_byte(byte);
        }

        /* 避免忙等待，让出 CPU */
        PAN_DelayMs(5);
    }
}

/*============================================================================
 * 内部函数实现
 *============================================================================*/

/**
 * @brief 处理接收到的单个字节，推进状态机
 * @param byte 接收到的字节
 */
static void process_rx_byte(uint8_t byte)
{
    switch (s_rx_ctx.state) {
        case RX_STATE_WAIT_HEADER1:
            if (byte == PAN_FRAME_HEADER1) {
                s_rx_ctx.state = RX_STATE_WAIT_HEADER2;
            }
            /* 非帧头字节直接丢弃 */
            break;

        case RX_STATE_WAIT_HEADER2:
            if (byte == PAN_FRAME_HEADER2) {
                s_rx_ctx.state = RX_STATE_WAIT_CMD;
            } else {
                /* 帧头错误，回退到等待第一个帧头 */
                s_rx_ctx.state = RX_STATE_WAIT_HEADER1;
            }
            break;

        case RX_STATE_WAIT_CMD:
            s_rx_ctx.cmd = byte;
            /* 初始化校验和计算（包含 cmd） */
            s_rx_ctx.checksum_calc = byte;
            s_rx_ctx.state = RX_STATE_WAIT_LEN;
            break;

        case RX_STATE_WAIT_LEN:
            s_rx_ctx.data_len = byte;
            s_rx_ctx.checksum_calc += byte;
            s_rx_ctx.data_index = 0;

            if (s_rx_ctx.data_len == 0) {
                /* 无数据域，直接进入等待校验和状态 */
                s_rx_ctx.state = RX_STATE_WAIT_CHECKSUM;
            } else {
                s_rx_ctx.state = RX_STATE_READ_DATA;
            }
            break;

        case RX_STATE_READ_DATA:
            /* 存储数据并更新校验和 */
            s_rx_ctx.data_buf[s_rx_ctx.data_index] = byte;
            s_rx_ctx.checksum_calc += byte;
            s_rx_ctx.data_index++;

            if (s_rx_ctx.data_index >= s_rx_ctx.data_len) {
                s_rx_ctx.state = RX_STATE_WAIT_CHECKSUM;
            }
            break;

        case RX_STATE_WAIT_CHECKSUM:
        {
            uint8_t received_checksum = byte;
            uint8_t calc_low8 = s_rx_ctx.checksum_calc;  /* 累加和低 8 位即为校验值 */

            if (received_checksum == calc_low8) {
                /* 校验通过，帧接收完成 */
                frame_received(s_rx_ctx.cmd, s_rx_ctx.data_buf, s_rx_ctx.data_len);
            }
            /* 无论校验是否通过，均重置状态机以接收下一帧 */
            s_rx_ctx.state = RX_STATE_WAIT_HEADER1;
            break;
        }

        default:
            /* 异常状态，重置 */
            s_rx_ctx.state = RX_STATE_WAIT_HEADER1;
            break;
    }
}

/**
 * @brief 完整帧接收后的处理：调用用户回调
 * @param cmd  命令字
 * @param data 数据指针
 * @param len  数据长度
 */
static void frame_received(uint8_t cmd, const uint8_t *data, uint8_t len)
{
    if (s_callback != NULL) {
        s_callback(cmd, (uint8_t *)data, len);
    }
}

/**
 * @brief 计算校验和（累加和低 8 位）
 * @param cmd  命令字
 * @param len  数据长度
 * @param data 数据指针（可为 NULL）
 * @return 校验和字节
 */
static uint8_t calculate_checksum(uint8_t cmd, uint8_t len, const uint8_t *data)
{
    uint16_t sum = cmd + len;

    for (uint8_t i = 0; i < len; i++) {
        sum += data[i];
    }

    return (uint8_t)(sum & 0xFF);
}