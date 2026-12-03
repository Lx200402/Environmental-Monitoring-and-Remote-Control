/**
 * @file ap3216c.c
 * 野火挑战者 V2 底板上的 AP3216C 环境光传感器驱动。
 *
 * 硬件：U14 AP3216C，I2C1（PB6=SCL / PB7=SDA），7 位地址 0x1E，
 *       经 100R 串阻接到总线，INT 未用。
 *
 * 寄存器（只用到 ALS 相关）：
 *   0x00  系统配置：bit[2:0] 模式（0=掉电, 1=ALS 连续, 2=PS+IR, 3=ALS+PS+IR,
 *                    4=ALS 单次, 5=PS+IR 单次, 6=全开单次）
 *   0x0C  ALS 数据低 8 位
 *   0x0D  ALS 数据高 8 位
 *
 * 照度换算按官方应用笔记的分段公式：
 *   ALS <= 2000        : lux = 0.35 * ALS
 *   2000 < ALS <= 4000 : lux = 0.63 * ALS - 560
 *   ALS > 4000         : lux = 0.88 * ALS - 1520
 */
#include "ap3216c.h"
#include "i2c.h"
#include <stdio.h>

#define AP3216C_ADDR7      0x1E
#define AP3216C_ADDR       (AP3216C_ADDR7 << 1)

#define AP3216C_REG_CONFIG 0x00
#define AP3216C_REG_ALS_L  0x0C
#define AP3216C_REG_ALS_H  0x0D

/* 连续测量 + ALS 使能 */
#define AP3216C_MODE_ALS   0x01

static uint8_t s_present = 0;

static HAL_StatusTypeDef ap_write(uint8_t reg, uint8_t val)
{
    return HAL_I2C_Mem_Write(&hi2c1, AP3216C_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &val, 1, 20);
}

static HAL_StatusTypeDef ap_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1, AP3216C_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                            buf, len, 20);
}

/**
 * 扫一遍 I2C1 总线，把应答的 7 位地址打出来。
 * 找不到 AP3216C 时调用，用来区分"芯片不在总线上"和"地址/寄存器不对"。
 */
void AP3216C_ScanBus(void)
{
    printf("[I2C] scanning I2C1 (PB6=SCL, PB7=SDA) ...\r\n");
    for (uint16_t a = 0x08; a < 0x78; a++)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(a << 1), 2, 5) == HAL_OK)
        {
            printf("[I2C]   found device at 0x%02X\r\n", (unsigned)a);
        }
    }
    printf("[I2C] scan done\r\n");
}

uint8_t AP3216C_Init(void)
{
    uint8_t v = 0;

    s_present = 0;

    /* 先读一次配置寄存器：总线悬空/无器件时通常读回 0xFF */
    HAL_StatusTypeDef st = ap_read(AP3216C_REG_CONFIG, &v, 1);
    if (st != HAL_OK)
    {
        printf("[ALS] AP3216C probe failed (HAL st=%d)\r\n", (int)st);
        AP3216C_ScanBus();
        return 0;
    }
    if (v == 0xFF)
    {
        printf("[ALS] AP3216C not found (read 0xFF)\r\n");
        AP3216C_ScanBus();
        return 0;
    }

    /* 先掉电，再进 ALS 连续测量，等第一次转换完成 */
    ap_write(AP3216C_REG_CONFIG, 0x00);
    HAL_Delay(2);
    if (ap_write(AP3216C_REG_CONFIG, AP3216C_MODE_ALS) != HAL_OK)
    {
        printf("[ALS] AP3216C mode write failed\r\n");
        return 0;
    }
    HAL_Delay(100);

    s_present = 1;
    printf("[ALS] AP3216C ready (ALS continuous, 0x%02X)\r\n", (unsigned)v);
    return 1;
}

uint32_t AP3216C_ReadLux(void)
{
    uint8_t b[2] = {0, 0};

    if (s_present == 0)
    {
        return 0;
    }
    if (ap_read(AP3216C_REG_ALS_L, b, 2) != HAL_OK)
    {
        return 0;
    }

    uint16_t als = (uint16_t)(((uint16_t)b[1] << 8) | b[0]);
    if ((als == 0U) || (als == 0xFFFFU))
    {
        return 0;   /* 还没转换完或读失败 */
    }

    uint32_t lux;
    if (als <= 2000U)
    {
        lux = (als * 35U) / 100U;
    }
    else if (als <= 4000U)
    {
        lux = (als * 63U) / 100U - 560U;
    }
    else
    {
        lux = (als * 88U) / 100U - 1520U;
    }

    return lux;
}
