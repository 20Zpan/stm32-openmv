以下是我作为 **STM32 BSP 工程师** 在 PAN 项目中的工作日志，记录了主要任务、产出及协作情况。

---

# PAN 项目工作日志 – STM32 BSP 层开发

**工程师角色**：STM32 BSP 工程师  
**所属模块**：板级支持包（Board Support Package）  
**时间周期**：2026-04-18 至 2026-04-19  

---

## 一、任务概述

根据 PAN 项目总体需求及《PAN_STM32_Architecture_v1.0.md》规范，负责 STM32F103C8T6 固件中 **BSP 层的设计与实现**。该层位于架构最底层，直接调用 Arduino 生态库完成硬件初始化，为上层服务层（OSAL、Service、Application）提供统一的引脚定义和初始化接口。

主要工作包括：
- 定义硬件引脚映射（串口、I2C、舵机 PWM、按键等）
- 实现 `PAN_BSP_Init(void)` 初始化函数
- 确保 BSP 接口符合团队命名规范及协作约定
- 根据团队反馈调整串口配置（从 UART3 改为 UART2）

---

## 二、具体工作内容

### 1. 阅读并理解项目规范
- 研读《PAN 串行通信协议 v1.0》，明确 OpenMV 与 STM32 之间的 UART 通信参数（波特率 115200，8N1）。
- 研读《PAN STM32 软件架构与 API 规范 v1.0》，确认 BSP 层的职责：仅调用 Arduino 库完成硬件初始化，不包含业务逻辑。
- 研读《PAN 文件结构规范 v1.0》，确定代码存放路径为 `02_STM32_Firmware/lib/pan_bsp/`。

### 2. 设计硬件引脚映射表
根据 STM32F103C8T6 的可用引脚及常见外设功能，初步分配如下：

| 外设 | 引脚 | 说明 |
|------|------|------|
| UART3 (原方案) | PB10 (TX), PB11 (RX) | 与 OpenMV 通信 |
| I2C1 | PB7 (SDA), PB6 (SCL) | OLED 显示屏 |
| 舵机1 (水平) | PA0 | 硬件 PWM 支持 |
| 舵机2 (垂直) | PA1 | 硬件 PWM 支持 |
| 8个按键 | PA2,PA3,PA4,PA5,PA6,PA7,PB0,PB1 | 输入上拉 |

### 3. 编写 BSP 代码
- **`pan_bsp.h`**：定义所有引脚宏及 `PAN_BSP_Init` 函数原型。
- **`pan_bsp.c`**：实现初始化逻辑：
  - 调用 `Serial.begin()` 初始化 UART
  - 调用 `Wire.begin()` 初始化 I2C
  - 设置舵机引脚为 OUTPUT 并置低电平
  - 设置按键引脚为 `INPUT_PULLUP`

代码严格遵循命名规范：文件全小写、函数以 `PAN_BSP_` 为前缀、宏全大写。

### 4. 响应团队反馈 – 更换串口为 UART2
**问题**：项目硬件设计实际使用 UART2（PA2, PA3）与 OpenMV 通信，而非 UART3。  
**行动**：
- 修改 `pan_bsp.h` 中的串口号及引脚定义：
  ```c
  #define PAN_BSP_UART_NUM      2
  #define PAN_BSP_UART_TX_PIN   PA2
  #define PAN_BSP_UART_RX_PIN   PA3
  ```
- 同步修改 `pan_bsp.c` 中的串口初始化对象为 `Serial2`。
- 识别出原按键引脚 PA2/PA3 冲突，在日志中提出警告并建议硬件组重新分配按键引脚（例如将 KEY_UP 移至 PA8，KEY_DOWN 移至 PB2），等待硬件确认。

### 5. 输出文档与协作说明
- 提供 BSP 接口说明表，明确每个宏或函数被哪个服务层模块使用（例如 `Serial2` 供 `pan_protocol_service` 使用）。
- 编写注释，提醒上层服务在使用舵机前需调用 `Servo.attach(PAN_BSP_SERVO1_PIN)`。
- 提交代码至 `feature/stm32_bsp` 分支，并通知项目经理进行代码审查。

---

## 三、产出文件清单

| 文件路径 | 说明 |
|----------|------|
| `02_STM32_Firmware/lib/pan_bsp/pan_bsp.h` | BSP 头文件，引脚映射及接口声明 |
| `02_STM32_Firmware/lib/pan_bsp/pan_bsp.c` | BSP 实现文件，硬件初始化代码 |
| `02_STM32_Firmware/lib/pan_bsp/README.md` | 简要说明 BSP 的使用方法及引脚占用情况 |

---

## 四、协作与接口对接

- **与 STM32 服务层工程师**：告知其直接使用 `Serial2` 进行 OpenMV 通信，无需再次调用 `Serial.begin()`；提供按键引脚宏供按键服务读取。
- **与项目经理**：汇报串口变更导致的引脚冲突风险，建议召开硬件协调会。
- **与集成测试工程师**：提供 BSP 自测方法（上电后循环打印按键值、通过串口回环测试等）。

---

## 五、遇到的问题及解决方案

| 问题 | 解决方案 |
|------|----------|
| 初始 UART3 与硬件设计不符 | 快速修改为 UART2，并在日志中明确冲突点 |
| 按键引脚 PA2/PA3 被 UART2 占用 | 提出替代引脚方案（PA8, PB2），待硬件组确认后更新代码 |
| 部分 Arduino 函数在 STM32 上需包含特定头文件 | 查阅 `Arduino_Core_STM32` 文档，添加 `#include <HardwareSerial.h>` 等 |

---

## 六、后续工作计划

1. 等待硬件组确认按键引脚新分配，更新 BSP 代码。
2. 协助服务层工程师进行 BSP 接口验证（例如测试 `Serial2` 收发数据）。
3. 编写 BSP 层单元测试脚本，集成到 CI 流程。

---

**记录人**：STM32 BSP 工程师  
**日期**：2026-04-19  
**审核状态**：待项目经理确认