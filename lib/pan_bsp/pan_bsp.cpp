/**
 * @file pan_bsp.c
 * @brief PAN 项目板级支持包（BSP）实现
 */

#include "pan_bsp.h"

// Arduino 核心库
#include <Arduino.h>

// 硬件外设库
#include <Wire.h>          // I2C
#include <HardwareSerial.h> // 串口

// 注意：Servo.h 在服务层才会被显式包含，BSP 层仅配置引脚模式
// 但为了确保 PWM 引脚输出能力，可以设置为 OUTPUT（Servo 库会接管）
#include <Servo.h>

void PAN_BSP_Init(void)
{
    // ---------- 1. 串口初始化 ----------
    // 使用 UART3 (PB10/PB11)，波特率 115200
    Serial3.begin(PAN_BSP_UART_BAUDRATE);
    // 可选：设置超时时间（ms）
    Serial3.setTimeout(10);

    // ---------- 2. I2C 初始化 (OLED) ----------
    Wire.begin(PAN_BSP_I2C_SDA_PIN, PAN_BSP_I2C_SCL_PIN);
    Wire.setClock(400000);  // 400kHz 快速模式

    // ---------- 3. 舵机 PWM 引脚预备 ----------
    // 舵机控制由 Servo 库在服务层进行 attach()，此处仅将引脚设为 OUTPUT
    // 避免引脚悬空导致舵机抖动
    pinMode(PAN_BSP_SERVO1_PIN, OUTPUT);
    pinMode(PAN_BSP_SERVO2_PIN, OUTPUT);
    // 输出一个低电平，使舵机保持初始位置（后续 attach 会覆盖）
    digitalWrite(PAN_BSP_SERVO1_PIN, LOW);
    digitalWrite(PAN_BSP_SERVO2_PIN, LOW);

    // ---------- 4. 按键 GPIO 初始化 ----------
    // 所有按键使用输入模式，启用内部上拉电阻（低电平触发）
    pinMode(PAN_BSP_KEY_UP_PIN,      INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_DOWN_PIN,    INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_LEFT_PIN,    INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_RIGHT_PIN,   INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_SAVE_PIN,    INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_RUN_PIN,     INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_MODE_PIN,    INPUT_PULLUP);
    pinMode(PAN_BSP_KEY_RESET_PIN,   INPUT_PULLUP);

    // ---------- 5. 其他可选初始化 ----------
    // 可添加 LED 指示灯、蜂鸣器等，按需扩展
}