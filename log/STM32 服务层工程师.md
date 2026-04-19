好的，以下是一份以服务层工程师身份撰写的项目工作日志，涵盖你在 PAN 项目中交付的模块、解决的问题以及协作要点。

---

# PAN 项目服务层开发工作日志

**成员角色**：STM32 服务层工程师  
**负责模块**：按键服务、PID 服务、OLED 显示服务、事件服务  
**日期范围**：2026年4月18日 — 2026年4月19日  
**文档版本**：v1.0

---

## 📌 一、工作概述

在 PAN 追光系统项目中，我承担 STM32 固件 **服务层（Service Layer）** 的全部开发工作。服务层位于 OS 抽象层之上，应用层之下，负责提供与具体业务解耦的通用功能模块。根据项目架构规范，我完成了以下四个核心服务的编码、测试及与应用层的对接支持：

| 服务模块 | 文件名 | 主要功能 |
| :--- | :--- | :--- |
| 按键服务 | `pan_key_service.h/.c` | 多按键扫描、消抖、长按/短按识别，事件上报 |
| PID 服务 | `pan_pid_service.h/.c` | 位置式 PID 控制，支持输出限幅与抗积分饱和 |
| 显示服务 | `pan_display_service.h/.c` | OLED 屏幕管理，模式/点位/状态显示 |
| 事件服务 | `pan_event_service.h/.c` | 系统级事件队列，实现模块间解耦通信 |

所有代码均遵循项目组约定的 `PAN_` 命名规范、分层架构和 FreeRTOS 抽象层（OSAL）接口，确保可移植性与可维护性。

---

## 🧱 二、各模块详细工作记录

### 2.1 按键服务（`pan_key_service`）

**实现要点**：
- 采用独立 FreeRTOS 任务进行 **20ms 周期轮询扫描**，无外部中断依赖，避免中断优先级与 FreeRTOS 冲突。
- 软件消抖：连续 2 次读取相同电平才确认状态变化。
- 长按判定：按下持续超过 **800ms** 触发长按事件，且长按后不再产生短按事件。
- 事件通知双通道：
  - 内部队列：供传统轮询式 `PAN_KeyService_GetEvent()` 调用。
  - 全局事件服务：主动将按键事件封装为 `PAN_EVENT_KEY` 并通过 `PAN_EventService_Post` 发送，供应用层状态机统一处理。

**遇到的问题与解决**：
- **问题**：应用层同事反馈 UI 正常但按键无反应。经排查，其代码通过 `PAN_EventService_Receive` 等待事件，而按键服务未与全局事件服务打通。
- **解决**：在 `pan_key_notify_event` 中增加向全局事件服务转发逻辑，使用 `pvPortMalloc` 动态分配事件数据，并通知应用层在处理后调用 `vPortFree` 释放内存。该修改已完成并同步。

**对外接口清单**：
```c
bool PAN_KeyService_Init(void);
PAN_KeyEvent_t PAN_KeyService_GetEvent(PAN_KeyId_t *pKeyId);
```

---

### 2.2 PID 服务（`pan_pid_service`）

**实现要点**：
- 位置式 PID 算法，提供标准初始化、设定值设置、计算与重置接口。
- 输出限幅：限制单次控制周期的最大输出变化量，防止舵机突变。
- 抗积分饱和：当输出达到限幅值时，自动停止积分累加。

**对外接口清单**：
```c
void PAN_PID_Init(PAN_PID_t *pid, float Kp, float Ki, float Kd, float limit);
void PAN_PID_SetSetpoint(PAN_PID_t *pid, float setpoint);
float PAN_PID_Calculate(PAN_PID_t *pid, float input, float dt);
void PAN_PID_Reset(PAN_PID_t *pid);
```

**使用示例已写入 API 手册**，方便应用层同事在 `Task_PID` 中周期性调用。

---

### 2.3 OLED 显示服务（`pan_display_service`）

