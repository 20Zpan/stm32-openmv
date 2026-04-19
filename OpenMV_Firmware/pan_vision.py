"""
PAN Vision Module
负责红/绿激光色块检测，并计算两者中心的像素差值。
"""

import sensor
import image
from pan_config import (
    RED_THRESHOLD,
    GREEN_THRESHOLD,
    MIN_BLOB_AREA,
    MERGE_BLOB
)

# 特殊标记值：目标丢失时的差值
TARGET_LOST_MARKER = (32767, 32767)


def pan_detect_laser(img: image.Image, color_threshold):
    """
    检测图像中指定颜色阈值的光斑。
    返回面积最大的色块中心坐标 (cx, cy)，若无则返回 None。
    """
    blobs = img.find_blobs(
        [color_threshold],
        pixels_threshold=MIN_BLOB_AREA,
        area_threshold=MIN_BLOB_AREA,
        merge=MERGE_BLOB
    )
    if blobs:
        # 取面积最大的色块作为有效光斑
        largest_blob = max(blobs, key=lambda b: b.area())
        return largest_blob.cx(), largest_blob.cy()
    return None


def pan_compute_delta(red_pos, green_pos):
    """
    计算红绿光斑的像素差值 (dx, dy) = (green.x - red.x, green.y - red.y)。
    若 red 未检测到：返回 (0, 0) 表示无法确定差值。
    若 red 存在但 green 未检测到：返回特殊标记 (32767, 32767)。
    """
    if red_pos is None:
        # 追踪者（红色激光）不在视野内，无法提供有效差值
        return 0, 0

    if green_pos is None:
        # 目标（绿色激光）丢失
        return TARGET_LOST_MARKER

    dx = green_pos[0] - red_pos[0]
    dy = green_pos[1] - red_pos[1]
    return dx, dy