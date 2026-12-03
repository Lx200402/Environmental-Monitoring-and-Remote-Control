/**
 * @file protocol.c
 * 帧的组装与解析（与 STM32 的 services/protocol/frame_codec.c 对应）
 */
#include "protocol.h"

#include <string.h>

#define H1 0xAAU
#define H2 0x55U
#define T1 0x55U
#define T2 0xAAU

static sensor_wire_t s_latest;
static uint8_t       s_asm[128];
static size_t        s_asm_len = 0;

static uint8_t xor8(const uint8_t *p, size_t n)
{
    uint8_t x = 0;
    for (size_t i = 0; i < n; i++)
    {
        x ^= p[i];
    }
    return x;
}

uint16_t proto_build_cmd(uint8_t cmd, const uint8_t *payload, uint8_t len, uint8_t *out)
{
    uint16_t i = 0;
    out[i++] = H1;
    out[i++] = H2;
    out[i++] = cmd;
    out[i++] = len;
    for (uint8_t k = 0; k < len; k++)
    {
        out[i++] = payload[k];
    }
    out[i] = xor8(&out[2], (size_t)(2 + len));
    i++;
    out[i++] = T1;
    out[i++] = T2;
    return i;
}

/* 在装配缓冲里找一帧；返回 1 表示解析到数据帧 */
static int try_parse(void)
{
    size_t pos = 0;

    while (pos + 4 <= s_asm_len)
    {
        if ((s_asm[pos] != H1) || (s_asm[pos + 1] != H2))
        {
            pos++;
            continue;
        }

        uint8_t b2 = s_asm[pos + 2];

        /* 命令帧（0x84 阈值回应 / 0x10 心跳）：cmd,len,payload,xor,55,AA */
        if ((b2 == 0x84) || (b2 == 0x10))
        {
            if (pos + 4 > s_asm_len)
            {
                break;
            }
            uint8_t len = s_asm[pos + 3];
            size_t total = (size_t)pos + 2 + 2 + len + 1 + 2;
            if (total > s_asm_len)
            {
                break;      /* 还没收全 */
            }
            uint8_t sum = xor8(&s_asm[pos + 2], (size_t)(2 + len));
            if ((sum == s_asm[pos + 4 + len]) &&
                (s_asm[pos + total - 2] == T1) && (s_asm[pos + total - 1] == T2))
            {
                /* 目前只关心数据帧，命令帧直接丢弃 */
                memmove(s_asm, &s_asm[total], s_asm_len - total);
                s_asm_len -= total;
                return 0;
            }
            pos++;
            continue;
        }

        /* 数据帧：固定 24 字节 + 5 */
        size_t total = (size_t)pos + sizeof(sensor_wire_t) + 5;
        if (total > s_asm_len)
        {
            break;
        }
        if ((xor8(&s_asm[pos + 2], sizeof(sensor_wire_t)) == s_asm[pos + 2 + sizeof(sensor_wire_t)]) &&
            (s_asm[pos + total - 2] == T1) && (s_asm[pos + total - 1] == T2))
        {
            memcpy(&s_latest, &s_asm[pos + 2], sizeof(sensor_wire_t));
            memmove(s_asm, &s_asm[total], s_asm_len - total);
            s_asm_len -= total;
            return 1;
        }
        pos++;
    }

    /* 丢弃前面确定不是帧头的字节 */
    if (pos > 0 && pos <= s_asm_len)
    {
        memmove(s_asm, &s_asm[pos], s_asm_len - pos);
        s_asm_len -= pos;
    }
    return 0;
}

int proto_feed(const uint8_t *buf, size_t n)
{
    int got = 0;

    for (size_t i = 0; i < n; i++)
    {
        if (s_asm_len < sizeof(s_asm))
        {
            s_asm[s_asm_len++] = buf[i];
        }
        else
        {
            s_asm_len = 0;      /* 异常：清空重来 */
        }
        if (try_parse())
        {
            got = 1;
        }
    }
    return got;
}

const sensor_wire_t *proto_latest(void)
{
    return &s_latest;
}
