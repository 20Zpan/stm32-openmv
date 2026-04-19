2. `PAN_STM32_Architecture_v1.0.md`

```markdown
# PAN STM32 软件架构与 API 规范 v1.0

## 1. 架构总览
PAN 项目 STM32 固件采用分层架构，自下而上分为四层：

```
+---------------------+
|   Application       |  (App) 业务逻辑、状态机
+---------------------+
|   Service Layer     |  (Service) 协议解析、按键、PID 等
+---------------------+
|   OS Abstraction    |  (OSAL) FreeRTOS 封装
+---------------------+
|   Board Support     |  (BSP) Arduino 生态库初始化
+---------------------+
```

## 2. BSP 层规范
### 职责
调用 `Arduino.h`, `Wire.h`, `Adafruit_SSD1306.h` 等库完成硬件初始化。

### 接口
```c
// pan_bsp.h
#ifdef __cplusplus
extern "C" {
#endif

void PAN_BSP_Init(void);

#ifdef __cplusplus
}
#endif
```
**实现要求**：函数内部完成 `Wire.begin()`, `display.begin()` 等调用。

## 3. OSAL 层规范
### 职责
封装 FreeRTOS API，提供统一的 OS 抽象接口，便于未来移植到其他 RTOS 或裸机。

### 核心接口
```c
// pan_osal.h
typedef void (*PAN_TaskFunction_t)(void *);

bool PAN_TaskCreate(PAN_TaskFunction_t pxTaskCode,
                    const char *pcName,
                    uint16_t usStackDepth,
                    void *pvParameters,
                    UBaseType_t uxPriority,
                    TaskHandle_t *pxCreatedTask);

bool PAN_QueueCreate(uint8_t uxQueueLength,
                     uint8_t uxItemSize,
                     QueueHandle_t *pxQueue);

bool PAN_SemaphoreCreateBinary(SemaphoreHandle_t *pxSemaphore);

void PAN_DelayMs(uint32_t ms);
```

## 4. Service 层规范
所有服务模块均以 `PAN_Service_` 前缀命名，对外提供 `Init` 和核心功能函数。

### 4.1 协议服务 (pan_protocol_service)
```c
// pan_protocol_service.h
typedef void (*PAN_ProtocolCallback_t)(uint8_t cmd, uint8_t *data, uint8_t len);

bool PAN_ProtocolService_Init(void);
void PAN_ProtocolService_SetCallback(PAN_ProtocolCallback_t cb);
bool PAN_ProtocolService_SendFrame(uint8_t cmd, uint8_t *data, uint8_t len);
void PAN_ProtocolService_Task(void *pvParameters); // 接收解析任务
```

### 4.2 按键服务 (pan_key_service)
```c
// pan_key_service.h
typedef enum {
    PAN_KEY_NONE = 0,
    PAN_KEY_UP,
    PAN_KEY_DOWN,
    PAN_KEY_LEFT,
    PAN_KEY_RIGHT,
    PAN_KEY_SAVE,
    PAN_KEY_RUN,
    PAN_KEY_MODE,
    PAN_KEY_RESET,
    PAN_KEY_MAX
} PAN_KeyId_t;

typedef enum {
    PAN_KEY_EVENT_PRESS,
    PAN_KEY_EVENT_LONG_PRESS,
    PAN_KEY_EVENT_RELEASE
} PAN_KeyEvent_t;

bool PAN_KeyService_Init(void);
PAN_KeyEvent_t PAN_KeyService_GetEvent(PAN_KeyId_t *pKeyId);
```

### 4.3 PID 服务 (pan_pid_service)
```c
// pan_pid_service.h
typedef struct {
    float Kp;
    float Ki;
    float Kd;
    float setpoint;
    float integral;
    float prev_error;
    float output_limit;
} PAN_PID_t;

void PAN_PID_Init(PAN_PID_t *pid, float Kp, float Ki, float Kd, float limit);
float PAN_PID_Calculate(PAN_PID_t *pid, float input, float dt);
```

### 4.4 OLED 显示服务 (pan_display_service)
```c
// pan_display_service.h
bool PAN_DisplayService_Init(void);
void PAN_DisplayService_Clear(void);
void PAN_DisplayService_ShowMode(uint8_t mode);
void PAN_DisplayService_ShowPoints(int16_t points[4][2], uint8_t count);
void PAN_DisplayService_ShowStatus(const char *status);
void PAN_DisplayService_Update(void);
```

## 5. Application 层规范
应用层负责系统状态机实现。

### 5.1 系统状态定义
```c
typedef enum {
    PAN_STATE_MODE1_IDLE,       // 模式一空闲，等待保存/切换点位
    PAN_STATE_MODE1_RUNNING,    // 模式一循环运行
    PAN_STATE_MODE1_EMERGENCY,  // 紧急复位状态
    PAN_STATE_MODE2_IDLE,       // 模式二空闲，等待绿色激光
    PAN_STATE_MODE2_TRACKING    // 模式二追踪中
} PAN_SystemState_t;
```

### 5.2 核心任务规划
| 任务名称 | 优先级 | 栈大小 | 功能描述 |
| :--- | :--- | :--- | :--- |
| `Task_AppCtrl` | 高 (3) | 512 | 状态机调度，处理业务逻辑 |
| `Task_UartRecv` | 中 (2) | 256 | 协议接收解析 |
| `Task_UI` | 低 (1) | 512 | OLED 刷新显示 |
| `Task_PID` | 中 (2) | 256 | PID 计算与舵机位置更新 |

## 6. 命名规范
- **文件**：全小写，下划线分隔，如 `pan_key_service.c`。
- **函数**：`PAN_模块名_功能名`，如 `PAN_KeyService_GetEvent`。
- **宏/常量**：全大写，下划线分隔，如 `PAN_KEY_MAX`。
- **类型**：`PAN_` 前缀 + 大驼峰，如 `PAN_KeyEvent_t`。
```