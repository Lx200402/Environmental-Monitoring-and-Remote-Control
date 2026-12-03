#ifndef __GT911_H
#define __GT911_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

/* ============================================================
 *  GT1151QM 触摸芯片驱动（野火 V2 5 寸 RGB 屏 800x480）
 *  I2C 地址 0x28（8 位写地址，7 位地址 0x14）
 *
 *  接线：
 *    SCL  -> PH4
 *    SDA  -> PH5
 *    RST  -> PD11 (TOUCH_RST)
 *    INT  -> PD13 (TOUCH_INT)
 *
 *  使用硬件 I2C2（PH4=SCL, PH5=SDA, AF4, 300KHz）
 * ============================================================ */

/* I2C 引脚定义 */
#define GT911_I2C_SCL_PORT    GPIOH
#define GT911_I2C_SCL_PIN     GPIO_PIN_4
#define GT911_I2C_SDA_PORT    GPIOH
#define GT911_I2C_SDA_PIN     GPIO_PIN_5

/* 复位 / 中断引脚
 * 野火 V2 5 寸屏触摸 IC (GT1151QM) 接线：
 *   RST -> PD11
 *   INT -> PD13
 */
#define GT911_RST_PORT        GPIOD
#define GT911_RST_PIN         GPIO_PIN_11
#define GT911_INT_PORT        GPIOD
#define GT911_INT_PIN         GPIO_PIN_13

/* I2C 设备地址（8 位，含 R/W 位；7 位地址为 0x14） */
#define GT911_I2C_ADDR        0x28

/* 屏幕分辨率 */
#define GT911_MAX_WIDTH       800
#define GT911_MAX_HEIGHT      480

/* 最大支持触摸点数 */
#define GT911_MAX_TOUCH       5

/* GT911 寄存器地址 */
#define GT911_REG_VERSION     0x8140   /* 产品 ID / 版本号（4 字节 ASCII） */
#define GT911_REG_READ_COOR   0x814E   /* 状态寄存器 + 坐标数据起始 */
#define GT911_REG_CONFIG      0x8050   /* 配置寄存器起始（GT1151QM） */
#define GT911_REG_SLEEP       0x8040   /* 休眠控制 */

/* 坐标数据结构 */
typedef struct
{
    uint8_t  track_id;     /* 触摸点 ID */
    uint16_t x;            /* X 坐标 */
    uint16_t y;            /* Y 坐标 */
    uint16_t size;         /* 触摸面积 */
} GT911_TouchPoint_t;

/* 触摸状态 */
typedef struct
{
    uint8_t  touch_count;                       /* 当前触摸点数（0 = 无触摸） */
    GT911_TouchPoint_t points[GT911_MAX_TOUCH]; /* 触摸点数组 */
} GT911_State_t;

/**
 * @brief  初始化 GT911 触摸芯片
 *         - 配置硬件 I2C2（PH4/PH5, AF4）
 *         - 硬件复位并设置 I2C 地址
 *         - 读取芯片 ID 验证通信
 * @retval HAL_OK: 成功  HAL_ERROR: 失败
 */
HAL_StatusTypeDef GT911_Init(void);

/**
 * @brief  读取芯片版本号（4 字节 ASCII，如 "1151"）
 * @param  version: 存放版本字符串的缓冲区（至少 5 字节）
 * @retval HAL_OK: 成功  HAL_ERROR: 失败
 */
HAL_StatusTypeDef GT911_ReadVersion(char *version);

/**
 * @brief  扫描触摸点，将结果写入 state
 *         - 读取状态寄存器判断是否有新数据
 *         - 读取所有触摸点坐标
 *         - 写 0 清除状态寄存器
 * @param  state: 触摸状态输出
 * @retval HAL_OK: 成功（即使无触摸也返回 OK，touch_count=0）
 *         HAL_ERROR: I2C 通信失败
 */
HAL_StatusTypeDef GT911_Scan(GT911_State_t *state);

#ifdef __cplusplus
}
#endif

#endif /* __GT911_H */
