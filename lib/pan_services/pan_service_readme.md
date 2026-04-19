# PAN 服务层 API 使用手册 v1.0

## 📘 适用对象
STM32 应用层开发者（状态机、任务编写者）

## 📁 相关头文件
| 服务 | 头文件 | 说明 |
| :--- | :--- | :--- |
| 按键服务 | `pan_key_service.h` | 按键事件获取 |
| PID 服务 | `pan_pid_service.h` | 舵机平滑控制 |
| 显示服务 | `pan_display_service.h` | OLED 信息展示 |
| 事件服务 | `pan_event_service.h` | 系统级事件传递 |

> 所有服务均依赖 OSAL 层（`pan_osal.h`）和 BSP 层（`pan_bsp.h`），无需手动处理底层。

---

## 1. 按键服务

### 1.1 初始化
```c
// 在系统初始化阶段调用一次即可，会自动创建扫描任务
PAN_KeyService_Init();
```

### 1.2 获取按键事件
```c
PAN_KeyId_t key;
PAN_KeyEvent_t event = PAN_KeyService_GetEvent(&key);
if (event == PAN_KEY_EVENT_PRESS) {
    // 短按处理
    switch (key) {
        case PAN_KEY_SAVE:  // 保存键短按：切换点位 A/B/C/D
            break;
        case PAN_KEY_RUN:   // 运行键短按：启动定轨运行
            break;
        // ...
    }
} else if (event == PAN_KEY_EVENT_LONG_PRESS) {
    // 长按处理
    if (key == PAN_KEY_SAVE) {
        // 长按保存键：保存当前坐标到当前选中点位
    }
}
```

### 1.3 按键 ID 与事件类型
| 按键 ID | 含义 | 事件类型 |
| :--- | :--- | :--- |
| `PAN_KEY_UP/DOWN/LEFT/RIGHT` | 方向键 | `PAN_KEY_EVENT_PRESS` 短按 |
| `PAN_KEY_SAVE` | 保存键 | 短按：切换点位；长按：保存点位 |
| `PAN_KEY_RUN` | 运行键 | 短按：启动；长按：停止 |
| `PAN_KEY_MODE` | 模式键 | 短按切换模式 |
| `PAN_KEY_RESET` | 复位键 | 短按触发紧急复位 |

**注意**：长按事件触发后，不会同时产生短按事件。

---

## 2. PID 服务

### 2.1 创建并初始化 PID 控制器
```c
PAN_PID_t pidX, pidY;

// 初始化：Kp, Ki, Kd, 输出限幅(绝对值)
PAN_PID_Init(&pidX, 2.0f, 0.05f, 0.5f, 100.0f);
PAN_PID_Init(&pidY, 2.0f, 0.05f, 0.5f, 100.0f);
```

### 2.2 设置目标角度
```c
PAN_PID_SetSetpoint(&pidX, target_angle_x);
PAN_PID_SetSetpoint(&pidY, target_angle_y);
```

### 2.3 周期性计算输出（在 Task_PID 中）
```c
float current_x = 读取当前舵机角度();
float dt = 0.02f;  // 任务周期 20ms

float output_x = PAN_PID_Calculate(&pidX, current_x, dt);
float output_y = PAN_PID_Calculate(&pidY, current_y, dt);

// 将 output_x / output_y 写入舵机（如 Servo.write）
```

### 2.4 重置 PID 状态（如切换目标时）
```c
PAN_PID_Reset(&pidX);
PAN_PID_Reset(&pidY);
```

---

## 3. 显示服务

### 3.1 初始化
```c
PAN_DisplayService_Init();
PAN_DisplayService_Clear();
PAN_DisplayService_Update();  // 立即刷新黑屏
```

### 3.2 刷新显示流程（通常在 Task_UI 中循环调用）
```c
PAN_DisplayService_Clear();                     // 清空缓冲区

PAN_DisplayService_ShowMode(current_mode);      // 显示 "Mode: 1" 或 "Mode: 2"

PAN_Point_t points[4] = { ... };
PAN_DisplayService_ShowPoints(points, saved_count); // 显示 A~D 点位坐标

PAN_DisplayService_ShowStatus("Running...");    // 底部状态栏

PAN_DisplayService_Update();                    // 最终刷新到屏幕
```

