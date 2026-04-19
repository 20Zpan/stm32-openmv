/**
 * @file pan_pid_service.h
 * @brief PAN 位置式 PID 控制服务
 * @version 1.0
 */

#ifndef PAN_PID_SERVICE_H
#define PAN_PID_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * 数据结构
 *============================================================================*/

/**
 * @brief PID 控制器句柄
 */
typedef struct {
    float Kp;               /* 比例系数 */
    float Ki;               /* 积分系数 */
    float Kd;               /* 微分系数 */
    float setpoint;         /* 目标值 */
    float integral;         /* 积分累加值 */
    float prev_error;       /* 上次误差 */
    float output_limit;     /* 输出限幅（绝对值） */
} PAN_PID_t;

/*============================================================================
 * 公共接口
 *============================================================================*/

/**
 * @brief 初始化 PID 控制器
 * @param pid   控制器指针
 * @param Kp    比例系数
 * @param Ki    积分系数
 * @param Kd    微分系数
 * @param limit 输出限幅（正数）
 */
void PAN_PID_Init(PAN_PID_t *pid, float Kp, float Ki, float Kd, float limit);

/**
 * @brief 设置目标值
 * @param pid       控制器指针
 * @param setpoint  目标值
 */
void PAN_PID_SetSetpoint(PAN_PID_t *pid, float setpoint);

/**
 * @brief PID 计算（位置式）
 * @param pid       控制器指针
 * @param input     当前反馈值
 * @param dt        时间间隔（秒）
 * @return float    计算输出
 */
float PAN_PID_Calculate(PAN_PID_t *pid, float input, float dt);

/**
 * @brief 重置 PID 控制器状态（清零积分、上次误差）
 * @param pid 控制器指针
 */
void PAN_PID_Reset(PAN_PID_t *pid);

#ifdef __cplusplus
}
#endif

#endif /* PAN_PID_SERVICE_H */