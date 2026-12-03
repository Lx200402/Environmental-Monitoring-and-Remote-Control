#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
yehuo 远程控制协议测试脚本（对应 services/protocol/frame_codec.h）

接线（板子 USART3，PB10=TX / PB11=RX，115200）：
    USB-TTL 的 RX  -> 板子 PB10
    USB-TTL 的 TX  -> 板子 PB11
    USB-TTL 的 GND -> 板子 GND

帧格式：
    命令帧：AA 55 | cmd | len | payload | XOR | 55 AA
    数据帧：AA 55 | 24 字节 Sensors_Data_Wire | XOR | 55 AA
    XOR 覆盖 cmd 之后的所有字节（数据帧为 24 字节结构体）

用法：
    python remote_test.py --selftest
    python remote_test.py COM8 ping
    python remote_test.py COM8 status
    python remote_test.py COM8 relay 1
    python remote_test.py COM8 fan 50          # 50% -> 占空比 0~19999
    python remote_test.py COM8 servo 90        # 90 度
    python remote_test.py COM8 mode 1          # 1=自动 0=手动
    python remote_test.py COM8 th              # 读阈值
    python remote_test.py COM8 monitor
"""
import sys
import time
import struct

H1, H2, T1, T2 = 0xAA, 0x55, 0x55, 0xAA

CMD_RELAY = 0x01
CMD_BUZZER = 0x02
CMD_SET_TH = 0x03
CMD_GET_TH = 0x04
CMD_AUTO_EN = 0x05
CMD_HEARTBEAT = 0x10
CMD_FAN = 0x11
CMD_SERVO = 0x12
CMD_TH_REPLY = 0x84

SENSOR_FMT = "<ffHffHf"          # temperature, humidity, light, soil, mq2, lux, battery
SENSOR_LEN = struct.calcsize(SENSOR_FMT)   # 24
TH_FMT = "<fffffB3s"             # 5 个 float + auto_en + 3 保留
TH_LEN = struct.calcsize(TH_FMT)  # 24


def xor8(b):
    x = 0
    for v in b:
        x ^= v
    return x & 0xFF


def build_frame(cmd, payload=b""):
    body = bytes([cmd, len(payload)]) + payload
    return bytes([H1, H2]) + body + bytes([xor8(body), T1, T2])


class Parser:
    """命令帧 / 数据帧共用的逐字节解析器"""

    def __init__(self):
        self.buf = bytearray()

    def feed(self, b):
        self.buf.append(b)
        while len(self.buf) >= 2 and not (self.buf[0] == H1 and self.buf[1] == H2):
            del self.buf[0]
        if len(self.buf) < 4:
            return None

        # 设备 → App 有三种：0x84 阈值回应、0x10 心跳（命令帧格式）、其余是数据帧。
        if self.buf[2] in (CMD_TH_REPLY, CMD_HEARTBEAT):
            ln = self.buf[3]
            total = 2 + 1 + 1 + ln + 1 + 2
            if len(self.buf) < total:
                return None          # 还没收全，不能当成数据帧去消费
            payload = bytes(self.buf[4:4 + ln])
            ok = (xor8(self.buf[2:4 + ln]) == self.buf[4 + ln]
                  and self.buf[total - 2] == T1 and self.buf[total - 1] == T2)
            if ok:
                cmd = self.buf[2]
                del self.buf[:total]
                return (cmd, payload)
            del self.buf[0]          # 坏帧：丢掉帧头重新同步
            return None

        # 传感器数据帧（固定长度）
        total = 2 + SENSOR_LEN + 1 + 2
        if len(self.buf) < total:
            return None
        payload = bytes(self.buf[2:2 + SENSOR_LEN])
        ok = (xor8(payload) == self.buf[2 + SENSOR_LEN]
              and self.buf[total - 2] == T1 and self.buf[total - 1] == T2)
        del self.buf[:total]
        return ("SENSOR", payload) if ok else None


def decode_sensor(p):
    t, h, light, soil, mq2, lux, bat = struct.unpack(SENSOR_FMT, p)
    return (f"温度 {t:.1f}°C  湿度 {h:.1f}%  光照 {light}%\n"
            f"电池 {bat:.2f}V  土壤 {soil:.1f}  MQ2 {mq2:.0f}  lux {lux}")


def decode_th(p):
    t_hi, t_lo, h_hi, h_lo, l_lo, auto, _ = struct.unpack(TH_FMT, p[:TH_LEN])
    return (f"温度上限 {t_hi:.1f}℃ / 下限 {t_lo:.1f}℃\n"
            f"湿度上限 {h_hi:.1f}% / 下限 {h_lo:.1f}%\n"
            f"光照下限 {l_lo:.0f}%   自动模式 {'开' if auto else '关'}")


def self_test():
    ok = True

    # 1. 组帧：检查 头/长度/尾 和 XOR 校验
    for cmd, pl in [(CMD_RELAY, b"\x01"), (CMD_FAN, struct.pack("<H", 8000)),
                    (CMD_SERVO, struct.pack("<H", 1500)), (CMD_GET_TH, b"")]:
        f = build_frame(cmd, pl)
        body = f[2:-3]
        good = (f[0] == H1 and f[1] == H2 and f[-2] == T1 and f[-1] == T2
                and f[-3] == xor8(body) and len(body) == 2 + len(pl))
        print(f"[{'OK ' if good else 'FAIL'}] 组帧 cmd=0x{cmd:02X} {f.hex(' ')}")
        ok = ok and good

    # 2. 解析数据帧（设备 → App）
    data = struct.pack(SENSOR_FMT, 21.8, 42.0, 79, 0, 0, 0, 0.0)
    f = bytes([H1, H2]) + data + bytes([xor8(data), T1, T2])
    p = Parser()
    got = None
    for b in f:
        r = p.feed(b)
        if r:
            got = r
    good = got == ("SENSOR", data)
    print(f"[{'OK ' if good else 'FAIL'}] 解析数据帧 {len(f)} 字节")
    ok = ok and good

    # 3. 解析 0x84 阈值回应
    th = struct.pack(TH_FMT, 30.0, 8.0, 80.0, 30.0, 20.0, 1, b"\x00\x00\x00")
    f = build_frame(CMD_TH_REPLY, th)
    p = Parser()
    got = None
    for b in f:
        r = p.feed(b)
        if r:
            got = r
    good = got == (CMD_TH_REPLY, th)
    print(f"[{'OK ' if good else 'FAIL'}] 解析阈值回应 {len(f)} 字节")
    ok = ok and good

    # 4. 坏校验必须丢
    bad = bytearray(build_frame(CMD_TH_REPLY, th))
    bad[-3] ^= 0xFF
    p = Parser()
    dropped = all(p.feed(b) is None for b in bad)
    print(f"[{'OK ' if dropped else 'FAIL'}] 坏校验被丢弃")
    return ok and dropped


class Link:
    """串口 或 TCP 二选一：
       串口: COM8
       TCP : tcp://192.168.1.50:9000
    """

    def __init__(self, spec):
        self.ser = None
        self.sock = None
        if spec.startswith("tcp://"):
            import socket
            host, port = spec[6:].split(":")
            self.sock = socket.create_connection((host, int(port)), timeout=3)
            self.sock.settimeout(0.5)
        else:
            import serial
            self.ser = serial.Serial(spec, 115200, timeout=0.5)
            time.sleep(0.2)
            self.ser.reset_input_buffer()

    def read(self, n=1):
        if self.sock is not None:
            import socket
            try:
                return self.sock.recv(n)
            except socket.timeout:
                return b""
        return self.ser.read(n)

    def write(self, data):
        if self.sock is not None:
            self.sock.sendall(data)
        else:
            self.ser.write(data)

    def close(self):
        if self.sock is not None:
            self.sock.close()
        if self.ser is not None:
            self.ser.close()


def run(port, action, arg=None):
    ser = Link(port)
    parser = Parser()

    # 刚连上（尤其经 ESP32）时，客户端注册需要一点时间，稍等一下再发命令
    time.sleep(0.5)

    def wait_frame(timeout=2.5, want=None):
        """等一帧：want=None 表示任意（除心跳），否则等指定命令号"""
        deadline = time.time() + timeout
        while time.time() < deadline:
            b = ser.read(1)
            if b:
                r = parser.feed(b[0])
                if not r or r[0] == CMD_HEARTBEAT:
                    continue            # 心跳帧跳过
                if want is not None and r[0] != want:
                    continue            # 周期数据帧也跳过，继续等目标帧
                return r
        return None

    def send(cmd, payload=b""):
        ser.write(build_frame(cmd, payload))

    if action == "ping":
        send(CMD_HEARTBEAT)
        print("已发心跳，等待数据帧…")
        r = wait_frame()
        print(decode_sensor(r[1]) if r and r[0] == "SENSOR" else f"无回应: {r}")
    elif action == "status":
        r = wait_frame(2.5)
        print(decode_sensor(r[1]) if r and r[0] == "SENSOR" else f"无数据帧: {r}")
    elif action == "relay":
        send(CMD_RELAY, bytes([int(arg)]))
        r = wait_frame()
        print(decode_sensor(r[1]) if r and r[0] == "SENSOR" else f"无回应: {r}")
    elif action == "fan":
        duty = int(int(arg) * 19999 / 100)
        send(CMD_FAN, struct.pack("<H", duty))
        r = wait_frame()
        print(f"风扇占空比 {duty}", "|", decode_sensor(r[1]) if r else "无回应")
    elif action == "servo":
        us = int(500 + int(arg) * 2000 / 180)
        send(CMD_SERVO, struct.pack("<H", us))
        r = wait_frame()
        print(f"舵机脉宽 {us}us", "|", decode_sensor(r[1]) if r else "无回应")
    elif action == "mode":
        send(CMD_AUTO_EN, bytes([int(arg)]))
        print("已发送模式命令:", "自动" if int(arg) else "手动")
        wait_frame()
    elif action == "th":
        send(CMD_GET_TH)
        r = wait_frame(3.0, want=CMD_TH_REPLY)
        print(decode_th(r[1]) if r else "无回应（阈值帧没收到）")
    elif action == "monitor":
        while True:
            r = wait_frame(3.0)
            if r and r[0] == "SENSOR":
                print(time.strftime("%H:%M:%S"), "|", decode_sensor(r[1]).replace("\n", " | "))
    else:
        print(__doc__)

    ser.close()


if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1] == "--selftest":
        print("=== 协议自检 ===")
        sys.exit(0 if self_test() else 1)
    run(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "status",
        sys.argv[3] if len(sys.argv) > 3 else None)
