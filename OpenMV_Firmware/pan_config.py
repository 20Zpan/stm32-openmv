"""
PAN OpenMV Configuration File
集中存放所有可调参数：颜色阈值、串口设置、图像参数等。
"""

# ========== 颜色阈值 (LAB色彩空间) ==========
# 注意：实际阈值需在 OpenMV IDE 中使用“阈值编辑器”现场调试获取
# 以下为参考值，请根据实际激光笔亮度和环境光调整
RED_THRESHOLD = (30, 100, 15, 127, 15, 127)
GREEN_THRESHOLD = (30, 100, -64, -8, -32, 32)

# ========== 串口配置 ==========
UART_PORT = 3          # OpenMV 的 UART3 (P4 TX, P5 RX)
UART_BAUDRATE = 115200

# ========== 图像传感器配置 ==========
FRAME_WIDTH = 320      # QVGA 分辨率
FRAME_HEIGHT = 240
SENSOR_PIXFORMAT = "RGB565"  # sensor.RGB565

# ========== 识别参数 ==========
MIN_BLOB_AREA = 10     # 过滤小面积噪点的最小像素数
MERGE_BLOB = True      # 是否合并相邻色块

# ========== 通信时序 ==========
SEND_INTERVAL_MS = 40  # 发送间隔 (ms)，对应 25Hz 发送频率
TARGET_LOST_TIMEOUT_MS = 500  # 目标丢失后停止发送的超时时间