**实现要点**：
- 基于 `Adafruit_SSD1306` 库封装，隐藏底层 I2C 与图形操作细节。
- 采用“修改缓冲区 + 统一刷新”模式，避免频繁 I2C 通信导致的闪烁。
- 提供模式显示、四个点位（A/B/C/D）坐标展示、底部状态栏输出功能。

**对外接口清单**：
```c
bool PAN_DisplayService_Init(void);
void PAN_DisplayService_Clear(void);
void PAN_DisplayService_ShowMode(uint8_t mode);
void PAN_DisplayService_ShowPoints(const PAN_Point_t *points, uint8_t count);
void PAN_DisplayService_ShowStatus(const char *status);
void PAN_DisplayService_Update(void);
```

---

### 2.4 事件服务（`pan_event_service`）

**实现要点**：
- 基于 FreeRTOS 队列实现全局事件总线，队列长度 32，单条消息大小可容纳通用联合体。
- 定义系统级事件类型（按键、模式切换、点位保存、追踪启停、紧急复位等），统一应用层事件入口。
- 提供阻塞/非阻塞发送与接收接口。

**对外接口清单**：
```c
bool PAN_EventService_Init(void);
bool PAN_EventService_Post(const PAN_EventMsg_t *pEvent, TickType_t timeout);
bool PAN_EventService_Receive(PAN_EventMsg_t *pEvent, TickType_t timeout);
```

---

## 🤝 三、跨团队协作记录

### 3.1 与应用层对接

- **交付内容**：完整的服务层 API 使用手册，包含每个模块的初始化方式、调用示例、注意事项及常见问题解答。
- **问题支持**：协助排查按键无反应问题，定位到事件转发缺失，并提供修改方案。最终更新 `pan_key_service.c` 集成全局事件服务。
- **内存管理提醒**：明确告知应用层同事，处理 `PAN_EVENT_KEY` 后需释放动态分配的事件数据内存。

### 3.2 与架构师对接

- 遵循 OSAL 抽象层接口，所有任务创建、队列操作均通过 `PAN_TaskCreate`、`PAN_QueueCreate` 等封装函数完成，确保未来 RTOS 移植的可行性。
- 任务栈大小与优先级按架构师建议设置（如按键任务优先级 2，栈深 256 字）。

### 3.3 与协议服务工程师的协作边界

- 服务层不直接操作 UART，与应用层约定由应用层通过协议服务发送/接收数据。按键服务与 PID 服务均不涉及协议细节。

---

## 📂 四、交付文件清单

| 文件路径（相对 `lib/pan_services/`） | 说明 |
| :--- | :--- |
| `pan_key_service.h` | 按键服务头文件 |
| `pan_key_service.c` | 按键服务实现（含事件转发） |
| `pan_pid_service.h` | PID 服务头文件 |
| `pan_pid_service.c` | PID 服务实现 |
| `pan_display_service.h` | 显示服务头文件 |
| `pan_display_service.c` | 显示服务实现 |
| `pan_event_service.h` | 事件服务头文件 |
| `pan_event_service.c` | 事件服务实现 |
| `PAN_Service_API_Manual_v1.0.md` | 服务层 API 使用手册（提供给应用层） |

---

## 📝 五、后续计划与注意事项

1. **PID 参数整定**：当前 PID 参数为示例值，需在整机联调时根据实际舵机响应特性调整 `Kp`、`Ki`、`Kd`。
2. **显示服务扩展**：如需显示更多动态信息（如实时角度），可在现有接口基础上增加相应函数。
3. **按键扫描任务优化**：当前轮询方式稳定可靠，若后续需要降低功耗，可考虑改为外部中断唤醒 + 短时轮询的混合模式，但需评估中断优先级对 FreeRTOS 的影响。
4. **事件内存管理**：已提醒应用层释放事件数据内存，后续 Code Review 时应重点检查是否存在内存泄漏。

---

**签字**：STM32 服务层工程师  
**日期**：2026年4月19日