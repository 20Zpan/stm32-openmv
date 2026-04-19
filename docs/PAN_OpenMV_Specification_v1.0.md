`PAN_OpenMV_Specification_v1.0.md`

```markdown
# PAN OpenMV 固件开发规范 v1.0

## 1. 概述
本文档规定 PAN 项目中 OpenMV Cam 端固件的功能需求、软件架构、识别算法要求以及与 STM32 的通信规范。OpenMV 作为视觉协处理器，**仅负责图像识别与坐标差值计算**，不参与舵机控制逻辑。

## 2. 功能需求

### 2.1 模式一（定点位移）
- OpenMV 处于 **待机监听状态**，不主动发送数据。
- 接收 STM32 发来的 `PAN_CMD_MODE_SYNC`（模式同步），确认当前为模式一。
- 可响应 `PAN_CMD_HEARTBEAT` 等管理帧。

### 2.2 模式二（智能追踪）
- **红/绿激光识别**：实时检测摄像头视野内的红色激光斑和绿色激光斑。
- **差值计算**：以红色激光为“追踪者”，绿色激光为“目标”，计算两光斑中心的像素坐标差值（Δx, Δy）。
- **数据发送**：以不低于 **20Hz** 的频率，将差值数据通过 UART 发送给 STM32，帧格式遵循《PAN 串行通信协议 v1.0》。

## 3. 差值数据设计理由（重要）
### 3.1 问题背景
- OpenMV 只能获取 **像素坐标**（例如 (120, 80)）。
- 舵机控制需要 **角度坐标**（例如 (45°, 30°)）。
- 像素到角度的映射关系受摄像头安装位置、镜头视场角、舵机初始角度等多因素影响，**不应在 OpenMV 端固化映射公式**，否则系统耦合度过高，调试困难。

### 3.2 解决方案
OpenMV **只计算并发送两光斑的像素差值**：
```
Δx = X_green - X_red
Δy = Y_green - Y_red
```
- 当红色激光已对准绿色激光时，Δx ≈ 0，Δy ≈ 0。
- STM32 端根据差值大小与符号，通过 PID 算法控制舵机向减小差值的角度方向运动。
- 像素差值与舵机转动角速度/角度的比例关系由 STM32 端的 PID 参数调节，**完全解耦**。

### 3.3 特殊情况处理
- **仅检测到红色激光**：Δx = 0，Δy = 0（即认为目标在当前位置）。
- **仅检测到绿色激光**：发送一个特殊标记值（例如 Δx = 32767, Δy = 32767）通知 STM32 目标出现但追踪者未就绪。
- **两者均未检测到**：停止发送追踪数据，或发送心跳包。

## 4. 软件架构

### 4.1 文件结构
```
03_OpenMV_Firmware/
├── src/
│   ├── main.py                    # 主入口，启动调度与通信任务
│   ├── pan_protocol.py            # 协议打包/解包模块
│   ├── pan_vision.py              # 红/绿激光识别与差值计算
│   └── pan_config.py              # 配置参数（阈值、串口、频率等）
├── tests/
│   └── test_vision.py             # 识别算法离线测试脚本
└── README.md
```

### 4.2 模块职责

| 模块 | 职责 |
| :--- | :--- |
| `main.py` | 系统初始化、主循环调度、响应 STM32 命令。 |
| `pan_protocol.py` | 提供 `pack_frame(cmd, data)` 和 `unpack_frame(buffer)` 函数，严格遵循 PAN 协议。 |
| `pan_vision.py` | 实现 `detect_red_laser(img)` 和 `detect_green_laser(img)`，返回光斑中心坐标；实现 `compute_delta(red_pos, green_pos)` 返回差值。 |
| `pan_config.py` | 集中存放所有可调参数：颜色阈值、串口波特率、发送频率、图像分辨率等。 |

## 5. 关键接口定义（Python 伪代码）

### 5.1 协议模块
```python
# pan_protocol.py
import struct

HEADER = b'\xAA\x55'

