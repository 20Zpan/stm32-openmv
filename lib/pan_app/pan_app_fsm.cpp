/**
 * @file pan_app_fsm.c
 * @brief PAN 应用层状态机（稳定版：纯比例 + 终点补偿）
 */

#include "pan_app_fsm.h"
#include "pan_osal.h"
#include "pan_bsp.h"
#include "pan_protocol_service.h"
#include "pan_key_service.h"
#include "pan_event_service.h"
#include "pan_pid_service.h"
#include <string.h>
#include <stdio.h>
#include <Arduino.h>
#include <Servo.h>
#include <STM32FreeRTOS.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

/*============================================================================
 * 宏定义与常量
 *============================================================================*/
#define PAN_POINT_COUNT         4
#define PAN_PID_DT              0.02f
#define PAN_TRACK_DATA_TIMEOUT  pdMS_TO_TICKS(500)

#define SERVO_ANGLE_MIN         0
#define SERVO_ANGLE_MAX         180

#define SCREEN_WIDTH            128
#define SCREEN_HEIGHT           64
#define OLED_RESET              -1

/*============================================================================
 * 自定义类型
 *============================================================================*/
typedef struct {
    int16_t x;
    int16_t y;
} PAN_Point_t;

/*============================================================================
 * 静态变量
 *============================================================================*/
static PAN_SystemState_t s_currentState = PAN_STATE_MODE1_IDLE;
static uint8_t s_currentMode = 1;
static uint8_t s_selectedPointIndex = 0;

static PAN_Point_t s_savedPoints[PAN_POINT_COUNT];
static bool s_pointSaved[PAN_POINT_COUNT] = {false};
static uint8_t s_savedPointCount = 0;

static PAN_Point_t s_emergencyPosition;
static bool s_emergencyFlag = false;

static Servo servoX;
static Servo servoY;

static PAN_PID_t pidX, pidY;

static float targetAngleX = 90.0f;
static float targetAngleY = 90.0f;
static float currentAngleX = 90.0f;
static float currentAngleY = 90.0f;
static int16_t setAngleX = 90;
static int16_t setAngleY = 90;
static float lastPidOutX = 0.0f;
static float lastPidOutY = 0.0f;
static float lastErrorX = 0.0f;
static float lastErrorY = 0.0f;

static int16_t trackDeltaX = 0;
static int16_t trackDeltaY = 0;
static TickType_t lastTrackDataTime = 0;
static bool trackingDataValid = false;

static TaskHandle_t taskAppCtrlHandle = NULL;
static TaskHandle_t taskUIHandle = NULL;
static TaskHandle_t taskPIDHandle = NULL;

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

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
    // 释放舵机引脚（避免 BSP 干扰）
    pinMode(PAN_BSP_SERVO1_PIN, INPUT);
    pinMode(PAN_BSP_SERVO2_PIN, INPUT);

    servoX.attach(PAN_BSP_SERVO1_PIN);
    servoY.attach(PAN_BSP_SERVO2_PIN);
    servoX.write(90);
    servoY.write(90);
    currentAngleX = 90.0f;
    currentAngleY = 90.0f;

    // 使用纯比例控制，Kp=0.3，限幅180（可限制每次步进量，但此处可以不限制）
    PAN_PID_Init(&pidX, 0.08f, 0.0f, 0.0f, 3.0f);
    PAN_PID_Init(&pidY, 0.08f, 0.0f, 0.0f, 3.0f);
    PAN_PID_SetSetpoint(&pidX, targetAngleX);
    PAN_PID_SetSetpoint(&pidY, targetAngleY);

    Wire.begin(PAN_BSP_I2C_SDA_PIN, PAN_BSP_I2C_SCL_PIN);
    display.begin(SSD1306_SWITCHCAPVCC, PAN_BSP_OLED_ADDR);
    display.clearDisplay();
    display.display();

    PAN_EventService_Init();
    PAN_KeyService_Init();
    PAN_ProtocolService_Init();
    PAN_ProtocolService_SetCallback(ProtocolCallback);

    PAN_TaskCreate(AppCtrl_Task, "AppCtrl", 512, NULL, 3, &taskAppCtrlHandle);
    PAN_TaskCreate(UI_Task, "UI", 512, NULL, 1, &taskUIHandle);
    PAN_TaskCreate(PID_Task, "PID", 256, NULL, 2, &taskPIDHandle);

    s_currentState = PAN_STATE_MODE1_IDLE;
    s_currentMode = 1;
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
        case 0x01:
            if (len == 4 && s_currentMode == 2) {
                trackDeltaX = (int16_t)(data[0] | (data[1] << 8));
                trackDeltaY = (int16_t)(data[2] | (data[3] << 8));
                lastTrackDataTime = xTaskGetTickCount();
                trackingDataValid = true;
            }
            break;
        case 0x02:
            break;
        default:
            break;
    }
}

