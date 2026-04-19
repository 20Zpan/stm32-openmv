/**
 * @file pan_app_fsm.c
 * @brief PAN 应用层状态机实现
 */

#include "pan_app_fsm.h"
#include "pan_bsp.h"
#include "pan_osal.h"
#include "pan_protocol_service.h"
#include "pan_key_service.h"
#include "pan_event_service.h"
#include "pan_pid_service.h"
#include "pan_display_service.h"
#include <string.h>
#include <stdio.h>
#include <Arduino.h>
#include <Servo.h>

/*============================================================================
 * 宏定义与常量
 *============================================================================*/
#define PAN_POINT_COUNT         4           // ABCD 四个点
#define PAN_PID_DT              0.02f       // PID 计算周期 20ms
#define PAN_TRACK_DATA_TIMEOUT  pdMS_TO_TICKS(500)  // 追踪数据超时 500ms

// 舵机角度范围
#define SERVO_ANGLE_MIN         0
#define SERVO_ANGLE_MAX         180

/*============================================================================
 * 静态变量
 *============================================================================*/
static PAN_SystemState_t s_currentState = PAN_STATE_MODE1_IDLE;
static uint8_t s_currentMode = 1;               // 1:模式一  2:模式二
static uint8_t s_selectedPointIndex = 0;        // 当前选中点位 0~3

// 保存的点位（角度值）
static PAN_Point_t s_savedPoints[PAN_POINT_COUNT];
static bool s_pointSaved[PAN_POINT_COUNT] = {false};
static uint8_t s_savedPointCount = 0;

// 紧急复位相关
static PAN_Point_t s_emergencyPosition;         // 按下紧急键时的位置
static bool s_emergencyFlag = false;

// 舵机对象
static Servo servoX;
static Servo servoY;

// PID 控制器
static PAN_PID_t pidX, pidY;

// 当前舵机目标角度（用于 PID 设定值）
static float targetAngleX = 90.0f;
static float targetAngleY = 90.0f;

// OpenMV 追踪数据
static int16_t trackDeltaX = 0;
static int16_t trackDeltaY = 0;
static TickType_t lastTrackDataTime = 0;
static bool trackingDataValid = false;

// 任务句柄
static TaskHandle_t taskAppCtrlHandle = NULL;
static TaskHandle_t taskUIHandle = NULL;
static TaskHandle_t taskPIDHandle = NULL;

// 事件队列句柄
static PAN_QueueHandle_t eventQueue = NULL;

// PID 任务相关变量
static float currentAngleX = 90.0f;      // 虚拟当前角度（反馈）
static float currentAngleY = 90.0f;
static float lastPidOutX = 0.0f;         // 调试用：上次 PID 输出增量
static float lastPidOutY = 0.0f;
static float lastErrorX = 0.0f;          // 调试用：上次误差
static float lastErrorY = 0.0f;
static int16_t setAngleX = 90;           // 调试用：实际写入舵机的角度
static int16_t setAngleY = 90;

/*============================================================================
 * 内部函数声明
 *============================================================================*/
static void AppCtrl_Task(void *pvParameters);
static void UI_Task(void *pvParameters);
static void PID_Task(void *pvParameters);
static void ProtocolCallback(uint8_t cmd, uint8_t *data, uint8_t len);
static void ProcessKeyEvent(const PAN_EventMsg_t *msg);
static void SetTargetAngle(float x, float y);
static void MoveToPoint(const PAN_Point_t *point);
static void SaveCurrentPoint(void);
static void StartMode1Running(void);
static void StopMode1Running(void);
static void EmergencyReset(void);
static void SwitchMode(uint8_t newMode);
static void UpdateDisplay(void);

/*============================================================================
 * 公共接口实现
 *============================================================================*/
void PAN_App_Init(void) {
    // 初始化舵机
    servoX.attach(PAN_BSP_SERVO1_PIN);
    servoY.attach(PAN_BSP_SERVO2_PIN);
    servoX.write(90);
    servoY.write(90);

    // 初始化 PID
    PAN_PID_Init(&pidX, 0.1f, 0.0f, 0.0f, 10.0f);  // 限幅 10 度/周期
    PAN_PID_Init(&pidY, 0.1f, 0.0f, 0.0f, 10.0f);
    PAN_PID_SetSetpoint(&pidX, 90.0f);
    PAN_PID_SetSetpoint(&pidY, 90.0f);

    // 初始化事件服务
    PAN_EventService_Init();

    // 初始化按键服务（内部会创建扫描任务）
    PAN_KeyService_Init();

    // 初始化显示服务
    PAN_DisplayService_Init();
    PAN_DisplayService_Clear();
    PAN_DisplayService_Update();

    // 初始化协议服务并设置回调
    PAN_ProtocolService_Init();
    PAN_ProtocolService_SetCallback(ProtocolCallback);

    // 创建应用层任务
    PAN_TaskCreate(AppCtrl_Task, "AppCtrl", 512, NULL, 3, &taskAppCtrlHandle);
    PAN_TaskCreate(UI_Task, "UI", 512, NULL, 1, &taskUIHandle);
    PAN_TaskCreate(PID_Task, "PID", 256, NULL, 2, &taskPIDHandle);

    // 初始状态：模式一空闲
    s_currentState = PAN_STATE_MODE1_IDLE;
    s_currentMode = 1;
    // 发送模式同步给 OpenMV
    uint8_t modeData = 1;
    PAN_ProtocolService_SendFrame(0x04, &modeData, 1);
}