### 3.3 数据结构
```c
typedef struct {
    int16_t x;   // 水平舵机角度
    int16_t y;   // 垂直舵机角度
} PAN_Point_t;
```

**注意**：所有 `Show` 函数只修改内存缓冲区，必须调用 `Update()` 才会显示。建议刷新频率 **10~20Hz**，避免过高导致闪烁。

---

## 4. 事件服务

### 4.1 初始化
```c
PAN_EventService_Init();  // 创建全局事件队列，系统初始化时调用一次
```

### 4.2 在状态机主循环中接收事件
```c
PAN_EventMsg_t msg;
if (PAN_EventService_Receive(&msg, portMAX_DELAY)) {
    switch (msg.type) {
        case PAN_EVENT_KEY: {
            PAN_KeyEventMsg_t *key_msg = (PAN_KeyEventMsg_t*)msg.data.ptr;
            // 处理按键事件
            break;
        }
        case PAN_EVENT_MODE_CHANGED:
            uint8_t new_mode = (uint8_t)msg.data.u32;
            break;
        case PAN_EVENT_TRACKING_START:
            // 进入追踪状态
            break;
        // ...
    }
}
```

### 4.3 发送事件（服务层或其他任务）
```c
PAN_EventMsg_t msg = {
    .type = PAN_EVENT_KEY,
    .data.ptr = &key_event_msg   // 注意指针生命周期需确保接收时有效
};
PAN_EventService_Post(&msg, 0);  // 非阻塞发送
```

### 4.4 系统预定义事件类型
| 事件类型 | 数据含义 |
| :--- | :--- |
| `PAN_EVENT_KEY` | `data.ptr` 指向 `PAN_KeyEventMsg_t` 结构 |
| `PAN_EVENT_MODE_CHANGED` | `data.u32` 为新模式值（1 或 2） |
| `PAN_EVENT_POINT_SAVED` | `data.u32` 为点位索引（0~3） |
| `PAN_EVENT_TRACKING_START` / `STOP` | 无数据 |
| `PAN_EVENT_EMERGENCY_RESET` | 无数据 |

> 若需扩展自定义事件，请与架构师协商新增。

---

## 5. 常见问题 FAQ

**Q1：按键长按和短按会同时触发吗？**  
A：不会。长按触发后，释放按键时不会再产生短按事件。

**Q2：PID 输出限幅怎么设？**  
A：限幅应设为舵机一次控制周期允许的最大角度变化量（如 5~10 度），避免突变。`dt` 参数必须与实际调用间隔一致，否则积分/微分计算不准。

**Q3：显示刷新时屏幕闪烁怎么办？**  
A：降低刷新频率（如 10Hz），或检查是否在多个任务中同时调用了显示函数。建议仅 `Task_UI` 独占显示服务。

**Q4：事件队列满了会怎样？**  
A：`PAN_EventService_Post` 返回 `false`，发送方需决定是否重试。建议应用层及时消费事件，避免积压。

**Q5：如何与协议服务交互？**  
A：协议服务非本服务层范围，请直接联系协议服务工程师获取 `PAN_ProtocolService_SendFrame` 等接口。

---

## 6. 示例代码片段（状态机主循环）

```c
void Task_AppCtrl(void *pvParameters) {
    PAN_KeyService_Init();
    PAN_EventService_Init();
    // ... 其他初始化

    PAN_EventMsg_t msg;
    while (1) {
        if (PAN_EventService_Receive(&msg, pdMS_TO_TICKS(100))) {
            switch (msg.type) {
                case PAN_EVENT_KEY: {
                    PAN_KeyEventMsg_t *key_msg = (PAN_KeyEventMsg_t*)msg.data.ptr;
                    if (key_msg->event == PAN_KEY_EVENT_PRESS) {
                        if (key_msg->keyId == PAN_KEY_MODE) {
                            // 切换模式
                        }
                    }
                    break;
                }
                case PAN_EVENT_MODE_CHANGED:
                    // 更新 OLED 显示模式
                    break;
                default:
                    break;
            }
        }
        // 其他周期性处理（如 PID 控制循环建议单独任务）
    }
}
```

---

如需接口细节调整或有其他需求，请随时联系服务层负责人。