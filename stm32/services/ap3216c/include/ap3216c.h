/**
 * @file ap3216c.h
 * 板载 AP3216C 环境光传感器（I2C1: PB6=SCL, PB7=SDA, 7 位地址 0x1E）
 */
#ifndef __AP3216C_H
#define __AP3216C_H

#include <stdint.h>

/**
 * @brief 初始化，并切到 ALS 连续测量模式
 * @retval 1 = 检测到传感器，0 = 总线上没有器件（读回 0xFF 或 I2C 失败）
 */
uint8_t AP3216C_Init(void);

/**
 * @brief 读一次环境光照度
 * @retval 照度（lux）；传感器不可用时返回 0
 */
uint32_t AP3216C_ReadLux(void);

/**
 * @brief 扫描 I2C1 上应答的器件地址（找不到传感器时用来诊断）
 */
void AP3216C_ScanBus(void);

#endif /* __AP3216C_H */