PAN_SystemState_t PAN_App_GetState(void) {
    return s_currentState;
}

/*============================================================================
 * 协议接收回调
 *============================================================================*/
static void ProtocolCallback(uint8_t cmd, uint8_t *data, uint8_t len) {
    switch (cmd) {
        case 0x01:  // PAN_CMD_TRACK_DATA
            if (len == 4 && s_currentMode == 2) {
                trackDeltaX = (int16_t)(data[0] | (data[1] << 8));
                trackDeltaY = (int16_t)(data[2] | (data[3] << 8));
                lastTrackDataTime = xTaskGetTickCount();
                trackingDataValid = true;

                // 特殊标记：仅绿色激光 (32767,32767)
                if (trackDeltaX == 32767 && trackDeltaY == 32767) {
                    // 目标存在但追踪者未对准，可根据需要处理
                }
                // 注：差值数据将用于 PID 目标调整（在 PID 任务中处理）
            }
            break;

        case 0x02:  // PAN_CMD_HEARTBEAT
            // 可忽略或回复心跳
            break;

        default:
            break;
    }
}

/*============================================================================
 * 应用主控任务（状态机）
 *============================================================================*/
static void AppCtrl_Task(void *pvParameters) {
    PAN_EventMsg_t msg;

    while (1) {
        if (PAN_EventService_Receive(&msg, pdMS_TO_TICKS(100))) {
            switch (msg.type) {
                case PAN_EVENT_KEY: {
                    PAN_KeyEventMsg_t *keyMsg = (PAN_KeyEventMsg_t*)msg.data.ptr;
                    ProcessKeyEvent(&msg);
                    PAN_Free(keyMsg);   // 释放内存
                    break;
                }
                // 未来若其他事件类型也使用动态内存，在此对应释放
                default:
                    break;
            }
        }

        // 模式二下的数据超时处理
        if (s_currentMode == 2) {
            TickType_t now = xTaskGetTickCount();
            if ((now - lastTrackDataTime) > PAN_TRACK_DATA_TIMEOUT) {
                trackingDataValid = false;
            }
        }

        // 可在此添加其他周期性检查
    }
}

/*============================================================================
 * 按键事件处理
 *============================================================================*/
