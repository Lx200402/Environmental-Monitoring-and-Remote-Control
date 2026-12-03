#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""通过 MQTT 下发一条命令，并观察设备状态变化"""
import socket
import sys
import time

sys.path.insert(0, ".")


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

ARG = sys.argv[1] if len(sys.argv) > 1 else "relay=1"
WATCH = sys.argv[2] if len(sys.argv) > 2 else "yehuo/c8f3/relay"
WANT = sys.argv[3] if len(sys.argv) > 3 else "1"

# 用 key=value 形式传参，避免命令行引号被吃掉
_key, _val = ARG.split("=", 1)
CMD = '{"%s":%s}' % (_key.strip(), _val.strip())


def main():
    s = socket.create_connection(("broker.emqx.io", 1883), timeout=5)
    cid = enc_str("yhcmd%d" % (int(time.time()) % 10000))
    s.sendall(packet(0x10, enc_str("MQTT") + bytes([4, 0x02]) + (60).to_bytes(2, "big") + cid))
    print("CONNACK", s.recv(4).hex(" "))

    s.sendall(packet(0x30, enc_str("yehuo/c8f3/cmd") + CMD.encode()))
    print("published:", CMD)

    time.sleep(1.0)
    s.sendall(packet(0x82, (1).to_bytes(2, "big") + enc_str(WATCH) + bytes([0])))
    print("watching:", WATCH, "expect:", WANT)

    s.settimeout(2.5)
    end = time.time() + 10
    while time.time() < end:
        try:
            d = s.recv(64)
        except socket.timeout:
            continue
        if not d:
            break
        if d[0] != 0x30:
            continue
        ln = d[1]
        body = d[2:2 + ln]
        if len(body) < 4:
            continue
        tl = int.from_bytes(body[0:2], "big")
        topic = body[2:2 + tl].decode(errors="replace")
        val = body[2 + tl:].decode(errors="replace").strip()
        print(f"  {topic} = {val}")
        if val == WANT:
            print(f"*** 成功：{WATCH} = {WANT} ***")
            break
    else:
        print("没等到期望值")
    s.close()


if __name__ == "__main__":
    main()
