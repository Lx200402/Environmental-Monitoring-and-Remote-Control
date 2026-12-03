/**
 * @file protocol.h
 * 与 STM32 端一致的二进制帧协议（ESP32 侧）
 *
 * 命令帧：AA 55 | cmd | len | payload | XOR | 55 AA
 * 数据帧：AA 55 | 24 字节 sensor_wire_t | XOR | 55 AA
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#define CMD_RELAY     0x01
#define CMD_BUZZER    0x02
#define CMD_SET_TH    0x03
#define CMD_GET_TH    0x04
#define CMD_AUTO_EN   0x05
#define CMD_HEARTBEAT 0x10
#define CMD_FAN       0x11
#define CMD_SERVO     0x12

/* 和 STM32 端 Sensors_Data_Wire 完全一致（1 字节对齐，小端） */
#pragma pack(push, 1)
typedef struct {
    float    temperature;
    float    humidity;
    uint16_t light;
    float    soil_humidity;
    float    mq2_raw;
    uint16_t lux;
    float    battery_v;
} sensor_wire_t;
#pragma pack(pop)

uint16_t proto_build_cmd(uint8_t cmd, const uint8_t *payload, uint8_t len, uint8_t *out);

/* 把 UART 收到的字节喂进来；解析到数据帧时更新内部最新值并返回 1 */
int proto_feed(const uint8_t *buf, size_t n);

/* 最近一次解析到的传感器数据（没收到过时全 0） */
const sensor_wire_t *proto_latest(void);

#endif /* PROTOCOL_H */
