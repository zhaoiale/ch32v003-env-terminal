#!/usr/bin/env python3
"""CH32V003 环境终端最小上位机示例。

用法：
    python host_demo.py --port COM5
    python host_demo.py --port /dev/ttyUSB0 --page 2
    python host_demo.py --port COM5 --led 255,0,0 --interval 1000

依赖：pip install pyserial
"""

import argparse
import struct
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("需要 pyserial：pip install pyserial")


def crc8(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b

        for _ in range(8):
            if crc & 0x80:
                crc = ((crc << 1) ^ 0x07) & 0xFF
            else:
                crc = (crc << 1) & 0xFF
    return crc


def build_frame(cmd: int, payload: bytes = b"") -> bytes:
    body = bytes([len(payload), cmd]) + payload
    return b"\xAA\x55" + body + bytes([crc8(body)])


def parse_reports(ser: serial.Serial, seconds: float) -> None:
    buf = b""
    deadline = time.time() + seconds
    while time.time() < deadline:
        buf += ser.read(64)
        while True:
            start = buf.find(b"\xAA\x55")
            if start < 0:
                buf = buf[-1:]
                break
            if len(buf) < start + 3:
                break
            length = buf[start + 2]
            total = 5 + length
            if len(buf) < start + total:
                break

            body = buf[start + 2 : start + 4 + length]
            crc = buf[start + 4 + length]
            if crc8(body) == crc:
                cmd = buf[start + 3]
                data = buf[start + 4 : start + 4 + length]
                handle_frame(cmd, data)
            buf = buf[start + total :]


def handle_frame(cmd: int, data: bytes) -> None:
    if cmd == 0x82 and len(data) >= 7:
        temp = struct.unpack("<h", data[0:2])[0] / 100.0
        hum = struct.unpack("<H", data[2:4])[0] / 100.0
        flags = data[4]
        uptime = struct.unpack("<H", data[5:7])[0]
        print(
            f"温度 {temp:6.2f} °C   湿度 {hum:6.2f} %RH   "
            f"flags=0x{flags:02X}   uptime={uptime}s"
        )
    elif cmd == 0x81 and len(data) >= 2:
        print(f"PING 应答：固件 {data[0]}.{data[1]}")
    elif cmd == 0x87 and len(data) >= 5:
        interval = struct.unpack("<H", data[3:5])[0]
        print(f"INFO：固件 {data[0]}.{data[1]}，芯片 0x{data[2]:02X}，周期 {interval}ms")
    elif cmd == 0xEE and len(data) >= 1:
        print(f"设备返回错误：未知命令 0x{data[0]:02X}")
    else:
        print(f"收到 CMD 0x{cmd:02X}，数据 {data.hex(' ')}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True, help="COM5 / /dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float, default=10.0, help="监听时长")
    ap.add_argument("--page", type=int, choices=[0, 1, 2], help="切换显示页")
    ap.add_argument("--led", help="设置灯色，格式 R,G,B，如 255,0,0")
    ap.add_argument("--interval", type=int, help="上报周期 ms（500~60000）")
    args = ap.parse_args()

    ser = serial.Serial(args.port, args.baud, timeout=0.1)
    time.sleep(0.2)
    ser.reset_input_buffer()

    if args.page is not None:
        ser.write(build_frame(0x05, bytes([args.page])))
    if args.led:
        r, g, b = (int(x) for x in args.led.split(","))
        ser.write(build_frame(0x03, bytes([r, g, b])))
    if args.interval is not None:
        ser.write(build_frame(0x04, struct.pack("<H", args.interval)))

    ser.write(build_frame(0x01))
    parse_reports(ser, args.seconds)


if __name__ == "__main__":
    main()
