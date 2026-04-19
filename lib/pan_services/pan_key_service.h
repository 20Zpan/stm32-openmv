/**
 * @file pan_key_service.h
 * @brief PAN 按键服务头文件
 * @version 1.0
 * 
 * 负责按键扫描、消抖、长按/短按识别，将按键事件转换为内部事件通知。
 */

#ifndef PAN_KEY_SERVICE_H
#define PAN_KEY_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * 类型定义
 *============================================================================*/

/**
 * @brief 按键 ID 枚举
 */
typedef enum {
    PAN_KEY_NONE = 0,
    PAN_KEY_UP,         /* 方向上 */
    PAN_KEY_DOWN,       /* 方向下 */
    PAN_KEY_LEFT,       /* 方向左 */
    PAN_KEY_RIGHT,      /* 方向右 */
    PAN_KEY_SAVE,       /* 保存键（长按保存，短按切换点位） */
    PAN_KEY_RUN,        /* 运行键（短按启动/长按停止） */
    PAN_KEY_MODE,       /* 模式切换键 */
    PAN_KEY_RESET,      /* 紧急复位键 */
    PAN_KEY_MAX
} PAN_KeyId_t;

/**
 * @brief 按键事件类型
 */
typedef enum {
    PAN_KEY_EVENT_NONE = 0,
    PAN_KEY_EVENT_PRESS,        /* 短按（按下后释放） */
    PAN_KEY_EVENT_LONG_PRESS,   /* 长按（按下持续时间超过阈值） */
    PAN_KEY_EVENT_RELEASE       /* 按键释放（可选） */
} PAN_KeyEvent_t;

/**
 * @brief 按键事件结构体（用于事件队列传递）
 */
typedef struct {
    PAN_KeyId_t     keyId;
    PAN_KeyEvent_t  event;
} PAN_KeyEventMsg_t;

/*============================================================================
 * 公共接口
 *============================================================================*/

/**
 * @brief 初始化按键服务
 * @note 配置所有按键引脚为输入上拉模式，创建扫描任务。
 * @return true  初始化成功
 * @return false 初始化失败
 */
bool PAN_KeyService_Init(void);

/**
 * @brief 获取按键事件（非阻塞）
 * @param[out] pKeyId  返回按键 ID
 * @return PAN_KeyEvent_t 事件类型，若没有事件返回 PAN_KEY_EVENT_NONE
 */
PAN_KeyEvent_t PAN_KeyService_GetEvent(PAN_KeyId_t *pKeyId);

/**
 * @brief 按键扫描任务（由 OS 调度，用户不应直接调用）
 * @param pvParameters 任务参数
 */
void PAN_KeyService_Task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* PAN_KEY_SERVICE_H */