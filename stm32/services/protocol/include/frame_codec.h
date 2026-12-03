/**
 * @file frame_codec.h
 * 二进制帧协议（与硬件无关，可在 PC 上单元测试）
 *
 * 帧格式：
 *   传感器数据帧（固定长度）：
 *     | AA 55 | Sensors_Data_Wire | XOR | 55 AA |
 *   命令帧（变长）：
 *     | AA 55 | cmd(1) | len(1) | payload(len) | XOR | 55 AA |
 *
 * 校验：从 cmd/数据第一个字节开始，逐字节异或。
 *
 * 命令 ID：
 *   0x01 CMD_RELAY           payload = 1 字节 (0/1)
 *   0x02 CMD_BUZZER_BEEP     payload = 2 字节 (uint16 ms, 小端)
 *   0x03 CMD_SET_THRESHOLDS  payload = Thresholds 结构 (24 字节)
 *   0x04 CMD_GET_THRESHOLDS  payload = 0 字节，回 0x84 + Thresholds
 *   0x05 CMD_AUTO_EN         payload = 1 字节 (0=手动 1=自动)
 *   0x10 CMD_HEARTBEAT       payload = 0 字节
 *   0x11 CMD_FAN_SET         payload = 2 字节 (uint16 占空比 0~19999)
 *   0x12 CMD_SERVO_SET       payload = 2 字节 (uint16 脉宽 us 500~2500)
 */
#ifndef FRAME_CODEC_H
#define FRAME_CODEC_H

#include <stdint.h>

#define UART_HEADER_1   0xAAU
#define UART_HEADER_2   0x55U
#define UART_TAIL_1     0x55U
#define UART_TAIL_2     0xAAU

#define CMD_RELAY               0x01U
#define CMD_BUZZER_BEEP         0x02U
#define CMD_SET_THRESHOLDS      0x03U
#define CMD_GET_THRESHOLDS      0x04U
#define CMD_AUTO_EN             0x05U
#define CMD_HEARTBEAT           0x10U
#define CMD_FAN_SET             0x11U
#define CMD_SERVO_SET           0x12U

#define CMD_TH_REPLY            0x84U   /* 阈值查询的回应 */

#define CMD_MAX_PAYLOAD         32U

/* ---------- 传感器数据（线上格式，1 字节对齐） ----------
   字段沿用参考工程（STM32L432 智能家居）的布局，方便复用它的 ESP32 端代码；
   本项目没有的传感器填 0。 */
#pragma pack(push, 1)
typedef struct {
    float    temperature;    /* ℃      = temp_int + temp_dec/10 */
    float    humidity;       /* %RH    = humi_int + humi_dec/10 */
    uint16_t light;          /* 光照百分比 0~100 */
    float    soil_humidity;  /* 土壤湿度，本板无 -> 0 */
    float    mq2_raw;        /* MQ-2 原始值，本板无 -> 0 */
    uint16_t lux;            /* BH1750，本板无 -> 0 */
    float    battery_v;      /* 电池电压 V（未接电池 -> 0） */
} Sensors_Data_Wire;
#pragma pack(pop)

#define UART_DATA_SIZE   sizeof(Sensors_Data_Wire)
#define UART_FRAME_SIZE  (UART_DATA_SIZE + 5U)   /* 头2 + 数据 + 校验1 + 尾2 */

/* ---------- 阈值（远程可设，24 字节） ---------- */
#pragma pack(push, 1)
typedef struct {
    float   temp_high;   /* ℃  */
    float   temp_low;    /* ℃  */
    float   humi_high;   /* %  */
    float   humi_low;    /* %  */
    float   light_low;   /* %  低于此值补光 */
    uint8_t auto_en;     /* 1=自动 0=手动 */
    uint8_t reserved[3];
} Thresholds;
#pragma pack(pop)

/* ---------- 命令帧 ---------- */
#pragma pack(push, 1)
typedef struct {
    uint8_t command_id;
    uint8_t length;
    uint8_t payload[CMD_MAX_PAYLOAD];
} UART_Command;
#pragma pack(pop)

#define MAX_CMD_FRAME_SIZE  (2U + 1U + 1U + CMD_MAX_PAYLOAD + 1U + 2U)

/* ---------- 纯协议函数 ---------- */

uint8_t frame_checksum(const uint8_t *data, uint16_t len);

/* 构建传感器帧，返回帧总长（= UART_FRAME_SIZE） */
uint16_t frame_build_sensor(const Sensors_Data_Wire *data, uint8_t *out);

/* 构建命令帧，返回帧总长 */
uint16_t frame_build_command(uint8_t cmd, const uint8_t *payload, uint8_t len, uint8_t *out);

/* 从缓冲里找一帧命令：成功返回 0，并填 out_cmd / consumed；找不到返回 -1。
   consumed = 调用方应从缓冲头部丢弃的字节数。 */
int frame_parse_command(const uint8_t *buf, uint16_t buf_len, UART_Command *out_cmd,
                        uint16_t *consumed);

#endif /* FRAME_CODEC_H */
