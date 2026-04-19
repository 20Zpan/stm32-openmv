/**
 * @file pan_osal.h
 * @brief PAN 操作系统抽象层 (OSAL) 头文件
 * @version 1.1
 * 
 * 封装 FreeRTOS 常用 API，提供统一接口。
 */

#ifndef PAN_OSAL_H
#define PAN_OSAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* 使用 STM32 Arduino 官方推荐的 FreeRTOS 头文件 */
#include <STM32FreeRTOS.h>

/*============================================================================
 * 类型重定义
 *============================================================================*/

/**
 * @brief PAN 任务函数原型
 */
typedef void (*PAN_TaskFunction_t)(void *pvParameters);

/**
 * @brief PAN 队列句柄
 */
typedef QueueHandle_t PAN_QueueHandle_t;

/**
 * @brief PAN 信号量句柄
 */
typedef SemaphoreHandle_t PAN_SemaphoreHandle_t;

/**
 * @brief PAN 互斥量句柄
 */
typedef SemaphoreHandle_t PAN_MutexHandle_t;

/*============================================================================
 * 任务管理接口
 *============================================================================*/

/**
 * @brief 创建 FreeRTOS 任务
 * 
 * @param pxTaskCode   任务函数指针
 * @param pcName       任务名称（字符串）
 * @param usStackDepth 任务栈深度（字，通常为 4 字节）
 * @param pvParameters 传递给任务函数的参数
 * @param uxPriority   任务优先级（数值越大优先级越高）
 * @param pxCreatedTask 用于返回创建的任务句柄，可为 NULL
 * @return true  创建成功
 * @return false 创建失败（如堆栈不足）
 */
bool PAN_TaskCreate(PAN_TaskFunction_t pxTaskCode,
                    const char *pcName,
                    uint16_t usStackDepth,
                    void *pvParameters,
                    UBaseType_t uxPriority,
                    TaskHandle_t *pxCreatedTask);

/**
 * @brief 延迟当前任务若干毫秒
 * 
 * @param ms 延迟时间（毫秒）
 */
void PAN_DelayMs(uint32_t ms);

/**
 * @brief 获取当前任务句柄
 * 
 * @return TaskHandle_t 当前任务句柄
 */
TaskHandle_t PAN_TaskGetCurrent(void);

/*============================================================================
 * 队列管理接口
 *============================================================================*/

/**
 * @brief 创建消息队列
 * 
 * @param uxQueueLength 队列最大长度（条目数）
 * @param uxItemSize    每个条目的字节数
 * @param pxQueue       用于返回创建的队列句柄
 * @return true  创建成功
 * @return false 创建失败
 */
bool PAN_QueueCreate(uint8_t uxQueueLength,
                     uint8_t uxItemSize,
                     PAN_QueueHandle_t *pxQueue);

/**
 * @brief 向队列发送消息（阻塞等待）
 * 
 * @param xQueue         队列句柄
 * @param pvItemToQueue  指向要发送数据的指针
 * @param xTicksToWait   等待最大时间（tick），portMAX_DELAY 表示无限等待
 * @return true  发送成功
 * @return false 发送超时或失败
 */
bool PAN_QueueSend(PAN_QueueHandle_t xQueue,
                   const void *pvItemToQueue,
                   TickType_t xTicksToWait);

/**
 * @brief 从队列接收消息（阻塞等待）
 * 
 * @param xQueue       队列句柄
 * @param pvBuffer     接收缓冲区指针
 * @param xTicksToWait 等待最大时间（tick），portMAX_DELAY 表示无限等待
 * @return true  接收成功
 * @return false 接收超时或失败
 */
bool PAN_QueueReceive(PAN_QueueHandle_t xQueue,
                      void *pvBuffer,
                      TickType_t xTicksToWait);

/*============================================================================
 * 信号量管理接口
 *============================================================================*/

/**
 * @brief 创建二值信号量
 * 
 * @param pxSemaphore 用于返回创建的信号量句柄
 * @return true  创建成功
 * @return false 创建失败
 */
bool PAN_SemaphoreCreateBinary(PAN_SemaphoreHandle_t *pxSemaphore);

/**
 * @brief 获取（等待）二值信号量
 * 
 * @param xSemaphore   信号量句柄
 * @param xTicksToWait 等待最大时间（tick），portMAX_DELAY 表示无限等待
 * @return true  获取成功
 * @return false 获取超时
 */
bool PAN_SemaphoreTake(PAN_SemaphoreHandle_t xSemaphore,
                       TickType_t xTicksToWait);

/**
 * @brief 释放（给出）二值信号量
 * 
 * @param xSemaphore 信号量句柄
 * @return true  释放成功
 * @return false 释放失败（如信号量无效）
 */
bool PAN_SemaphoreGive(PAN_SemaphoreHandle_t xSemaphore);

/*============================================================================
 * 互斥量管理接口
 *============================================================================*/

/**
 * @brief 创建互斥量
 * 
 * @param pxMutex 用于返回创建的互斥量句柄
 * @return true  创建成功
 * @return false 创建失败
 */
bool PAN_MutexCreate(PAN_MutexHandle_t *pxMutex);

/**
 * @brief 获取互斥量（加锁）
 * 
 * @param xMutex       互斥量句柄
 * @param xTicksToWait 等待最大时间（tick）
 * @return true  获取成功
 * @return false 获取超时
 */
bool PAN_MutexTake(PAN_MutexHandle_t xMutex, TickType_t xTicksToWait);

/**
 * @brief 释放互斥量（解锁）
 * 
 * @param xMutex 互斥量句柄
 * @return true  释放成功
 * @return false 释放失败
 */
bool PAN_MutexGive(PAN_MutexHandle_t xMutex);

/*============================================================================
 * 内存管理接口
 *============================================================================*/

/**
 * @brief 动态分配内存（封装 pvPortMalloc）
 * 
 * @param size 要分配的字节数
 * @return void* 指向分配内存的指针，若分配失败则返回 NULL
 */
void *PAN_Malloc(size_t size);

/**
 * @brief 释放动态分配的内存（封装 vPortFree）
 * 
 * @param ptr 指向要释放内存的指针，若为 NULL 则无操作
 */
void PAN_Free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif /* PAN_OSAL_H */