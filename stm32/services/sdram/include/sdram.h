#ifndef __SDRAM_H
#define __SDRAM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* SDRAM Bank2 起始地址（FMC_SDRAM_BANK2） */
#define SDRAM_BANK_ADDR     ((uint32_t)0xD0000000)
/* W9825G6KH: 4M x 16bit x 4bank = 32MB */
#define SDRAM_SIZE          ((uint32_t)0x02000000)

/* 初始化命令序列（参考野火 bsp_sdram.c） */
#define SDRAM_TIMEOUT       ((uint32_t)0xFFFF)

/**
 * @brief  发送 SDRAM 初始化命令序列并配置刷新率
 *         必须在 MX_FMC_Init() 之后调用
 * @retval HAL_OK 成功；其他失败
 */
HAL_StatusTypeDef SDRAM_Init(void);

/**
 * @brief  SDRAM 读写自检（8bit/16bit）
 *         在 SDRAM 起始地址写入测试图案并读回比对
 * @retval HAL_OK 全部匹配；HAL_ERROR 存在数据错误
 */
HAL_StatusTypeDef SDRAM_SelfTest(void);

#ifdef __cplusplus
}
#endif

#endif /* __SDRAM_H */
