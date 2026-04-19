3. `PAN_File_Structure_v1.0.md`

```markdown
# PAN 项目文件结构规范 v1.0

## 1. 根目录结构
```
PAN_Project/
├── 01_Mechanical/                 # 机械设计文件（CAD、3D 模型）
├── 02_STM32_Firmware/             # STM32 固件工程
├── 03_OpenMV_Firmware/            # OpenMV 固件工程
├── 04_Documents/                  # 所有项目文档
├── 05_Tools/                      # 辅助工具（上位机脚本等）
└── README.md                      # 项目整体说明
```

## 2. STM32 固件目录详细规范
```
02_STM32_Firmware/
├── platformio.ini                 # PlatformIO 配置文件
├── src/
│   └── main.cpp                   # 程序入口，调用 PAN_BSP_Init 和 OSAL 初始化
├── lib/
│   ├── pan_osal/                  # OS 抽象层
│   │   ├── pan_osal.h
│   │   └── pan_osal.c
│   ├── pan_protocol/              # 协议服务
│   │   ├── pan_protocol_service.h
│   │   └── pan_protocol_service.c
│   ├── pan_services/              # 所有业务服务模块
│   │   ├── pan_key_service.h / .c
│   │   ├── pan_pid_service.h / .c
│   │   ├── pan_display_service.h / .c
│   │   └── pan_event_service.h / .c
│   └── pan_app/                   # 应用层
│       ├── pan_app_fsm.h / .c
│       ├── pan_task_ui.h / .c
│       └── pan_task_control.h / .c
├── include/                       # (可选) 公共头文件
└── test/                          # 单元测试代码
```

## 3. OpenMV 固件目录详细规范
```
03_OpenMV_Firmware/
├── src/
│   ├── main.py                    # 主入口脚本
│   ├── pan_protocol.py            # PAN 协议打包/解包模块
│   ├── pan_vision.py              # 红/绿激光识别算法
│   └── pan_utils.py               # 辅助函数
├── lib/                           # 第三方库或自定义模块
├── tests/                         # 测试脚本
└── README.md
```

## 4. Documents 目录文件清单
| 文件名 | 内容说明 |
| :--- | :--- |
| `PAN_Protocol_v1.0.md` | 串口通信协议定义 |
| `PAN_STM32_Architecture_v1.0.md` | STM32 软件架构与 API 规范 |
| `PAN_File_Structure_v1.0.md` | 本文档 |
| `PAN_Test_Plan_v1.0.md` | 测试计划与用例 |
| `PAN_Meeting_Minutes_YYYYMMDD.md` | 会议纪要（按日期存放） |
```
