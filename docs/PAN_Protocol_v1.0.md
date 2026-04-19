1. `PAN_Protocol_v1.0.md`

# PAN 项目串行通信协议 v1.0

## 1. 概述
本文档定义了 PAN 项目中 OpenMV 与 STM32F103C8T6 之间通过 UART 进行数据交换的帧格式与通信规则。所有数据传输均采用小端字节序（Little-Endian）。

## 2. 物理层规格
- **接口**：UART
- **波特率**：115200 bps
- **数据位**：8
- **停止位**：1
- **校验位**：无
- **流控**：无

## 3. 帧格式定义
每一帧数据由以下字段顺序组成：

| 字段 | 长度 (Byte) | 描述 |
| :--- | :--- | :--- |
| 帧头 (Header) | 2 | 固定为 `0xAA 0x55`，用于帧同步 |
| 命令字 (Cmd) | 1 | 标识数据包类型 |
| 数据长度 (Len) | 1 | 指示后续 **Data** 字段的字节数，范围 0~255 |
| 数据域 (Data) | N | 有效载荷，长度由 **Len** 指定 |
| 校验和 (Checksum) | 1 | 对 **Cmd + Len + Data** 所有字节累加和的低 8 位 |

**示例帧**：`AA 55 01 04 64 00 C8 00 32`

## 4. 命令字定义
| 命令字 | 名称 | 方向 | 数据域说明 |
| :--- | :--- | :--- | :--- |
| `0x01` | PAN_CMD_TRACK_DATA | OpenMV → STM32 | 追踪模式下目标坐标。Data: X(2B) + Y(2B)，均为有符号16位整数，单位像素。 |
| `0x02` | PAN_CMD_HEARTBEAT | 双向 | 心跳包，保持连接检测。Data 可为空（Len=0）。 |
| `0x03` | PAN_CMD_ACK | 双向 | 应答帧。Data: 被应答的命令字(1B) + 状态(1B)，状态 `0x00` 成功，`0x01` 失败。 |
| `0x04` | PAN_CMD_MODE_SYNC | STM32 → OpenMV | 模式同步通知。Data: 当前模式(1B)，`0x01` 模式一，`0x02` 模式二。 |
| `0xF0` | PAN_CMD_DEBUG | 双向 | 调试信息，ASCII字符串。 |

## 5. 数据打包示例（伪代码）
### OpenMV 端 (Python)
```python
import struct

def pan_pack_track_data(x, y):
    header = b'\xAA\x55'
    cmd = b'\x01'
    data = struct.pack('<hh', x, y)   # 小端，两个有符号 short
    length = len(data).to_bytes(1, 'little')
    checksum = (0x01 + length[0] + sum(data)) & 0xFF
    return header + cmd + length + data + checksum.to_bytes(1, 'little')
```

### STM32 端 (C)
```c
typedef struct {
    uint8_t header[2];
    uint8_t cmd;
    uint8_t len;
    uint8_t *data;
    uint8_t checksum;
} PAN_Frame_t;

// 校验函数
uint8_t pan_calc_checksum(PAN_Frame_t *frame) {
    uint32_t sum = frame->cmd + frame->len;
    for (int i = 0; i < frame->len; i++) sum += frame->data[i];
    return (uint8_t)(sum & 0xFF);
}
```

## 6. 通信时序
- OpenMV 在追踪模式下，以不低于 20Hz 的频率发送 `PAN_CMD_TRACK_DATA`。
- STM32 上电或模式切换后，应主动发送 `PAN_CMD_MODE_SYNC` 告知 OpenMV 当前模式。
- 接收方在收到未知命令或校验错误时，应丢弃该帧。

## 7. 版本历史
| 版本 | 日期 | 修改内容 | 作者 |
| :--- | :--- | :--- | :--- |
| v1.0 | 2026-04-18 | 初始版本，定义基本帧格式与命令字 | PAN Team |
