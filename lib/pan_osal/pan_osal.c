/**
 * @file pan_osal.c
 * @brief PAN 操作系统抽象层 (OSAL) 实现
 * @version 1.1
 */

#include "pan_osal.h"

/*============================================================================
 * 任务管理实现
 *============================================================================*/

bool PAN_TaskCreate(PAN_TaskFunction_t pxTaskCode,
                    const char *pcName,
                    uint16_t usStackDepth,
                    void *pvParameters,
                    UBaseType_t uxPriority,
                    TaskHandle_t *pxCreatedTask)
{
    BaseType_t ret = xTaskCreate(pxTaskCode,
                                 pcName,
                                 usStackDepth,
                                 pvParameters,
                                 uxPriority,
                                 pxCreatedTask);
    return (ret == pdPASS);
}

void PAN_DelayMs(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

TaskHandle_t PAN_TaskGetCurrent(void)
{
    return xTaskGetCurrentTaskHandle();
}

/*============================================================================
 * 队列管理实现
 *============================================================================*/

bool PAN_QueueCreate(uint8_t uxQueueLength,
                     uint8_t uxItemSize,
                     PAN_QueueHandle_t *pxQueue)
{
    QueueHandle_t q = xQueueCreate(uxQueueLength, uxItemSize);
    if (q != NULL && pxQueue != NULL) {
        *pxQueue = q;
        return true;
    }
    return false;
}

bool PAN_QueueSend(PAN_QueueHandle_t xQueue,
                   const void *pvItemToQueue,
                   TickType_t xTicksToWait)
{
    BaseType_t ret = xQueueSend(xQueue, pvItemToQueue, xTicksToWait);
    return (ret == pdPASS);
}

bool PAN_QueueReceive(PAN_QueueHandle_t xQueue,
                      void *pvBuffer,
                      TickType_t xTicksToWait)
{
    BaseType_t ret = xQueueReceive(xQueue, pvBuffer, xTicksToWait);
    return (ret == pdPASS);
}

/*============================================================================
 * 信号量管理实现
 *============================================================================*/

bool PAN_SemaphoreCreateBinary(PAN_SemaphoreHandle_t *pxSemaphore)
{
    SemaphoreHandle_t sem = xSemaphoreCreateBinary();
    if (sem != NULL && pxSemaphore != NULL) {
        *pxSemaphore = sem;
        return true;
    }
    return false;
}

bool PAN_SemaphoreTake(PAN_SemaphoreHandle_t xSemaphore,
                       TickType_t xTicksToWait)
{
    BaseType_t ret = xSemaphoreTake(xSemaphore, xTicksToWait);
    return (ret == pdPASS);
}

bool PAN_SemaphoreGive(PAN_SemaphoreHandle_t xSemaphore)
{
    BaseType_t ret = xSemaphoreGive(xSemaphore);
    return (ret == pdPASS);
}

/*============================================================================
 * 互斥量管理实现
 *============================================================================*/

bool PAN_MutexCreate(PAN_MutexHandle_t *pxMutex)
{
    SemaphoreHandle_t mutex = xSemaphoreCreateMutex();
    if (mutex != NULL && pxMutex != NULL) {
        *pxMutex = mutex;
        return true;
    }
    return false;
}

bool PAN_MutexTake(PAN_MutexHandle_t xMutex, TickType_t xTicksToWait)
{
    BaseType_t ret = xSemaphoreTake(xMutex, xTicksToWait);
    return (ret == pdPASS);
}

bool PAN_MutexGive(PAN_MutexHandle_t xMutex)
{
    BaseType_t ret = xSemaphoreGive(xMutex);
    return (ret == pdPASS);
}

/*============================================================================
 * 内存管理实现（新增）
 *============================================================================*/

void *PAN_Malloc(size_t size)
{
    return pvPortMalloc(size);
}

void PAN_Free(void *ptr)
{
    /* vPortFree 内部会检查 NULL，但为了明确，仍可加判断 */
    if (ptr != NULL) {
        vPortFree(ptr);
    }
}