/**
 * @file pan_protocol_service.h
 * @brief PAN 协议服务头文件
 */

#ifndef PAN_PROTOCOL_SERVICE_H
#define PAN_PROTOCOL_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 协议帧接收回调函数类型
 * @param cmd  命令字
 * @param data 数据域指针
 * @param len  数据长度
 */
typedef void (*PAN_ProtocolCallback_t)(uint8_t cmd, uint8_t *data, uint8_t len);

/**
 * @brief 初始化协议服务（UART、接收任务）
 * @return true 成功，false 失败
 */
bool PAN_ProtocolService_Init(void);

/**
 * @brief 设置接收回调函数
 * @param cb 回调函数指针
 */
void PAN_ProtocolService_SetCallback(PAN_ProtocolCallback_t cb);

/**
 * @brief 发送一帧数据
 * @param cmd  命令字
 * @param data 数据域指针
 * @param len  数据长度
 * @return true 发送成功，false 失败
 */
bool PAN_ProtocolService_SendFrame(uint8_t cmd, uint8_t *data, uint8_t len);

/**
 * @brief 协议接收任务（由 OS 调度，不应由用户直接调用）
 * @param pvParameters 任务参数
 */
void PAN_ProtocolService_Task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* PAN_PROTOCOL_SERVICE_H */