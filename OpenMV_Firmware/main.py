"""
PAN OpenMV Main Program
主入口：负责系统初始化、模式管理、视觉识别调度以及与 STM32 的串口通信。
"""

import sensor
import time
import pyb
from pan_config import (
    UART_PORT,
    UART_BAUDRATE,
    FRAME_WIDTH,
    FRAME_HEIGHT,
    SENSOR_PIXFORMAT,
    SEND_INTERVAL_MS,
    TARGET_LOST_TIMEOUT_MS
)
from pan_protocol import (
    pan_pack_track_data,
    pan_unpack_frame,
    CMD_MODE_SYNC,
    CMD_HEARTBEAT,
    CMD_ACK
)
from pan_vision import pan_detect_laser, pan_compute_delta, TARGET_LOST_MARKER
from pan_config import RED_THRESHOLD, GREEN_THRESHOLD

# ========== 全局状态 ==========
current_mode = 0x01          # 默认模式一（定点位移），等待 STM32 同步
tracking_enabled = False     # 是否使能追踪数据发送
last_green_seen_time = 0     # 最后一次检测到绿色激光的时间戳 (ms)

# ========== 初始化 UART ==========
uart = pyb.UART(UART_PORT, UART_BAUDRATE, timeout_char=100)

# ========== 初始化摄像头 ==========
sensor.reset()
sensor.set_pixformat(getattr(sensor, SENSOR_PIXFORMAT))
sensor.set_framesize(sensor.QVGA)  # 320x240
sensor.set_windowing((FRAME_WIDTH, FRAME_HEIGHT))
sensor.skip_frames(time=2000)      # 等待摄像头稳定

# 可选：关闭自动白平衡/自动增益以获得稳定颜色阈值
sensor.set_auto_gain(False)
sensor.set_auto_whitebal(False)


def handle_uart_command():
    """
    处理从 STM32 接收到的完整帧。
    根据命令字更新全局状态。
    """
    global current_mode, tracking_enabled

    if not uart.any():
        return

    # 读取所有可用数据
    rx_data = uart.read()
    if not rx_data:
        return

    # 将数据累积到缓冲区（此处简化，每次处理全部数据）
    # 实际项目中可使用循环缓冲区，但 OpenMV 内存足够，直接处理即可
    buffer = rx_data
    while len(buffer) >= 5:
        cmd, data, consumed = pan_unpack_frame(buffer)
        if cmd is None:
            if consumed == 0:
                break
            buffer = buffer[consumed:]  # 丢弃无效部分
            continue

        # 处理有效命令
        if cmd == CMD_MODE_SYNC and len(data) >= 1:
            new_mode = data[0]
            if new_mode in (0x01, 0x02):
                current_mode = new_mode
                tracking_enabled = (current_mode == 0x02)
                # 可回复 ACK（可选）
                ack_frame = pan_pack_frame(CMD_ACK, bytes([CMD_MODE_SYNC, 0x00]))
                uart.write(ack_frame)
                print("Mode synced to:", "Mode1" if current_mode == 0x01 else "Mode2")

        elif cmd == CMD_HEARTBEAT:
            # 心跳包：原样回应
            uart.write(pan_pack_frame(CMD_HEARTBEAT, b''))

        # 其他命令可根据需要扩展

        buffer = buffer[consumed:]


def main_loop():
    """
    主循环：处理串口命令，采集图像，计算差值并发送。
    """
    global last_green_seen_time, tracking_enabled

    clock = time.clock()
    last_send_time = 0

    while True:
        clock.tick()

        # 1. 处理串口接收的命令（非阻塞）
        handle_uart_command()

        # 2. 拍照并进行颜色识别
        img = sensor.snapshot()

        # 始终检测红绿激光位置（供内部调试或扩展使用）
        red_pos = pan_detect_laser(img, RED_THRESHOLD)
        green_pos = pan_detect_laser(img, GREEN_THRESHOLD)

        # 更新目标出现时间戳
        current_time = pyb.millis()
        if green_pos is not None:
            last_green_seen_time = current_time

        # 3. 根据当前模式和追踪使能状态发送数据
        if current_mode == 0x02 and tracking_enabled:
            # 检查是否因长时间未检测到目标而暂停发送
            time_since_green = current_time - last_green_seen_time
            if time_since_green > TARGET_LOST_TIMEOUT_MS:
                # 目标丢失超时，停止发送，避免占用带宽
                pass
            else:
                # 按固定频率发送
                if current_time - last_send_time >= SEND_INTERVAL_MS:
                    dx, dy = pan_compute_delta(red_pos, green_pos)
                    frame = pan_pack_track_data(dx, dy)
                    uart.write(frame)
                    last_send_time = current_time

                    # 调试输出（可在 OpenMV IDE 串口终端查看）
                    if dx == TARGET_LOST_MARKER[0] and dy == TARGET_LOST_MARKER[1]:
                        print("[TRACK] Target lost")
                    else:
                        print("[TRACK] dx={}, dy={}".format(dx, dy))

        # 4. 适度延时，控制主循环频率
        # 使用微小的延时让出 CPU，但实际帧率由摄像头帧率决定
        time.sleep_ms(10)


# ========== 启动主循环 ==========
if __name__ == "__main__":
    print("PAN OpenMV Firmware v1.0")
    main_loop()