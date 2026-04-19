/**
 * @file pan_bsp.h
 * @brief PAN 项目板级支持包（BSP）头文件
 * @version 1.0
 */

#ifndef PAN_BSP_H
#define PAN_BSP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/*============================ 引脚定义 ============================*/

// 串口 (UART3: 用于与 OpenMV 通信)
#define PAN_BSP_UART_NUM        3
#define PAN_BSP_UART_TX_PIN     PB10   // 对应 UART3 TX
#define PAN_BSP_UART_RX_PIN     PB11   // 对应 UART3 RX
#define PAN_BSP_UART_BAUDRATE   115200

// I2C (用于 OLED 显示屏)
#define PAN_BSP_I2C_NUM         1      // I2C1
#define PAN_BSP_I2C_SDA_PIN     PB7
#define PAN_BSP_I2C_SCL_PIN     PB6
#define PAN_BSP_OLED_ADDR       0x3C   // 常见 SSD1306 地址

// 舵机 PWM 引脚 (使用 Servo 库，引脚需支持硬件 PWM)
#define PAN_BSP_SERVO1_PIN      PA0    // 水平舵机 (X轴)
#define PAN_BSP_SERVO2_PIN      PA1    // 垂直舵机 (Y轴)

// 按键引脚 (低电平有效，内部上拉)
#define PAN_BSP_KEY_UP_PIN      PA2
#define PAN_BSP_KEY_DOWN_PIN    PA3
#define PAN_BSP_KEY_LEFT_PIN    PA4
#define PAN_BSP_KEY_RIGHT_PIN   PA5
#define PAN_BSP_KEY_SAVE_PIN    PA6
#define PAN_BSP_KEY_RUN_PIN     PA7
#define PAN_BSP_KEY_MODE_PIN    PB0
#define PAN_BSP_KEY_RESET_PIN   PB1

/*============================ 对外接口 ============================*/

/**
 * @brief 初始化板级所有硬件
 * @note 调用 Arduino 库函数完成以下初始化：
 *       - 串口 (UART)
 *       - I2C (OLED)
 *       - 舵机 PWM 引脚 (由 Servo 库后续 attach)
 *       - 按键 GPIO (输入模式，启用内部上拉)
 */
void PAN_BSP_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* PAN_BSP_H */