"""
PAN OpenMV 主程序 (单文件整合版)
集中配置参数、模式管理、视觉识别、串口通信。
直接复制到 OpenMV IDE 中运行即可。
"""

import sensor
import time
import pyb
import struct

# ============================================================================
# 用户可调参数区 —— 直接在 OpenMV IDE 中修改并重新运行即可生效
# ============================================================================

# ----- 颜色阈值 (LAB色彩空间) -----
# 使用 OpenMV IDE 的“阈值编辑器”获取准确值后替换此处
#RED_THRESHOLD   = (30, 100, 15, 127, 15, 127)     # 红色激光
#GREEN_THRESHOLD = (32, 100,-128, -15, 11, 39)
##GREEN_THRESHOLD = (30, 100, -64, -8, -32, 32)     # 绿色激光


# 使用 OpenMV IDE 的“阈值编辑器”获取准确值后替换此处
RED_THRESHOLD   = (10, 100, 2, 125, 8, 127)  
GREEN_THRESHOLD = (40, 100,-128, -20, -20, 127)


# ----- 色块过滤参数 -----
MIN_BLOB_AREA = 2          # 最小面积（过滤噪点）
MAX_BLOB_AREA = 500        # 最大面积（过滤大面积干扰，如反光、衣物）
MERGE_BLOB    = True       # 是否合并相邻色块

# ----- 图像传感器设置 -----
FRAME_WIDTH   = 320
FRAME_HEIGHT  = 240

# 自动控制开关（建议关闭以获得稳定颜色阈值）
SENSOR_AUTO_GAIN   = False   # 关闭自动增益
SENSOR_AUTO_WB     = False   # 关闭自动白平衡
SENSOR_AUTO_EXPOSE = False   # 关闭自动曝光（手动控制亮度）

# 手动曝光与增益调节（仅在关闭自动曝光/增益时生效）
EXPOSURE_US = 800          # 手动曝光时间，单位微秒（范围取决于摄像头，通常 0~50000）
GAIN_DB     = 15             # 手动模拟增益，单位分贝（通常 0~30）

# ----- 串口配置 -----
UART_PORT     = 3
UART_BAUDRATE = 115200

# ----- 通信时序 -----
SEND_INTERVAL_MS       = 40   # 发送间隔，25Hz
TARGET_LOST_TIMEOUT_MS = 500  # 目标丢失后停止发送的超时时间

# ----- 调试选项 -----
DRAW_BLOB_BOX = True         # 是否在图像上绘制识别框
DRAW_INFO_TEXT = True        # 是否显示模式、差值、FPS

# ============================================================================
# 以下为固定逻辑代码，一般无需修改
# ============================================================================

# ----- PAN 协议常量 -----
HEADER = b'\xAA\x55'
CMD_TRACK_DATA = 0x01
CMD_HEARTBEAT = 0x02
CMD_ACK       = 0x03
CMD_MODE_SYNC = 0x04
CMD_DEBUG     = 0xF0

TARGET_LOST_MARKER = (32767, 32767)   # 目标丢失时的特殊标记

# ----- 全局状态 -----
current_mode = 0x01          # 默认模式一（定点位移）
tracking_enabled = False
last_green_seen_time = 0

# ----- 初始化 UART -----
uart = pyb.UART(UART_PORT, UART_BAUDRATE, timeout_char=100)

# ----- 初始化摄像头 -----
sensor.reset()
sensor.set_pixformat(sensor.RGB565)
sensor.set_framesize(sensor.QVGA)
sensor.set_windowing((FRAME_WIDTH, FRAME_HEIGHT))
sensor.skip_frames(time=2000)

# 应用自动控制开关
sensor.set_auto_gain(SENSOR_AUTO_GAIN)
sensor.set_auto_whitebal(SENSOR_AUTO_WB)
sensor.set_auto_exposure(SENSOR_AUTO_EXPOSE)

# 如果关闭了自动曝光/增益，则应用手动设定值
if not SENSOR_AUTO_EXPOSE:
    sensor.set_auto_exposure(False, exposure_us=EXPOSURE_US)
if not SENSOR_AUTO_GAIN:
    sensor.set_auto_gain(False, gain_db=GAIN_DB)


# ============================================================================
# PAN 协议函数（内联，便于单文件使用）
# ============================================================================
def pan_calc_checksum(cmd: int, length: int, data: bytes) -> int:
    total = cmd + length
    for b in data:
        total += b
    return total & 0xFF

def pan_pack_frame(cmd: int, data: bytes = b'') -> bytes:
    length = len(data)
    checksum = pan_calc_checksum(cmd, length, data)
    return HEADER + bytes([cmd, length]) + data + bytes([checksum])

def pan_pack_track_data(dx: int, dy: int) -> bytes:
    data = struct.pack('<hh', dx, dy)
    return pan_pack_frame(CMD_TRACK_DATA, data)

def pan_unpack_frame(buffer: bytes):
    if len(buffer) < 5:
        return None, None, 0
    idx = buffer.find(HEADER)
    if idx == -1:
        return None, None, len(buffer)
    buffer = buffer[idx:]
    if len(buffer) < 5:
        return None, None, 0
    cmd = buffer[2]
    length = buffer[3]
    frame_total_len = 5 + length
    if len(buffer) < frame_total_len:
        return None, None, 0
    data = buffer[4:4+length]
    checksum_received = buffer[4+length]
    if checksum_received != pan_calc_checksum(cmd, length, data):
        return None, None, 2
    return cmd, data, frame_total_len


