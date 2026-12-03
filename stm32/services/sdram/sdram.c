#include "sdram.h"
#include "fmc.h"
#include <stdio.h>

/* 外部 SDRAM 句柄，由 fmc.c 定义 */
extern SDRAM_HandleTypeDef hsdram2;

/**
 * @brief  发送 SDRAM 初始化命令序列
 *
 * 流程（参考野火 bsp_sdram.c，对应 W9825G6KH）：
 *   1. 使能时钟（CLK_ENABLE），延时 1ms
 *   2. 预充电所有 Bank（PALL）
 *   3. 自动刷新（AUTOREFRESH），4 次
 *   4. 加载模式寄存器（LOAD_MODE）：突发长度2、顺序突发、CL=3、标准操作、单次写
 *   5. 配置刷新率 683
 */
HAL_StatusTypeDef SDRAM_Init(void)
{
    FMC_SDRAM_CommandTypeDef cmd = {0};

    /* ---- 1. 使能 SDRAM 时钟 ---- */
    cmd.CommandMode            = FMC_SDRAM_CMD_CLK_ENABLE;
    cmd.CommandTarget          = FMC_SDRAM_CMD_TARGET_BANK2;
    cmd.AutoRefreshNumber      = 1;
    cmd.ModeRegisterDefinition = 0;
    if (HAL_SDRAM_SendCommand(&hsdram2, &cmd, SDRAM_TIMEOUT) != HAL_OK)
        return HAL_ERROR;

    /* 时钟使能后需延时至少 100us，这里给 1ms 余量 */
    HAL_Delay(1);

    /* ---- 2. 预充电所有 Bank ---- */
    cmd.CommandMode            = FMC_SDRAM_CMD_PALL;
    cmd.CommandTarget          = FMC_SDRAM_CMD_TARGET_BANK2;
    cmd.AutoRefreshNumber      = 1;
    cmd.ModeRegisterDefinition = 0;
    if (HAL_SDRAM_SendCommand(&hsdram2, &cmd, SDRAM_TIMEOUT) != HAL_OK)
        return HAL_ERROR;

    /* ---- 3. 自动刷新（4 次） ---- */
    cmd.CommandMode            = FMC_SDRAM_CMD_AUTOREFRESH_MODE;
    cmd.CommandTarget          = FMC_SDRAM_CMD_TARGET_BANK2;
    cmd.AutoRefreshNumber      = 3;   /* 字段值 = 实际次数 - 1，即 4-1=3 */
    cmd.ModeRegisterDefinition = 0;
    if (HAL_SDRAM_SendCommand(&hsdram2, &cmd, SDRAM_TIMEOUT) != HAL_OK)
        return HAL_ERROR;

    /* ---- 4. 加载模式寄存器 ---- */
    /* MR = 0x231:
     *   bit9     = 1  : 单次写（Single write）
     *   bits8-7  = 00 : 标准操作模式
     *   bits6-4  = 011: CAS 潜伏期 = 3
     *   bit3     = 0  : 顺序突发
     *   bits2-0  = 001: 突发长度 = 2
     */
    cmd.CommandMode            = FMC_SDRAM_CMD_LOAD_MODE;
    cmd.CommandTarget          = FMC_SDRAM_CMD_TARGET_BANK2;
    cmd.AutoRefreshNumber      = 1;
    cmd.ModeRegisterDefinition = 0x0231;
    if (HAL_SDRAM_SendCommand(&hsdram2, &cmd, SDRAM_TIMEOUT) != HAL_OK)
        return HAL_ERROR;

    /* ---- 5. 配置刷新率 ---- */
    /* 64ms / 8192行 = 7.8125us/行；SDCLK=90MHz → 7.8125*90 - 20 ≈ 683 */
    HAL_SDRAM_ProgramRefreshRate(&hsdram2, 683);

    return HAL_OK;
}

/**
 * @brief  SDRAM 读写自检
 *
 * 测试前 1KB 空间：
 *   - 16bit 写入 0x55AA/0xAA55 交替图案，读回比对
 *   - 8bit 写入递增图案，读回比对
 */
HAL_StatusTypeDef SDRAM_SelfTest(void)
{
    volatile uint8_t  *p8  = (volatile uint8_t  *)SDRAM_BANK_ADDR;
    volatile uint16_t *p16 = (volatile uint16_t *)SDRAM_BANK_ADDR;
    volatile uint32_t *p32 = (volatile uint32_t *)SDRAM_BANK_ADDR;
    uint32_t i;

    /* ---------- 32bit 测试 ---------- */
    for (i = 0; i < 256; i++)
    {
        p32[i] = 0x12345678 + i;
    }
    for (i = 0; i < 256; i++)
    {
        uint32_t expect = 0x12345678 + i;
        if (p32[i] != expect)
        {
            printf("[SDRAM] 32bit FAIL off=0x%04lX w=0x%08lX r=0x%08lX\r\n",
                   i * 4, expect, p32[i]);
            return HAL_ERROR;
        }
    }

    /* ---------- 16bit 测试 ---------- */
    for (i = 0; i < 512; i++)
    {
        p16[i] = (i & 1) ? 0xAA55 : 0x55AA;
    }
    for (i = 0; i < 512; i++)
    {
        uint16_t expect = (i & 1) ? 0xAA55 : 0x55AA;
        if (p16[i] != expect)
        {
            printf("[SDRAM] 16bit FAIL off=0x%04lX w=0x%04X r=0x%04X\r\n",
                   i * 2, expect, p16[i]);
            return HAL_ERROR;
        }
    }

    /* ---------- 8bit 测试 ---------- */
    for (i = 0; i < 1024; i++)
    {
        p8[i] = (uint8_t)(i & 0xFF);
    }
    for (i = 0; i < 1024; i++)
    {
        if (p8[i] != (uint8_t)(i & 0xFF))
        {
            printf("[SDRAM] 8bit FAIL off=0x%04lX w=0x%02X r=0x%02X\r\n",
                   i, (unsigned)(i & 0xFF), p8[i]);
            return HAL_ERROR;
        }
    }

    /* 清零测试区 */
    for (i = 0; i < 256; i++)
        p32[i] = 0;

    return HAL_OK;
}
