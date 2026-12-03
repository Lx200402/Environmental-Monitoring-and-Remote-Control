/**
 * @file frame_codec.c
 * 二进制帧协议实现（不依赖 HAL，可在 PC 上单独编译测试）
 */
#include "frame_codec.h"
#include <string.h>

uint8_t frame_checksum(const uint8_t *data, uint16_t len)
{
    uint8_t x = 0U;
    for (uint16_t i = 0U; i < len; i++)
    {
        x ^= data[i];
    }
    return x;
}

uint16_t frame_build_sensor(const Sensors_Data_Wire *data, uint8_t *out)
{
    uint16_t i = 0U;

    out[i++] = UART_HEADER_1;
    out[i++] = UART_HEADER_2;

    memcpy(&out[i], data, UART_DATA_SIZE);
    i = (uint16_t)(i + UART_DATA_SIZE);

    out[i] = frame_checksum(&out[2], UART_DATA_SIZE);
    i++;

    out[i++] = UART_TAIL_1;
    out[i++] = UART_TAIL_2;

    return i;
}

uint16_t frame_build_command(uint8_t cmd, const uint8_t *payload, uint8_t len, uint8_t *out)
{
    uint16_t i = 0U;

    if (len > CMD_MAX_PAYLOAD)
    {
        len = CMD_MAX_PAYLOAD;
    }

    out[i++] = UART_HEADER_1;
    out[i++] = UART_HEADER_2;
    out[i++] = cmd;
    out[i++] = len;

    for (uint8_t k = 0U; k < len; k++)
    {
        out[i++] = payload[k];
    }

    /* 校验覆盖 cmd + len + payload */
    out[i] = frame_checksum(&out[2], (uint16_t)(2U + len));
    i++;

    out[i++] = UART_TAIL_1;
    out[i++] = UART_TAIL_2;

    return i;
}

/**
 * 从缓冲里解析一帧命令。
 * @param consumed 输出：调用方应从缓冲头部丢弃多少字节。
 *                 - 成功时 = 帧头偏移 + 整帧长度
 *                 - 失败时 = 无有效帧头前面的垃圾字节数（若无帧头则全部丢弃）
 * @return 0 = 解析到一帧，-1 = 还没收全/没有帧
 */
int frame_parse_command(const uint8_t *buf, uint16_t buf_len, UART_Command *out_cmd,
                        uint16_t *consumed)
{
    uint16_t pos = 0U;

    if (consumed != NULL)
    {
        *consumed = 0U;
    }

    while (pos + 4U <= buf_len)
    {
        if ((buf[pos] != UART_HEADER_1) || (buf[pos + 1U] != UART_HEADER_2))
        {
            pos++;
            continue;
        }

        uint8_t  cmd = buf[pos + 2U];
        uint8_t  len = buf[pos + 3U];
        uint16_t frame_len = (uint16_t)(2U + 1U + 1U + len + 1U + 2U);

        if (len > CMD_MAX_PAYLOAD)
        {
            pos += 2U;      /* 长度非法，跳过这个帧头继续找 */
            continue;
        }

        /* 还没收全：丢弃帧头之前的垃圾，保留这个半帧 */
        if ((uint32_t)pos + frame_len > buf_len)
        {
            if (consumed != NULL)
            {
                *consumed = pos;
            }
            return -1;
        }

        uint8_t sum = frame_checksum(&buf[pos + 2U], (uint16_t)(2U + len));
        if ((sum != buf[pos + 4U + len]) ||
            (buf[pos + frame_len - 2U] != UART_TAIL_1) ||
            (buf[pos + frame_len - 1U] != UART_TAIL_2))
        {
            pos++;          /* 校验/帧尾错，继续找下一个帧头 */
            continue;
        }

        out_cmd->command_id = cmd;
        out_cmd->length     = len;
        if (len > 0U)
        {
            memcpy(out_cmd->payload, &buf[pos + 4U], len);
        }

        if (consumed != NULL)
        {
            *consumed = (uint16_t)(pos + frame_len);
        }
        return 0;
    }

    /* 没找到完整帧：保留末尾可能是半个帧头的 1 字节 */
    if (consumed != NULL)
    {
        *consumed = (buf_len > 0U && buf[buf_len - 1U] == UART_HEADER_1) ? (uint16_t)(buf_len - 1U)
                                                                        : buf_len;
    }
    return -1;
}