def pack_frame(cmd: int, data: bytes = b'') -> bytes:
    """打包完整帧"""
    length = len(data).to_bytes(1, 'little')
    checksum = (cmd + length[0] + sum(data)) & 0xFF
    return HEADER + bytes([cmd]) + length + data + bytes([checksum])

def pack_track_data(dx: int, dy: int) -> bytes:
    """打包追踪差值数据，dx/dy 为有符号16位整数"""
    data = struct.pack('<hh', dx, dy)
    return pack_frame(0x01, data)
```

### 5.2 视觉识别模块
```python
# pan_vision.py
import sensor, image, time
from pan_config import *

def detect_laser(img, color):
    """检测指定颜色的光斑，返回 (cx, cy) 或 None"""
    blobs = img.find_blobs([color], pixels_threshold=10, area_threshold=10)
    if blobs:
        # 取面积最大的色块
        largest = max(blobs, key=lambda b: b.area())
        return largest.cx(), largest.cy()
    return None

def compute_delta(red_pos, green_pos):
    """计算差值，返回 (dx, dy)"""
    if red_pos is None:
        return (0, 0)  # 无追踪者，差值为零
    if green_pos is None:
        return (32767, 32767)  # 特殊标记：目标丢失
    return (green_pos[0] - red_pos[0], green_pos[1] - red_pos[1])
```

### 5.3 主循环逻辑
```python
# main.py
import sensor, time, pyb
from pan_protocol import *
from pan_vision import *
from pan_config import *

uart = pyb.UART(3, 115200, timeout_char=100)

def main():
    sensor.reset()
    sensor.set_pixformat(sensor.RGB565)
    sensor.set_framesize(sensor.QVGA)
    sensor.skip_frames(time=2000)

    while True:
        # 1. 检查串口命令（非阻塞）
        if uart.any():
            cmd = uart.read(1)
            # 解析完整帧并处理（此处省略状态机细节）

        # 2. 拍照并识别
        img = sensor.snapshot()
        red_pos = detect_laser(img, RED_THRESHOLD)
        green_pos = detect_laser(img, GREEN_THRESHOLD)

        # 3. 仅在模式二且使能追踪时发送数据（由 STM32 指令控制）
        if tracking_enabled:
            dx, dy = compute_delta(red_pos, green_pos)
            frame = pack_track_data(dx, dy)
            uart.write(frame)

        time.sleep_ms(50)  # 约 20Hz 发送频率
```

## 6. 配置参数示例（pan_config.py）
```python
# 颜色阈值 (LAB 色彩空间，需现场调试)
RED_THRESHOLD   = (30, 100, 15, 127, 15, 127)   # 示例值
GREEN_THRESHOLD = (30, 100, -64, -8, -32, 32)   # 示例值

# 串口设置
UART_BAUDRATE = 115200

# 识别参数
MIN_BLOB_AREA = 10
SEND_INTERVAL_MS = 40  # 25Hz
```

## 7. 通信时序要求
- 上电后，OpenMV 应等待 STM32 发送 `PAN_CMD_MODE_SYNC` 命令，以确认当前工作模式。
- 在模式二下，连续发送追踪数据，帧间隔不超过 **50ms**。
- 若连续 **500ms** 未检测到绿色激光，可暂停发送追踪数据以节省带宽。
- 收到未知命令时，应回复 `PAN_CMD_ACK`（状态为失败）或忽略。

## 8. 测试与调试
- **单独测试识别**：在 OpenMV IDE 中运行识别脚本，观察画面中红/绿激光的识别框是否准确。
- **串口输出检查**：使用 USB-TTL 模块连接 OpenMV 串口，用 PC 端串口助手查看发送的十六进制数据是否符合协议格式。
- **与 STM32 联调**：先发送固定差值（如 dx=10, dy=0），观察舵机是否向正确方向移动，再接入真实识别数据。

## 9. 命名与代码规范
- 文件名全小写，下划线分隔。
- 函数名使用 `pan_` 前缀，如 `pan_pack_track_data()`。
- 常量全大写。
- 关键算法函数需添加英文注释说明输入输出。
```
