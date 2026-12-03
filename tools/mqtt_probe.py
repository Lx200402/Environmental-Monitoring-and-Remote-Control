#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""最小 MQTT 订阅端：验证 ESP32 有没有往 broker 发数据"""
import socket
import sys
import time

HOST = sys.argv[1] if len(sys.argv) > 1 else "broker.emqx.io"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 1883
TOPIC = sys.argv[3] if len(sys.argv) > 3 else "yehuo/#"
SECS = int(sys.argv[4]) if len(sys.argv) > 4 else 12


def enc_str(s):
    b = s.encode()
    return len(b).to_bytes(2, "big") + b


def enc_len(n):
    out = bytearray()
    while True:
        d = n % 128
        n //= 128
        out.append(d | (0x80 if n > 0 else 0))
        if n == 0:
            return bytes(out)


def packet(fh, body):
    return bytes([fh]) + enc_len(len(body)) + body


def main():
    s = socket.create_connection((HOST, PORT), timeout=5)
    cid = enc_str("yehuo-probe-%d" % (int(time.time()) % 10000))
    body = enc_str("MQTT") + bytes([4, 0x02]) + (60).to_bytes(2, "big") + cid
    s.sendall(packet(0x10, body))

    r = s.recv(4)
    if len(r) < 4 or r[0] != 0x20:
        print("CONNACK 异常:", r.hex(" ") if r else "(空)")
        return
    if r[3] != 0:
        print("连接被拒绝, code =", r[3])
        return
    print("已连上 broker:", HOST)

    sub = (1).to_bytes(2, "big") + enc_str(TOPIC) + bytes([0])
    s.sendall(packet(0x82, sub))
    print("已订阅:", TOPIC)

    s.settimeout(1.0)
    end = time.time() + SECS
    got = 0
    buf = b""
    while time.time() < end:
        try:
            chunk = s.recv(1024)
            if not chunk:
                break
            buf += chunk
        except socket.timeout:
            continue

        # 解析 PUBLISH
        while len(buf) >= 2:
            if buf[0] != 0x30:
                buf = buf[1:]
                continue
            # 跳过剩余长度
            i = 1
            mul, ln = 1, 0
            while i < len(buf):
                ln += (buf[i] & 0x7F) * mul
                mul *= 128
                if not (buf[i] & 0x80):
                    break
                i += 1
            i += 1
            if i + ln > len(buf):
                break
            body = buf[i:i + ln]
            buf = buf[i + ln:]
            tl = int.from_bytes(body[0:2], "big")
            topic = body[2:2 + tl].decode(errors="replace")
            payload = body[2 + tl:].decode(errors="replace")
            print(f"  {topic} = {payload}")
            got += 1

    s.close()
    print(f"共收到 {got} 条消息")


if __name__ == "__main__":
    main()
