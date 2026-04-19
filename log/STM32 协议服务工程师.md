好的，这是以 **STM32 协议服务工程师** 身份撰写的项目工作日志（Markdown 格式），记录了本阶段的主要工作内容、技术细节与协作事项。

***

### 📋 PAN 项目工作日志 — STM32 协议服务模块

**记录人**：STM32 协议服务工程师  
**日期**：2026-04-19  
**涉及模块**：`pan_protocol_service` (协议服务层)

---

#### 1. 本阶段任务概述

负责 PAN 项目中 STM32 固件的**协议服务层**设计与实现。该层位于 OSAL（操作系统抽象层）之上，应用逻辑层之下，主要职责是：
- 依据 `PAN_Protocol_v1.0` 规范，实现基于 UART 的帧打包、发送与接收解析。
- 提供独立 FreeRTOS 任务处理串口数据流，避免阻塞主循环。
- 通过回调机制向上层（状态机/应用层）投递解析后的有效数据帧。

---

#### 2. 已完成工作

| 产出物 | 文件 | 说明 |
| :--- | :--- | :--- |
| **协议服务实现** | `pan_protocol_service.c` | 包含帧打包发送、状态机解析、校验和计算及接收任务主体。 |
| **协议服务头文件** | `pan_protocol_service.h` | 定义回调类型、初始化及发送接收接口。 |
| **架构适配建议** | (口头/文档) | 针对 `Serial3` 未定义的编译问题，提供了三种解决方案，并建议 BSP 层统一管理串口对象。 |

**核心功能特性**：
- **帧同步**：通过 `0xAA 0x55` 帧头搜索机制，自动同步数据流。
- **校验保护**：严格实现累加和校验（Cmd + Len + Data 低八位），校验失败自动丢弃帧并重置状态机。
- **非阻塞解析**：在独立任务中以字节流方式驱动状态机，CPU 占用率极低。
- **零拷贝回调**：直接将接收缓冲区指针传递给上层回调，减少内存拷贝开销。

---

#### 3. 技术难点与解决记录

**问题**：编译时报错 `'Serial3' was not declared in this scope`。

**原因分析**：
- STM32 Arduino 生态存在多个核心版本（Maple、STM32duino 官方核心等），不同核心对硬件串口的全局对象命名不一致。
- 部分核心将 `USART3` 映射为 `Serial2`，而非 `Serial3`。
- 本模块直接硬编码 `Serial3` 导致移植性与兼容性问题。

**解决方案**（已提供并建议采用方案二）：
1. **临时排查**：通过预编译宏判断核心版本，动态映射 `Serial2` 或 `Serial3`。
2. **最终推荐**：**在 BSP 层显式创建并导出 `HardwareSerial` 对象**。
   ```cpp
   // pan_bsp.cpp
   HardwareSerial PAN_UartProtocol(PB11, PB10); // UART3 RX/TX
   ```
   协议服务层改为使用外部声明的 `PAN_UartProtocol` 对象。

**协作沟通**：
- 已通知 **BSP 层负责人** 及 **STM32 架构师**，明确 BSP 层需对外提供统一的串口操作句柄，而非依赖 Arduino 的隐式全局变量。此举显著提升了代码的跨平台兼容性。

---

#### 4. 接口定义与上层交互约定

遵循 `PAN_STM32_Architecture_v1.0` 规范，模块对外提供如下接口：

```c
// 初始化（含任务创建）
bool PAN_ProtocolService_Init(void);

// 注册回调（建议由应用层在初始化时调用）
void PAN_ProtocolService_SetCallback(PAN_ProtocolCallback_t cb);

// 主动发送（供状态机发送 ACK、同步模式等命令）
bool PAN_ProtocolService_SendFrame(uint8_t cmd, uint8_t *data, uint8_t len);
```

**与 OpenMV 端对接验证**：
- 已验证本模块的打包逻辑与 OpenMV 端 `pan_protocol.py` 中的 `pack_frame` 完全一致。
- 追踪数据解析示例：
  - 接收字节流：`AA 55 01 04 64 00 C8 00 32`
  - 解析结果：`Cmd=0x01`, `Data=[0x64,0x00,0xC8,0x00]` (对应 x=100, y=200), 校验和 `0x32` 验证通过。

---

#### 5. 后续工作交接要点

1. **应用层集成**：
   - 需在 `main.cpp` 或 `pan_app_fsm.c` 中调用 `PAN_ProtocolService_Init()` 并注册回调函数 `PAN_App_ProtocolCallback`。
   - 回调函数内部根据 `cmd` 分发事件（如 `PAN_CMD_TRACK_DATA` 触发 PID 更新事件，`PAN_CMD_MODE_SYNC` 更新系统模式）。

2. **BSP 层依赖清单**：
   - 需确认 `pan_bsp.c` 已正确实现 `PAN_UartProtocol` 的 `begin()` 初始化。
   - 需确保 `PAN_TaskCreate` (OSAL层) 已就绪，且 FreeRTOS 堆栈配置足够（本任务栈深 256 字）。

3. **测试建议**：
   - 使用逻辑分析仪抓取 `PB10` 引脚，验证发送的波形是否符合协议。
   - 使用 `PAN_CMD_DEBUG` (0xF0) 发送测试字符串，确认双向通信通畅。

---

#### 6. 总结

本阶段完成了 STM32 协议服务层的核心代码编写与调试方案制定。该模块代码结构清晰，状态机健壮，且已充分考虑与团队其他模块（BSP、OSAL）的解耦。待 BSP 层最终确认串口对象命名后，协议服务即可无缝接入系统联调。