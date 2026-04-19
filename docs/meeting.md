### 📡 Part 1: 通信基石 — 统一的PAN串行通信协议

为避免数据混乱，PAN项目必须定义一套基于“帧”的串口通信协议，确保稳定可靠。

*   **PAN帧格式定义**：建议采用 **`帧头 (2Byte)`** + **`命令字 (1Byte)`** + **`数据长度 (1Byte)`** + **`数据 (N Byte)`** + **`校验和 (1Byte)`** 的格式。
    *   `帧头`：`0xAA 0x55`，用于识别一帧数据的开始。
    *   `命令字`：标识数据包类型，如 `0x01` 为模式2追踪数据，`0x02` 为心跳包。
    *   `校验和`：采用累加和校验，对“命令字+数据长度+数据段”所有字节求和后取低8位，以保证数据完整性。
*   **OpenMV端要求**：使用Python的 `struct.pack()` 函数打包数据，并通过UART发送。OpenMV应实现 `pan_protocol.py` 模块，至少包含 `pan_pack_coordinates(cmd, x, y)` 和 `pan_pack_heartbeat()` 等函数。

---

### 🧱 Part 2: STM32固件架构 — 清晰分层的PAN软件架构

STM32端是项目核心，建议采用分层、模块化的软件架构。由于你们使用了Arduino生态，BSP层的工作量大大减少，可以将重点放在上层抽象。

*   **BSP (Board Support Package) 板级支持层**
    *   **工作内容**：直接调用Arduino库和 `stm32freertos.h` 等，完成硬件初始化。工作极少。
    *   **产出示例**：`pan_bsp_init()` 函数。

*   **OSAL (OS Abstraction Layer) 操作系统抽象层**
    *   **工作内容**：封装FreeRTOS的API，方便未来移植。例如，创建任务时不应直接调用 `xTaskCreate`，而是调用你们自己封装的 `PAN_TaskCreate`。
    *   **接口示例**：
        ```c
        // pan_osal.h
        typedef void (*PAN_TaskFunction_t)(void *); 
        bool PAN_TaskCreate(PAN_TaskFunction_t pxTaskCode, const char *pcName, 
                            uint16_t usStackDepth, void *pvParameters, 
                            UBaseType_t uxPriority, TaskHandle_t *pxCreatedTask);
        ```

*   **Service Layer 服务层**
    *   **核心思想**：提供与具体业务无关的通用服务。
    *   **包含的服务**：
        *   **`pan_protocol_service`**：解析和打包PAN串口协议。
        *   **`pan_key_service`**：按键扫描、消抖及长按/短按事件识别。
        *   **`pan_pid_service`**：位置式PID算法模块，提供标准的 `PAN_PID_Init()` 和 `PAN_PID_Calculate()` 函数。
        *   **`pan_event_service`**：基于队列或信号量的事件系统，实现模块间通信，例如将按键事件转换为系统内部事件。
    *   **接口示例**：
        ```c
        // pan_key_service.h
        typedef enum { PAN_KEY_PRESS = 0, PAN_KEY_LONG_PRESS, PAN_KEY_RELEASE } PAN_KeyEvent_t;
        bool PAN_KeyService_Init(void);
        PAN_KeyEvent_t PAN_KeyService_GetEvent(uint8_t *key_id);
        ```

*   **Application Layer 应用逻辑层**
    *   **核心思想**：纯粹的业务逻辑，调用下层API完成功能，是状态机和模式切换的实现地。
    *   **状态机**：管理不同模式下的系统行为。
    *   **包含的任务**：`Task_OLED`、`Task_AppCtrl`（核心状态机，处理业务逻辑，接收事件并调度）、`Task_UART`（负责协议收发）等。

*   **基于事件驱动的FreeRTOS架构**
    *   **核心设计**：对于较复杂的系统，建议采用事件驱动的状态机架构，能有效解耦模块，提升系统可维护性。核心原则是：中断只发事件通知，**不在中断里处理业务**。

---

### 👥 Part 3: 团队任务分工与协作表

清晰的人员分工是项目成功的关键。以下是按模块划分的任务安排，共需**10人**（含你）。

