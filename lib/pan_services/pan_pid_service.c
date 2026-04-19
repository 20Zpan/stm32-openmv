/**
 * @file pan_pid_service.c
 * @brief PAN PID 服务实现
 */

#include "pan_pid_service.h"
#include <math.h>

/*============================================================================
 * 公共接口实现
 *============================================================================*/

void PAN_PID_Init(PAN_PID_t *pid, float Kp, float Ki, float Kd, float limit)
{
    if (pid == NULL) return;
    pid->Kp = Kp;
    pid->Ki = Ki;
    pid->Kd = Kd;
    pid->setpoint = 0.0f;
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
    pid->output_limit = fabsf(limit);
}

void PAN_PID_SetSetpoint(PAN_PID_t *pid, float setpoint)
{
    if (pid == NULL) return;
    pid->setpoint = setpoint;
}

float PAN_PID_Calculate(PAN_PID_t *pid, float input, float dt)
{
    if (pid == NULL) return 0.0f;

    float error = pid->setpoint - input;

    /* 积分累加 */
    pid->integral += error * dt;

    /* 微分计算 */
    float derivative = (dt > 1e-6f) ? ((error - pid->prev_error) / dt) : 0.0f;

    /* 位置式 PID 输出 */
    float output = pid->Kp * error + pid->Ki * pid->integral + pid->Kd * derivative;

    /* 输出限幅 */
    if (output > pid->output_limit) {
        output = pid->output_limit;
        /* 抗积分饱和：输出饱和时停止积分累加 */
        pid->integral -= error * dt;
    } else if (output < -pid->output_limit) {
        output = -pid->output_limit;
        pid->integral -= error * dt;
    }

    pid->prev_error = error;
    return output;
}

void PAN_PID_Reset(PAN_PID_t *pid)
{
    if (pid == NULL) return;
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
}