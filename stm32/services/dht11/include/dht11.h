#ifndef __DHT11_H
#define __DHT11_H

#include "main.h"

/* ================================================================
 * DHT11 温湿度传感器驱动（单总线协议，DATA = PA4）
 * ================================================================
 * 接线：
 *   PA4  -> DHT11 DATA（需 4.7k~10k 电阻上拉到 3.3V）
 *   3.3V -> VCC
 *   GND  -> GND
 *
 * 使用：
 *   DHT11_Init()  初始化（启用 DWT 微秒延时）
 *   DHT11_Read()  读取一次，返回 HAL_OK 表示成功
 * ================================================================ */

/* 初始化：使能 DWT 周期计数器 */
void DHT11_Init(void);

/* 诊断：最近一次读取失败发生在哪一步（0=成功，1=等响应低电平超时，
 * 2=等响应高电平超时，3=等 bit 低电平结束超时，4=等 bit 高电平结束超时，
 * 5=校验和错误，6=数值超出量程，7=响应高电平未按时结束） */
extern volatile uint8_t dht11_fail_stage;

/* 诊断：起始信号前总线空闲电平（1=外部上拉正常，0=总线被拉死或短路） */
extern volatile uint8_t dht11_idle_level;

/* 诊断：主机拉低后回读电平（应为 0；为 1 表示引脚没真正拉低） */
extern volatile uint8_t dht11_low_readback;

/* 诊断：最近一帧的原始 5 字节（DHT11 格式为 湿度整/湿小数/温度整/温小数/校验） */
extern volatile uint8_t dht11_raw[5];

/* 最近一次成功读取识别的型号：0=DHT11 格式，1=DHT22/AM2302 格式 */
extern volatile uint8_t dht11_is_dht22;

/* 读取温湿度（自动识别 DHT11 / DHT22-AM2302，统一输出“整数 + 一位小数”）
 * humi_int/humi_dec : 湿度整数/小数部分（%）
 * temp_int/temp_dec : 温度整数/小数部分（℃）
 * 返回 HAL_OK = 成功，HAL_ERROR = 无响应、校验失败或数据超量程
 */
HAL_StatusTypeDef DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                             uint8_t *temp_int, uint8_t *temp_dec);

#endif /* __DHT11_H */