| 角色 (Role) | 人数 | 负责任务 (Tasks) | 产出要求 |
| :--- | :--- | :--- | :--- |
| **项目经理 (PM)** | 1人 (你) | 项目规划、接口定义、进度追踪、代码审查。 | 确保各模块接口对齐，把控项目节奏。 |
| **STM32架构师** | 1人 | **OSAL层封装**、定义内部事件标准、分配任务优先级和栈大小。 | `pan_osal.h/c` 及内部事件定义文档。 |
| **STM32 服务层工程师 (3人)** | 1人 | **串口协议服务**，按PAN协议解包/打包。 | `pan_protocol_service.h/c`。 |
| | 1人 | **按键服务**，实现长按/短按识别，将按键动作转为内部事件。 | `pan_key_service.h/c`。 |
| | 1人 | **舵机PID服务**，实现位置式PID算法，平滑控制舵机。 | `pan_pid_service.h/c`。 |
| **STM32 应用层工程师 (2人)** | 1人 | **系统状态机**，编写核心业务逻辑，响应事件，切换状态。 | `pan_app_fsm.h/c`。 |
| | 1人 | **UI显示任务**，刷新OLED，显示当前状态和点位。 | `pan_task_ui.h/c`。 |
| **OpenMV 视觉工程师 (2人)** | 1人 | 实现**红/绿激光识别**算法，**调用PAN协议**打包数据发送。 | `pan_vision.py` 及 `pan_protocol.py`。 |
| | 1人 | 实现**OpenMV端状态机**，响应指令，管理识别流程。 | `main.py`，负责整体逻辑调度。 |
| **集成测试工程师** | 1人 | **搭建测试环境**、编写测试用例、执行分模块和集成测试。 | 测试报告。 |

---

### 📂 Part 4: 项目文件结构与命名规范

*   **代码仓库目录结构**
    ```text
    PAN_Project/
    ├── 01_Mechanical/             # 机械结构、3D模型
    ├── 02_STM32_Firmware/         # STM32固件 (PlatformIO/Arduino工程)
    │   ├── lib/                   # 本项目封装的库
    │   │   ├── pan_osal/          # OS抽象层
    │   │   ├── pan_protocol/      # 协议服务
    │   │   ├── pan_services/      # 按键、PID等所有服务
    │   │   └── pan_app/           # 应用层（状态机、任务）
    │   ├── src/                   # main.cpp
    │   └── platformio.ini
    ├── 03_OpenMV_Firmware/        # OpenMV固件
    │   ├── src/
    │   │   ├── pan_vision.py
    │   │   ├── pan_protocol.py
    │   │   └── main.py
    │   └── README.md
    ├── 04_Documents/              # 所有项目文档
    │   ├── PAN_Protocol_v1.0.pdf
    │   ├── PAN_STM32_API_v1.0.pdf
    │   └── PAN_Test_Plan.pdf
    ├── 05_Tools/                  # 可选的上位机等辅助工具
    └── README.md
    ```

*   **命名规范**：统一使用 `PAN_` 前缀，采用大驼峰命名法（PascalCase）或下划线命名法（snake_case）。例如，函数名用 `PAN_ModuleName_FunctionName`，宏/常量用 `PAN_MODULE_NAME_CONSTANT`。

---

### 🛠️ Part 5: 开发管理与协作建议

1.  **分阶段推进**：建议项目分为四个阶段推进：**`阶段一`**（底层搭建：STM32 BSP/OSAL & 串口协议）、**`阶段二`**（服务实现：按键、PID、OLED驱动）、**`阶段三`**（业务整合：STM32状态机 & OpenMV识别）、**`阶段四`**（系统集成测试）。
2.  **版本控制**：使用Git进行版本管理，采用 **`master`**（稳定版）、**`develop`**（开发主分支）、**`feature/模块名`** 分支模型。
3.  **协作与沟通**：可参考以下时间表。
    *   **每周一**：召开30分钟全体站会，同步进度。
    *   **每周五**：核心成员（PM和架构师）进行代码审查（Code Review）。
    *   **接口变更**：必须通过邮件列表通知所有相关成员。

项目核心是先固化通信协议和内部接口。另外，紧急复位键的逻辑需要特别注意，当四个坐标点ABcd都有数据时，复位键才会生效，会直接停止定轨运行并移动到四个点的平均值位置。
