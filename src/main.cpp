/**
 * @file main.cpp
 * @brief PAN 项目 STM32 固件入口
 * 
 * 遵循分层架构，仅调用 BSP/OSAL 初始化和应用层初始化。
 */

#include <Arduino.h>
#include "pan_osal.h"
#include "pan_app_fsm.h"
#include "pan_bsp.h"

//// BSP 初始化（调用 Arduino 库初始化）
//static void PAN_BSP_Init(void) {
//    // Wire.begin() 等已在各服务内部完成，此处可留空或放置额外硬件初始化
//}

void setup() {
    // BSP 层初始化
    PAN_BSP_Init();

    // 启动 FreeRTOS 调度器前初始化应用层
    PAN_App_Init();

    // 启动调度器
    vTaskStartScheduler();
}



void loop() {
    // 不应执行到这里
}