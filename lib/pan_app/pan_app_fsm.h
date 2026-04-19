/**
 * @file pan_app_fsm.h
 * @brief PAN 应用层状态机
 * @version 1.0
 */

#ifndef PAN_APP_FSM_H
#define PAN_APP_FSM_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * 系统状态定义
 *============================================================================*/
typedef enum {
    PAN_STATE_MODE1_IDLE,       // 模式一空闲，等待保存/切换点位
    PAN_STATE_MODE1_RUNNING,    // 模式一定轨循环运行
    PAN_STATE_MODE1_EMERGENCY,  // 模式一紧急复位暂停状态
    PAN_STATE_MODE2_IDLE,       // 模式二空闲（等待绿色激光）
    PAN_STATE_MODE2_TRACKING    // 模式二追踪中
} PAN_SystemState_t;

/*============================================================================
 * 公共接口
 *============================================================================*/
/**
 * @brief 初始化应用层（创建任务、注册回调等）
 */
void PAN_App_Init(void);

/**
 * @brief 获取当前系统状态（调试用）
 */
PAN_SystemState_t PAN_App_GetState(void);

#ifdef __cplusplus
}
#endif

#endif /* PAN_APP_FSM_H */