static void ProcessKeyEvent(const PAN_EventMsg_t *msg) {
    PAN_KeyEventMsg_t *keyMsg = (PAN_KeyEventMsg_t*)msg->data.ptr;
    PAN_KeyId_t key = keyMsg->keyId;
    PAN_KeyEvent_t event = keyMsg->event;

    // 全局按键：模式切换键（无论何种状态均可切换）
    if (key == PAN_KEY_MODE && event == PAN_KEY_EVENT_PRESS) {
        uint8_t newMode = (s_currentMode == 1) ? 2 : 1;
        SwitchMode(newMode);
        return;
    }

    // 根据当前状态处理按键
    switch (s_currentState) {
        case PAN_STATE_MODE1_IDLE:
            if (event == PAN_KEY_EVENT_PRESS) {
                switch (key) {
                    case PAN_KEY_UP:
                        targetAngleY = constrain(targetAngleY + 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
                        SetTargetAngle(targetAngleX, targetAngleY);
                        break;
                    case PAN_KEY_DOWN:
                        targetAngleY = constrain(targetAngleY - 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
                        SetTargetAngle(targetAngleX, targetAngleY);
                        break;
                    case PAN_KEY_LEFT:
                        targetAngleX = constrain(targetAngleX - 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
                        SetTargetAngle(targetAngleX, targetAngleY);
                        break;
                    case PAN_KEY_RIGHT:
                        targetAngleX = constrain(targetAngleX + 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
                        SetTargetAngle(targetAngleX, targetAngleY);
                        break;
                    case PAN_KEY_SAVE:
                        // 短按保存键：切换选中点位
                        s_selectedPointIndex = (s_selectedPointIndex + 1) % PAN_POINT_COUNT;
                        break;
                    case PAN_KEY_RUN:
                        // 短按运行键：启动定轨运行（需四个点均已保存）
                        if (s_savedPointCount == PAN_POINT_COUNT) {
                            StartMode1Running();
                        }
                        break;
                    default:
                        break;
                }
            } else if (event == PAN_KEY_EVENT_LONG_PRESS) {
                if (key == PAN_KEY_SAVE) {
                    // 长按保存键：保存当前点位
                    SaveCurrentPoint();
                }
            }
            break;

        case PAN_STATE_MODE1_RUNNING:
            if (key == PAN_KEY_RUN && event == PAN_KEY_EVENT_LONG_PRESS) {
                // 长按运行键：停止运行
                StopMode1Running();
            } else if (key == PAN_KEY_RESET && event == PAN_KEY_EVENT_PRESS) {
                // 紧急复位键
                EmergencyReset();
            }
            break;

        case PAN_STATE_MODE1_EMERGENCY:
            if (key == PAN_KEY_RUN && event == PAN_KEY_EVENT_PRESS) {
                // 从紧急位置恢复运行
                s_currentState = PAN_STATE_MODE1_RUNNING;
                s_emergencyFlag = false;
                // 回到按下紧急键时的位置
                SetTargetAngle(s_emergencyPosition.x, s_emergencyPosition.y);
            }
            break;

        case PAN_STATE_MODE2_IDLE:
        case PAN_STATE_MODE2_TRACKING:
            // 模式二下方向键可用于手动微调（可选）
            if (event == PAN_KEY_EVENT_PRESS) {
                switch (key) {
                    case PAN_KEY_UP:    targetAngleY = constrain(targetAngleY + 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); break;
                    case PAN_KEY_DOWN:  targetAngleY = constrain(targetAngleY - 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); break;
                    case PAN_KEY_LEFT:  targetAngleX = constrain(targetAngleX - 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); break;
                    case PAN_KEY_RIGHT: targetAngleX = constrain(targetAngleX + 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); break;
                    default: break;
                }
                SetTargetAngle(targetAngleX, targetAngleY);
            }
            break;
    }
}

/*============================================================================
 * 辅助函数
 *============================================================================*/
static void SetTargetAngle(float x, float y) {
    targetAngleX = constrain(x, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
    targetAngleY = constrain(y, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
    PAN_PID_SetSetpoint(&pidX, targetAngleX);
    PAN_PID_SetSetpoint(&pidY, targetAngleY);
}

static void MoveToPoint(const PAN_Point_t *point) {
    SetTargetAngle(point->x, point->y);
}

static void SaveCurrentPoint(void) {
    s_savedPoints[s_selectedPointIndex].x = (int16_t)targetAngleX;
    s_savedPoints[s_selectedPointIndex].y = (int16_t)targetAngleY;
    if (!s_pointSaved[s_selectedPointIndex]) {
        s_pointSaved[s_selectedPointIndex] = true;
        s_savedPointCount++;
    }
    // 可发送事件通知保存成功
}

static void StartMode1Running(void) {
    if (s_savedPointCount != PAN_POINT_COUNT) return;
    s_currentState = PAN_STATE_MODE1_RUNNING;
    s_selectedPointIndex = 0;  // 从 A 点开始
    MoveToPoint(&s_savedPoints[0]);
}

static void StopMode1Running(void) {
    s_currentState = PAN_STATE_MODE1_IDLE;
    // 可停止在当前位置
}

static void EmergencyReset(void) {
    if (s_savedPointCount != PAN_POINT_COUNT) return;

    // 记录当前位置
    s_emergencyPosition.x = (int16_t)targetAngleX;
    s_emergencyPosition.y = (int16_t)targetAngleY;
    s_emergencyFlag = true;

    // 计算四个点平均值
    float sumX = 0, sumY = 0;
    for (int i = 0; i < PAN_POINT_COUNT; i++) {
        sumX += s_savedPoints[i].x;
        sumY += s_savedPoints[i].y;
    }
    float avgX = sumX / PAN_POINT_COUNT;
    float avgY = sumY / PAN_POINT_COUNT;

    s_currentState = PAN_STATE_MODE1_EMERGENCY;
    SetTargetAngle(avgX, avgY);
}

static void SwitchMode(uint8_t newMode) {
    s_currentMode = newMode;
    if (newMode == 1) {
        s_currentState = PAN_STATE_MODE1_IDLE;
        // 发送模式同步给 OpenMV
        uint8_t modeData = 1;
        PAN_ProtocolService_SendFrame(0x04, &modeData, 1);
    } else {
        s_currentState = PAN_STATE_MODE2_IDLE;
        trackingDataValid = false;
        uint8_t modeData = 2;
        PAN_ProtocolService_SendFrame(0x04, &modeData, 1);
    }
}

/*============================================================================
 * UI 任务（OLED 刷新）
 *============================================================================*/
static void UI_Task(void *pvParameters) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(100);  // 10Hz 刷新

    while (1) {
        UpdateDisplay();
        vTaskDelayUntil(&lastWakeTime, period);
    }
}

static void UpdateDisplay(void) {
    static uint32_t uiCounter = 0;      // UI 刷新计数器
    uiCounter++;

    PAN_DisplayService_Clear();
    PAN_DisplayService_ShowMode(s_currentMode);
    PAN_DisplayService_ShowPoints(s_savedPoints, s_savedPointCount);

    // 构建状态字符串，包含计数器
    char status[32];
    char stateStr[24];
    switch (s_currentState) {
        case PAN_STATE_MODE1_IDLE:
            snprintf(stateStr, sizeof(stateStr), "Idle Sel:%c", 'A' + s_selectedPointIndex);
            break;
        case PAN_STATE_MODE1_RUNNING:
            snprintf(stateStr, sizeof(stateStr), "Running %c", 'A' + s_selectedPointIndex);
            break;
        case PAN_STATE_MODE1_EMERGENCY:
            snprintf(stateStr, sizeof(stateStr), "Emergency");
            break;
        case PAN_STATE_MODE2_IDLE:
            snprintf(stateStr, sizeof(stateStr), "M2 Idle");
            break;
        case PAN_STATE_MODE2_TRACKING:
            snprintf(stateStr, sizeof(stateStr), "Tracking");
            break;
        default:
            snprintf(stateStr, sizeof(stateStr), "Unknown");
            break;
    }
    // 计数器放前面，便于观察变化
    snprintf(status, sizeof(status), "[%lu] %s", uiCounter, stateStr);

    PAN_DisplayService_ShowStatus(status);
    PAN_DisplayService_Update();
}
/*============================================================================
 * PID 控制任务（20ms 周期）
 * 功能：闭环控制舵机运动，支持模式一定轨自动切换和模式二追踪
 *============================================================================*/
static void PID_Task(void *pvParameters) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(20);

    while (1) {
        // 使用虚拟当前角度作为反馈
        float feedbackX = currentAngleX;
        float feedbackY = currentAngleY;

        // 模式二追踪：根据 OpenMV 差值调整目标角度
        if (s_currentMode == 2 && trackingDataValid) {
            float deltaX = trackDeltaX * 0.05f;
            float deltaY = trackDeltaY * 0.05f;
            float newX = targetAngleX + deltaX;
            float newY = targetAngleY + deltaY;
            SetTargetAngle(newX, newY);
        }

        // 计算 PID 增量输出
        float deltaX = PAN_PID_Calculate(&pidX, feedbackX, PAN_PID_DT);
        float deltaY = PAN_PID_Calculate(&pidY, feedbackY, PAN_PID_DT);

        // 记录调试信息
        lastPidOutX = deltaX;
        lastPidOutY = deltaY;
        lastErrorX = pidX.setpoint - feedbackX;
        lastErrorY = pidY.setpoint - feedbackY;

        // 累加增量到虚拟角度
        currentAngleX += deltaX;
        currentAngleY += deltaY;

        // 终点补偿：若误差小于 2 度，直接置为目标角度，消除静差
        if (fabsf(targetAngleX - currentAngleX) < 2.0f) {
            currentAngleX = targetAngleX;
        }
        if (fabsf(targetAngleY - currentAngleY) < 2.0f) {
            currentAngleY = targetAngleY;
        }

        // 限幅到舵机允许范围
        currentAngleX = constrain(currentAngleX, (float)SERVO_ANGLE_MIN, (float)SERVO_ANGLE_MAX);
        currentAngleY = constrain(currentAngleY, (float)SERVO_ANGLE_MIN, (float)SERVO_ANGLE_MAX);

        // 写入舵机
        servoX.write((int16_t)currentAngleX);
        servoY.write((int16_t)currentAngleY);

        // 更新全局显示变量
        setAngleX = (int16_t)currentAngleX;
        setAngleY = (int16_t)currentAngleY;

        // 更新追踪状态
        if (s_currentMode == 2) {
            s_currentState = trackingDataValid ? PAN_STATE_MODE2_TRACKING : PAN_STATE_MODE2_IDLE;
        }

        // 模式一定轨自动切换（到达当前目标点后自动切到下一个点）
        if (s_currentState == PAN_STATE_MODE1_RUNNING) {
            if (abs((int16_t)currentAngleX - s_savedPoints[s_selectedPointIndex].x) < 3 &&
                abs((int16_t)currentAngleY - s_savedPoints[s_selectedPointIndex].y) < 3) {
                s_selectedPointIndex = (s_selectedPointIndex + 1) % PAN_POINT_COUNT;
                MoveToPoint(&s_savedPoints[s_selectedPointIndex]);
            }
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}