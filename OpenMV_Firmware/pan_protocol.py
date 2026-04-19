"""
PAN Serial Protocol Module
提供 PAN 帧打包与解包功能，遵循 PAN_Protocol_v1.0。
"""

import struct

# 帧头常量
HEADER = b'\xAA\x55'

# 命令字定义
CMD_TRACK_DATA = 0x01
CMD_HEARTBEAT = 0x02
CMD_ACK = 0x03
CMD_MODE_SYNC = 0x04
CMD_DEBUG = 0xF0


def pan_calc_checksum(cmd: int, length: int, data: bytes) -> int:
    """
    计算校验和：对 cmd + length + data 所有字节累加后取低 8 位。
    """
    total = cmd + length
    for byte in data:
        total += byte
    return total & 0xFF


def pan_pack_frame(cmd: int, data: bytes = b'') -> bytes:
    """
    打包完整 PAN 帧。
    格式：HEADER(2) + CMD(1) + LEN(1) + DATA(N) + CHECKSUM(1)
    """
    length = len(data)
    checksum = pan_calc_checksum(cmd, length, data)
    frame = HEADER + bytes([cmd, length]) + data + bytes([checksum])
    return frame


def pan_pack_track_data(dx: int, dy: int) -> bytes:
    """
    打包追踪差值数据。
    dx, dy 为有符号 16 位整数 (小端字节序)。
    命令字固定为 CMD_TRACK_DATA (0x01)。
    """
    # '<hh' 表示两个有符号 short，小端对齐
    data = struct.pack('<hh', dx, dy)
    return pan_pack_frame(CMD_TRACK_DATA, data)


def pan_pack_heartbeat() -> bytes:
    """
    打包心跳帧。
    数据域为空 (len=0)。
    """
    return pan_pack_frame(CMD_HEARTBEAT, b'')


def pan_pack_ack(acked_cmd: int, status: int) -> bytes:
    """
    打包应答帧。
    数据域包含：被应答的命令字(1B) + 状态(1B)。
    状态：0x00 成功，0x01 失败。
    """
    data = bytes([acked_cmd, status])
    return pan_pack_frame(CMD_ACK, data)


def pan_unpack_frame(buffer: bytes):
    """
    解析缓冲区中的第一个完整帧。
    返回 (cmd, data, consumed_bytes) 如果解析成功，
    否则返回 (None, None, 0)。
    """
    if len(buffer) < 5:  # 至少需要 2(header)+1(cmd)+1(len)+1(checksum) = 5
        return None, None, 0

    # 查找帧头
    idx = buffer.find(HEADER)
    if idx == -1:
        return None, None, len(buffer)  # 丢弃整个缓冲区（或仅丢弃一个字节）

    buffer = buffer[idx:]  # 对齐到帧头开始

    if len(buffer) < 5:
        return None, None, 0

    cmd = buffer[2]
    length = buffer[3]

    frame_total_len = 5 + length  # 头2 + cmd1 + len1 + data N + checksum1
    if len(buffer) < frame_total_len:
        return None, None, 0  # 数据不完整，等待更多字节

    data = buffer[4:4 + length]
    checksum_received = buffer[4 + length]

    # 验证校验和
    checksum_calc = pan_calc_checksum(cmd, length, data)
    if checksum_received != checksum_calc:
        # 校验错误，丢弃帧头两个字节后重试
        return None, None, 2

    # 解析成功
    return cmd, data, frame_total_len