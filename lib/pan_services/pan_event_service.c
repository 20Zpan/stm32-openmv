/**
 * @file pan_event_service.c
 * @brief PAN 事件服务实现
 */

#include "pan_event_service.h"

/*============================================================================
 * 内部变量
 *============================================================================*/

static PAN_QueueHandle_t s_eventQueue = NULL;

/*============================================================================
 * 公共接口实现
 *============================================================================*/

bool PAN_EventService_Init(void)
{
    return PAN_QueueCreate(32, sizeof(PAN_EventMsg_t), &s_eventQueue);
}

bool PAN_EventService_Post(const PAN_EventMsg_t *pEvent, TickType_t timeout)
{
    if (s_eventQueue == NULL || pEvent == NULL) return false;
    return PAN_QueueSend(s_eventQueue, pEvent, timeout);
}

bool PAN_EventService_Receive(PAN_EventMsg_t *pEvent, TickType_t timeout)
{
    if (s_eventQueue == NULL || pEvent == NULL) return false;
    return PAN_QueueReceive(s_eventQueue, pEvent, timeout);
}