# ============================================================================
# 视觉识别函数（带面积上限过滤）
# ============================================================================
def detect_laser(img, color_threshold):
    """
    检测指定颜色的光斑，返回 (cx, cy) 和 blob 对象。
    若未检测到或面积不在 [MIN_BLOB_AREA, MAX_BLOB_AREA] 范围内，返回 (None, None)。
    """
    blobs = img.find_blobs(
        [color_threshold],
        pixels_threshold=MIN_BLOB_AREA,
        area_threshold=MIN_BLOB_AREA,
        merge=MERGE_BLOB
    )
    if not blobs:
        return None, None

    # 筛选出面积在允许范围内的色块
    valid_blobs = [b for b in blobs if MIN_BLOB_AREA <= b.area() <= MAX_BLOB_AREA]
    if not valid_blobs:
        return None, None

    # 取面积最大的有效色块
    largest = max(valid_blobs, key=lambda b: b.area())
    return (largest.cx(), largest.cy()), largest


def compute_delta(red_pos, green_pos):
    """计算红绿光斑差值，处理特殊边界情况。"""
    if red_pos is None:
        return 0, 0
    if green_pos is None:
        return TARGET_LOST_MARKER
    return green_pos[0] - red_pos[0], green_pos[1] - red_pos[1]


# ============================================================================
# 串口命令处理
# ============================================================================
def handle_uart_command():
    global current_mode, tracking_enabled
    if not uart.any():
        return
    rx_data = uart.read()
    if not rx_data:
        return
    buffer = rx_data
    while len(buffer) >= 5:
        cmd, data, consumed = pan_unpack_frame(buffer)
        if cmd is None:
            if consumed == 0:
                break
            buffer = buffer[consumed:]
            continue

        if cmd == CMD_MODE_SYNC and len(data) >= 1:
            new_mode = data[0]
            if new_mode in (0x01, 0x02):
                current_mode = new_mode
                tracking_enabled = (current_mode == 0x02)
                ack_frame = pan_pack_frame(CMD_ACK, bytes([CMD_MODE_SYNC, 0x00]))
                uart.write(ack_frame)
                print("Mode synced to:", "Mode1" if current_mode == 0x01 else "Mode2")
        elif cmd == CMD_HEARTBEAT:
            uart.write(pan_pack_frame(CMD_HEARTBEAT, b''))

        buffer = buffer[consumed:]


# ============================================================================
# 调试绘制
# ============================================================================
def draw_debug(img, red_blob, green_blob, dx=None, dy=None, fps=None):
    if DRAW_BLOB_BOX:
        if red_blob:
            x, y, w, h = red_blob.rect()
            img.draw_rectangle(x, y, w, h, color=(255, 0, 0))
            img.draw_cross(red_blob.cx(), red_blob.cy(), color=(255, 0, 0), size=5)
        if green_blob:
            x, y, w, h = green_blob.rect()
            img.draw_rectangle(x, y, w, h, color=(0, 255, 0))
            img.draw_cross(green_blob.cx(), green_blob.cy(), color=(0, 255, 0), size=5)

    if DRAW_INFO_TEXT:
        mode_str = "Mode1" if current_mode == 0x01 else "Mode2"
        img.draw_string(2, 2, mode_str, color=(255, 255, 255), scale=1)
        if current_mode == 0x02 and dx is not None:
            info = "dx={:d} dy={:d}".format(dx, dy)
            img.draw_string(2, 15, info, color=(255, 255, 0), scale=1)
        if fps is not None:
            img.draw_string(2, FRAME_HEIGHT-10, "FPS:{:.1f}".format(fps),
                            color=(255, 255, 255), scale=1)


# ============================================================================
# 主循环
# ============================================================================
def main_loop():
    global last_green_seen_time, tracking_enabled

    clock = time.clock()
    last_send_time = 0

    while True:
        clock.tick()

        # 1. 处理串口命令
        handle_uart_command()

        # 2. 拍照并识别
        img = sensor.snapshot()
        red_pos, red_blob = detect_laser(img, RED_THRESHOLD)
        green_pos, green_blob = detect_laser(img, GREEN_THRESHOLD)

        current_time = pyb.millis()
        if green_pos is not None:
            last_green_seen_time = current_time

        # 3. 计算差值（用于发送和显示）
        dx, dy = compute_delta(red_pos, green_pos)

        # 4. 调试绘制
        draw_debug(img, red_blob, green_blob, dx, dy, clock.fps())

        # 5. 发送追踪数据（模式二且使能）
        if current_mode == 0x02 and tracking_enabled:
            time_since_green = current_time - last_green_seen_time
            if time_since_green <= TARGET_LOST_TIMEOUT_MS:
                if current_time - last_send_time >= SEND_INTERVAL_MS:
                    frame = pan_pack_track_data(dx, dy)
                    uart.write(frame)
                    last_send_time = current_time
                    if dx == TARGET_LOST_MARKER[0] and dy == TARGET_LOST_MARKER[1]:
                        print("[TRACK] Target lost")
                    else:
                        print("[TRACK] dx={}, dy={}".format(dx, dy))

        # 6. 微小延时
        time.sleep_ms(10)


# ============================================================================
# 启动
# ============================================================================
if __name__ == "__main__":
    print("PAN OpenMV Firmware v1.3")
    main_loop()