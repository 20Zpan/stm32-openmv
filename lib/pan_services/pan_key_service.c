/**
 * @file pan_key_service.c
 * @brief PAN 按键服务实现
 * @version 1.1
 * 
 * 修改说明：
 * - 在按键事件发生时，除内部队列外，同时向全局事件服务发送 PAN_EVENT_KEY 事件。
 * - 事件数据使用动态内存分配，应用层需在处理后调用 vPortFree 释放。
 */

#include "pan_key_service.h"
#include "pan_osal.h"
#include "pan_bsp.h"
#include "pan_event_service.h"   // 新增：接入全局事件服务
#include <Arduino.h>

/*============================================================================
 * 内部配置
 *============================================================================*/

#define KEY_SCAN_INTERVAL_MS    20      /* 扫描周期 20ms */
#define DEBOUNCE_COUNT          2       /* 消抖次数（连续相同电平次数） */
#define LONG_PRESS_TIME_MS      800     /* 长按判定时间 */

/*============================================================================
 * 内部数据结构
 *============================================================================*/

typedef struct {
    uint8_t         pin;
    PAN_KeyId_t     id;
    uint8_t         debounce_cnt;       /* 当前电平保持计数 */
    uint8_t         last_state;         /* 上次稳定状态（0/1） */
    uint32_t        press_start_ms;     /* 按下时刻毫秒时间戳 */
    bool            long_pressed_flag;  /* 是否已触发过长按 */
} PAN_KeyInfo_t;

static PAN_KeyInfo_t s_keys[PAN_KEY_MAX] = {
    { PAN_BSP_KEY_UP_PIN,    PAN_KEY_UP,    0, 1, 0, false },
    { PAN_BSP_KEY_DOWN_PIN,  PAN_KEY_DOWN,  0, 1, 0, false },
    { PAN_BSP_KEY_LEFT_PIN,  PAN_KEY_LEFT,  0, 1, 0, false },
    { PAN_BSP_KEY_RIGHT_PIN, PAN_KEY_RIGHT, 0, 1, 0, false },
    { PAN_BSP_KEY_SAVE_PIN,  PAN_KEY_SAVE,  0, 1, 0, false },
    { PAN_BSP_KEY_RUN_PIN,   PAN_KEY_RUN,   0, 1, 0, false },
    { PAN_BSP_KEY_MODE_PIN,  PAN_KEY_MODE,  0, 1, 0, false },
    { PAN_BSP_KEY_RESET_PIN, PAN_KEY_RESET, 0, 1, 0, false }
};

static PAN_QueueHandle_t s_eventQueue = NULL;

/*============================================================================
 * 内部函数声明
 *============================================================================*/

static void pan_key_notify_event(PAN_KeyId_t id, PAN_KeyEvent_t event);

/*============================================================================
 * 内部函数实现
 *============================================================================*/

/**
 * @brief 通知按键事件（内部队列 + 全局事件服务）
 */
static void pan_key_notify_event(PAN_KeyId_t id, PAN_KeyEvent_t event)
{
    /* 1. 发送到按键服务内部队列（供 PAN_KeyService_GetEvent 使用） */
    if (s_eventQueue != NULL) {
        PAN_KeyEventMsg_t msg = { id, event };
        PAN_QueueSend(s_eventQueue, &msg, 0);
    }

    /* 2. 转发到全局事件服务（供 PAN_EventService_Receive 使用） */
    PAN_KeyEventMsg_t *pMsg = (PAN_KeyEventMsg_t *)pvPortMalloc(sizeof(PAN_KeyEventMsg_t));
    if (pMsg != NULL) {
        pMsg->keyId = id;
        pMsg->event = event;

        PAN_EventMsg_t eventMsg = {
            .type = PAN_EVENT_KEY,
            .data.ptr = pMsg
        };

        if (!PAN_EventService_Post(&eventMsg, 0)) {
            /* 发送失败（队列满），释放内存避免泄漏 */
            vPortFree(pMsg);
        }
    }
}

/*============================================================================
 * 公共接口实现
 *============================================================================*/

bool PAN_KeyService_Init(void)
{
    /* 配置按键引脚 */
    for (int i = 0; i < PAN_KEY_MAX; i++) {
        pinMode(s_keys[i].pin, INPUT_PULLUP);
        s_keys[i].last_state = digitalRead(s_keys[i].pin);
    }

    /* 创建内部事件队列 */
    if (!PAN_QueueCreate(16, sizeof(PAN_KeyEventMsg_t), &s_eventQueue)) {
        return false;
    }

    /* 创建按键扫描任务 */
    if (!PAN_TaskCreate(PAN_KeyService_Task, "KeySvc", 256, NULL, 2, NULL)) {
        return false;
    }

    return true;
}

PAN_KeyEvent_t PAN_KeyService_GetEvent(PAN_KeyId_t *pKeyId)
{
    PAN_KeyEventMsg_t msg;
    if (s_eventQueue == NULL) return PAN_KEY_EVENT_NONE;

    if (PAN_QueueReceive(s_eventQueue, &msg, 0)) {
        *pKeyId = msg.keyId;
        return msg.event;
    }
    return PAN_KEY_EVENT_NONE;
}

void PAN_KeyService_Task(void *pvParameters)
{
    (void)pvParameters;
    TickType_t lastWakeTime = xTaskGetTickCount();

    while (1) {
        uint32_t now = millis();

        for (int i = 0; i < PAN_KEY_MAX; i++) {
            PAN_KeyInfo_t *pKey = &s_keys[i];
            uint8_t raw_state = digitalRead(pKey->pin); /* 低电平有效：0表示按下 */

            /* 消抖处理 */
            if (raw_state == pKey->last_state) {
                pKey->debounce_cnt = 0;
            } else {
                pKey->debounce_cnt++;
                if (pKey->debounce_cnt >= DEBOUNCE_COUNT) {
                    /* 状态变化确认 */
                    uint8_t new_state = raw_state;
                    pKey->last_state = new_state;
                    pKey->debounce_cnt = 0;

                    if (new_state == 0) { /* 按下 */
                        pKey->press_start_ms = now;
                        pKey->long_pressed_flag = false;
                    } else { /* 释放 */
                        if (!pKey->long_pressed_flag) {
                            /* 未触发过长按 -> 短按事件 */
                            pan_key_notify_event(pKey->id, PAN_KEY_EVENT_PRESS);
                        }
                        /* 可选：发送释放事件 */
                        pan_key_notify_event(pKey->id, PAN_KEY_EVENT_RELEASE);
                    }
                }
            }

            /* 长按检测（仅当按键保持按下状态） */
            if (pKey->last_state == 0 && !pKey->long_pressed_flag) {
                if ((now - pKey->press_start_ms) >= LONG_PRESS_TIME_MS) {
                    pKey->long_pressed_flag = true;
                    pan_key_notify_event(pKey->id, PAN_KEY_EVENT_LONG_PRESS);
                }
            }
        }

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(KEY_SCAN_INTERVAL_MS));
    }
}