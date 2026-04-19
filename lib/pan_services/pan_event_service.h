/**
 * @file pan_event_service.h
 * @brief PAN 内部事件系统服务
 * @version 1.0
 * 
 * 提供基于队列的事件分发机制，解耦模块间通信。
 */

#ifndef PAN_EVENT_SERVICE_H
#define PAN_EVENT_SERVICE_H

#include <stdint.h>
#include <stdbool.h>
#include "pan_osal.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * 事件定义
 *============================================================================*/

/**
 * @brief 系统事件类型枚举
 */
typedef enum {
    PAN_EVENT_NONE = 0,
    PAN_EVENT_KEY,              /* 按键事件，数据为 PAN_KeyEventMsg_t */
    PAN_EVENT_MODE_CHANGED,     /* 模式切换，数据为 uint8_t mode */
    PAN_EVENT_POINT_SAVED,      /* 点位保存，数据为 uint8_t index */
    PAN_EVENT_TRACKING_START,   /* 追踪开始 */
    PAN_EVENT_TRACKING_STOP,    /* 追踪停止 */
    PAN_EVENT_EMERGENCY_RESET,  /* 紧急复位 */
    PAN_EVENT_MAX
} PAN_EventType_t;

/**
 * @brief 通用事件消息结构
 */
typedef struct {
    PAN_EventType_t type;
    union {
        uint32_t    u32;
        int32_t     i32;
        void       *ptr;
    } data;
} PAN_EventMsg_t;

/*============================================================================
 * 公共接口
 *============================================================================*/

/**
 * @brief 初始化事件服务，创建事件队列
 * @return true  成功
 * @return false 失败
 */
bool PAN_EventService_Init(void);

/**
 * @brief 发送事件到系统事件队列
 * @param pEvent 事件消息指针
 * @param timeout 等待超时时间（tick），0 为非阻塞
 * @return true  发送成功
 * @return false 发送失败（队列满）
 */
bool PAN_EventService_Post(const PAN_EventMsg_t *pEvent, TickType_t timeout);

/**
 * @brief 从系统事件队列获取事件（阻塞）
 * @param pEvent 输出事件消息
 * @param timeout 等待超时时间
 * @return true  获取成功
 * @return false 超时
 */
bool PAN_EventService_Receive(PAN_EventMsg_t *pEvent, TickType_t timeout);

#ifdef __cplusplus
}
#endif

#endif /* PAN_EVENT_SERVICE_H */