/*============================================================================
 * 应用主控任务
 *============================================================================*/
static void AppCtrl_Task(void *pvParameters) {
    PAN_EventMsg_t msg;
    while (1) {
        if (PAN_EventService_Receive(&msg, pdMS_TO_TICKS(100))) {
            if (msg.type == PAN_EVENT_KEY) {
                PAN_KeyEventMsg_t *keyMsg = (PAN_KeyEventMsg_t*)msg.data.ptr;
                ProcessKeyEvent(&msg);
                vPortFree(keyMsg);
            }
        }
        if (s_currentMode == 2) {
            TickType_t now = xTaskGetTickCount();
            if ((now - lastTrackDataTime) > PAN_TRACK_DATA_TIMEOUT) {
                trackingDataValid = false;
            }
        }
    }
}

/*============================================================================
 * 按键事件处理
 *============================================================================*/
static void ProcessKeyEvent(const PAN_EventMsg_t *msg) {
    PAN_KeyEventMsg_t *keyMsg = (PAN_KeyEventMsg_t*)msg->data.ptr;
    PAN_KeyId_t key = keyMsg->keyId;
    PAN_KeyEvent_t event = keyMsg->event;

    if (key == PAN_KEY_MODE && event == PAN_KEY_EVENT_PRESS) {
        uint8_t newMode = (s_currentMode == 1) ? 2 : 1;
        SwitchMode(newMode);
        return;
    }

    switch (s_currentState) {
        case PAN_STATE_MODE1_IDLE:
            if (event == PAN_KEY_EVENT_PRESS) {
                switch (key) {
                    case PAN_KEY_UP:    targetAngleY = constrain(targetAngleY + 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_DOWN:  targetAngleY = constrain(targetAngleY - 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_LEFT:  targetAngleX = constrain(targetAngleX - 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_RIGHT: targetAngleX = constrain(targetAngleX + 5, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_SAVE:  s_selectedPointIndex = (s_selectedPointIndex + 1) % PAN_POINT_COUNT; break;
                    case PAN_KEY_RUN:   if (s_savedPointCount == PAN_POINT_COUNT) StartMode1Running(); break;
                    default: break;
                }
            } else if (event == PAN_KEY_EVENT_LONG_PRESS && key == PAN_KEY_SAVE) {
                SaveCurrentPoint();
            }
            break;

        case PAN_STATE_MODE1_RUNNING:
            if (key == PAN_KEY_RUN && event == PAN_KEY_EVENT_LONG_PRESS) {
                StopMode1Running();
            } else if (key == PAN_KEY_RESET && event == PAN_KEY_EVENT_PRESS) {
                EmergencyReset();
            }
            break;

        case PAN_STATE_MODE1_EMERGENCY:
            if (key == PAN_KEY_RUN && event == PAN_KEY_EVENT_PRESS) {
                s_currentState = PAN_STATE_MODE1_RUNNING;
                s_emergencyFlag = false;
                SetTargetAngle(s_emergencyPosition.x, s_emergencyPosition.y);
            }
            break;

        case PAN_STATE_MODE2_IDLE:
        case PAN_STATE_MODE2_TRACKING:
            if (event == PAN_KEY_EVENT_PRESS) {
                switch (key) {
                    case PAN_KEY_UP:    targetAngleY = constrain(targetAngleY + 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_DOWN:  targetAngleY = constrain(targetAngleY - 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_LEFT:  targetAngleX = constrain(targetAngleX - 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    case PAN_KEY_RIGHT: targetAngleX = constrain(targetAngleX + 2, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX); SetTargetAngle(targetAngleX, targetAngleY); break;
                    default: break;
                }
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
}

static void StartMode1Running(void) {
    if (s_savedPointCount != PAN_POINT_COUNT) return;
    s_currentState = PAN_STATE_MODE1_RUNNING;
    s_selectedPointIndex = 0;
    MoveToPoint(&s_savedPoints[0]);
}

static void StopMode1Running(void) {
    s_currentState = PAN_STATE_MODE1_IDLE;
}

static void EmergencyReset(void) {
    if (s_savedPointCount != PAN_POINT_COUNT) return;
    s_emergencyPosition.x = (int16_t)targetAngleX;
    s_emergencyPosition.y = (int16_t)targetAngleY;
    s_emergencyFlag = true;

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
    const TickType_t period = pdMS_TO_TICKS(100);
    while (1) {
        UpdateDisplay();
        vTaskDelayUntil(&lastWakeTime, period);
    }
}

static void UpdateDisplay(void) {
    static uint32_t uiCounter = 0;
    uiCounter++;

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    // 第一行：模式 + 计数器
    display.setCursor(0, 0);
    display.print("M:");
    display.print(s_currentMode);
    display.setCursor(50, 0);
    display.print("C:");
    display.print(uiCounter);

    // 第二行：点位状态
    display.setCursor(0, 10);
    display.print("Pt:");
    for (int i = 0; i < PAN_POINT_COUNT; i++) {
        display.print(s_pointSaved[i] ? (char)('A' + i) : '-');
    }
    if (s_currentState == PAN_STATE_MODE1_IDLE) {
        display.setCursor(60, 10);
        display.print("S:");
        display.print((char)('A' + s_selectedPointIndex));
    }

    // 第三行：目标角度 Tgt
    display.setCursor(0, 20);
    display.print("Tgt:");
    display.print((int)targetAngleX);
    display.print(",");
    display.print((int)targetAngleY);

    // 第四行：当前虚拟角度 Cur
    display.setCursor(0, 30);
    display.print("Cur:");
    display.print((int)currentAngleX);
    display.print(",");
    display.print((int)currentAngleY);

    // 第五行：PID 输出增量 Out
    display.setCursor(0, 40);
    display.print("Out:");
    display.print((int)lastPidOutX);
    display.print(",");
    display.print((int)lastPidOutY);

    // 第六行：误差 Err
    display.setCursor(0, 50);
    display.print("Err:");
    display.print((int)lastErrorX);
    display.print(",");
    display.print((int)lastErrorY);

    // 状态标记
    display.setCursor(90, 50);
    switch (s_currentState) {
        case PAN_STATE_MODE1_IDLE:      display.print("IDL"); break;
        case PAN_STATE_MODE1_RUNNING:   display.print("RUN"); break;
        case PAN_STATE_MODE1_EMERGENCY: display.print("EMG"); break;
        case PAN_STATE_MODE2_IDLE:      display.print("M2I"); break;
        case PAN_STATE_MODE2_TRACKING:  display.print("TRK"); break;
        default: break;
    }

    if (s_currentMode == 2 && trackingDataValid) {
        display.setCursor(115, 50);
        display.print("*");
    }

    display.display();
}

/*============================================================================
 * PID 控制任务（20ms 周期）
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

        lastPidOutX = deltaX;
        lastPidOutY = deltaY;
        lastErrorX = pidX.setpoint - feedbackX;
        lastErrorY = pidY.setpoint - feedbackY;

        // 累加增量
        currentAngleX += deltaX;
        currentAngleY += deltaY;

        // 终点补偿：若误差小于 2 度，直接置为目标角度，消除静差
        if (fabsf(targetAngleX - currentAngleX) < 1.0f) {
            currentAngleX = targetAngleX;
        }
        if (fabsf(targetAngleY - currentAngleY) < 1.0f) {
            currentAngleY = targetAngleY;
        }

        // 限幅
        currentAngleX = constrain(currentAngleX, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);
        currentAngleY = constrain(currentAngleY, SERVO_ANGLE_MIN, SERVO_ANGLE_MAX);

        // 写入舵机
        servoX.write((int16_t)currentAngleX);
        servoY.write((int16_t)currentAngleY);

        setAngleX = (int16_t)currentAngleX;
        setAngleY = (int16_t)currentAngleY;

        // 更新追踪状态
        if (s_currentMode == 2) {
            s_currentState = trackingDataValid ? PAN_STATE_MODE2_TRACKING : PAN_STATE_MODE2_IDLE;
        }

        // 模式一定轨自动切换
        if (s_currentState == PAN_STATE_MODE1_RUNNING) {
            if (abs(currentAngleX - s_savedPoints[s_selectedPointIndex].x) < 3 &&
                abs(currentAngleY - s_savedPoints[s_selectedPointIndex].y) < 3) {
                s_selectedPointIndex = (s_selectedPointIndex + 1) % PAN_POINT_COUNT;
                MoveToPoint(&s_savedPoints[s_selectedPointIndex]);
            }
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}