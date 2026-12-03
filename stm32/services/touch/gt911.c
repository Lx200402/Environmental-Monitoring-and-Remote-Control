#include "gt911.h"
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"

/* ============================================================
 *  GT1151QM I2C 地址
 *  复位时 INT=低 → 地址 0xBA（7位 0x5D）
 *  复位时 INT=高 → 地址 0x28（7位 0x14）
 *  实际地址由探测确定，保存在此变量
 * ============================================================ */
static uint8_t gt911_i2c_addr = GT911_I2C_ADDR;

/* GT911 可能的 I2C 写地址（8 位） */
#define GT911_ADDR_CANDIDATE_1   0x28   /* INT=高复位 */
#define GT911_ADDR_CANDIDATE_2   0xBA   /* INT=低复位 */

/* 硬件 I2C2 句柄 */
static I2C_HandleTypeDef hi2c2_touch;

/* ============================================================
 *  硬件 I2C2 初始化（参考野火 bsp_i2c_touch.c）
 *  SCL=PH4(AF4), SDA=PH5(AF4), 300KHz
 * ============================================================ */
static void I2C2_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* 使能时钟 */
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_I2C2_CLK_ENABLE();

    /* PH4=I2C2_SCL, PH5=I2C2_SDA, AF4 */
    GPIO_InitStruct.Pin       = GPIO_PIN_4 | GPIO_PIN_5;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull      = GPIO_PULLUP;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_I2C2;
    HAL_GPIO_Init(GPIOH, &GPIO_InitStruct);

    /* I2C2: 300KHz */
    hi2c2_touch.Instance             = I2C2;
    hi2c2_touch.Init.ClockSpeed      = 300000;
    hi2c2_touch.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c2_touch.Init.OwnAddress1     = 0;
    hi2c2_touch.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c2_touch.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c2_touch.Init.OwnAddress2     = 0;
    hi2c2_touch.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c2_touch.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

    HAL_StatusTypeDef ret = HAL_I2C_Init(&hi2c2_touch);
    printf("[GT911] HAL_I2C_Init: ret=%d, CR1=0x%04X SR2=0x%04X (BUSY=%d)\r\n",
           ret, (unsigned)I2C2->CR1, (unsigned)I2C2->SR2,
           (I2C2->SR2 & I2C_SR2_BUSY) ? 1 : 0);

    HAL_I2CEx_ConfigAnalogFilter(&hi2c2_touch, I2C_ANALOGFILTER_ENABLE);
}

/* ============================================================
 *  GT911 寄存器读写（硬件 I2C2）
 *  寄存器地址为 16 位（高字节先发）
 * ============================================================ */

static HAL_StatusTypeDef GT911_WriteReg(uint16_t reg, const uint8_t *data, uint16_t len)
{
    /* HAL_I2C_Mem_Write 内部处理 16 位寄存器地址（高字节先发） */
    if (HAL_I2C_Mem_Write(&hi2c2_touch, gt911_i2c_addr, reg,
                          I2C_MEMADD_SIZE_16BIT, (uint8_t *)data, len, 100) != HAL_OK)
        return HAL_ERROR;
    return HAL_OK;
}

static HAL_StatusTypeDef GT911_ReadReg(uint16_t reg, uint8_t *buf, uint16_t len)
{
    if (HAL_I2C_Mem_Read(&hi2c2_touch, gt911_i2c_addr, reg,
                         I2C_MEMADD_SIZE_16BIT, buf, len, 100) != HAL_OK)
        return HAL_ERROR;
    return HAL_OK;
}

/* ============================================================
 *  GPIO 初始化
 * ============================================================ */

static void GT911_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* 使能 GPIO 时钟 */
    __HAL_RCC_GPIOD_CLK_ENABLE();   /* RST=PD11, INT=PD13 */

    /* 初始化硬件 I2C2（PH4=SCL, PH5=SDA, AF4） */
    I2C2_Init();

    /* RST = PD11: 推挽输出，先拉高（不复位） */
    GPIO_InitStruct.Pin   = GT911_RST_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GT911_RST_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(GT911_RST_PORT, GT911_RST_PIN, GPIO_PIN_SET);

    /* INT = PD13: 推挽输出，默认高（地址 0x28） */
    GPIO_InitStruct.Pin   = GT911_INT_PIN;
    HAL_GPIO_Init(GT911_INT_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(GT911_INT_PORT, GT911_INT_PIN, GPIO_PIN_SET);
}

/**
 * @brief  硬件复位 GT1151QM
 * @param  int_level: 复位期间 INT 引脚电平 (1=高->地址0x28, 0=低->地址0xBA)
 */
static void GT911_HardReset(uint8_t int_level)
{
    /* INT 电平（决定 I2C 地址） */
    HAL_GPIO_WritePin(GT911_INT_PORT, GT911_INT_PIN,
                      int_level ? GPIO_PIN_SET : GPIO_PIN_RESET);

    /* RST = PD11 拉低 */
    HAL_GPIO_WritePin(GT911_RST_PORT, GT911_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);

    /* 拉高 RST，释放复位 */
    HAL_GPIO_WritePin(GT911_RST_PORT, GT911_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(100);   /* 参考野火：Delay(0x01FFFFF) + HAL_Delay(10) */

    /* INT 改为输入浮空 */
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin   = GT911_INT_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    HAL_GPIO_Init(GT911_INT_PORT, &GPIO_InitStruct);

    HAL_Delay(80);   /* 参考野火：HAL_Delay(80) */
}

/* ============================================================
 *  公共 API
 * ============================================================ */

/**
 * @brief  I2C 总线全地址扫描
 *         扫描 7 位地址 0x08~0x77（8 位写地址 0x10~0xEE）
 *         打印所有有 ACK 的地址
 */
static void I2C_BusScan(void)
{
    printf("[GT911] I2C bus scan...\r\n");
    uint8_t found = 0;
    for (uint8_t addr7 = 0x08; addr7 <= 0x77; addr7++)
    {
        uint8_t addr8 = addr7 << 1;
        if (HAL_I2C_IsDeviceReady(&hi2c2_touch, addr8, 1, 10) == HAL_OK)
        {
            printf("[GT911]   ACK @ 0x%02X (7bit: 0x%02X)\r\n", addr8, addr7);
            found++;
        }
    }
    if (found == 0)
    {
        printf("[GT911]   no device responded (all NACK)\r\n");
    }
}

/**
 * @brief  探测 GT911 的 I2C 地址
 *         依次尝试 0x28 和 0xBA，返回有 ACK 的地址
 * @retval 0: 探测失败  其它: 有效的 I2C 写地址
 */
static uint8_t GT911_ProbeAddress(void)
{
    uint8_t candidates[] = { GT911_ADDR_CANDIDATE_1, GT911_ADDR_CANDIDATE_2 };

    for (uint8_t i = 0; i < sizeof(candidates); i++)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c2_touch, candidates[i], 1, 10) == HAL_OK)
        {
            printf("[GT911] Probe: addr 0x%02X ACK OK\r\n", candidates[i]);
            return candidates[i];
        }
        printf("[GT911] Probe: addr 0x%02X NACK\r\n", candidates[i]);
    }
    return 0;
}

HAL_StatusTypeDef GT911_Init(void)
{
    GT911_GPIO_Init();

    /* 检测 I2C 总线空闲电平（PH4/PH5 已配置为 AF_OD 开漏+上拉，IDR 反映实际电平） */
    HAL_Delay(1);
    printf("[GT911] Bus idle: SCL=%d SDA=%d\r\n",
           HAL_GPIO_ReadPin(GT911_I2C_SCL_PORT, GT911_I2C_SCL_PIN),
           HAL_GPIO_ReadPin(GT911_I2C_SDA_PORT, GT911_I2C_SDA_PIN));

    /* 野火 V2 5 寸屏触摸 IC = GT1151QM，地址 0x28
     * 野火复位序列（bsp_i2c_touch.c I2C_ResetChip）：
     *   INT=低 -> RST=低 -> 延时 -> RST=高 -> 延时 -> INT=输入
     * 野火用 INT=低复位，地址 0x28，所以 GT1151QM: INT=低->0x28
     */
    printf("[GT911] Reset INT=low (expect addr 0x28)...\r\n");
    GT911_HardReset(0);
    gt911_i2c_addr = GT911_ProbeAddress();

    if (gt911_i2c_addr == 0)
    {
        printf("[GT911] Reset INT=high (expect addr 0xBA)...\r\n");
        GT911_HardReset(1);
        gt911_i2c_addr = GT911_ProbeAddress();
    }

    if (gt911_i2c_addr == 0)
    {
        I2C_BusScan();
        printf("[GT911] Init FAIL: no ACK on any address\r\n");
        return HAL_ERROR;
    }

    /* 读取版本号，验证 I2C 通信 */
    char version[8] = {0};
    if (GT911_ReadVersion(version) != HAL_OK)
    {
        printf("[GT911] Init FAIL: cannot read version\r\n");
        return HAL_ERROR;
    }
    printf("[GT911] Init OK, addr=0x%02X, IC Version: %s\r\n", gt911_i2c_addr, version);

    return HAL_OK;
}

HAL_StatusTypeDef GT911_ReadVersion(char *version)
{
    uint8_t buf[6] = {0};
    if (GT911_ReadReg(GT911_REG_VERSION, buf, 6) != HAL_OK)
        return HAL_ERROR;

    /* 版本号格式：4 字节 ASCII（如 "1151"）+ 2 字节配置版本 */
    version[0] = (char)buf[2];
    version[1] = (char)buf[3];
    version[2] = (char)buf[4];
    version[3] = (char)buf[5];
    version[4] = '\0';
    return HAL_OK;
}

HAL_StatusTypeDef GT911_Scan(GT911_State_t *state)
{
    uint8_t buf[1 + GT911_MAX_TOUCH * 8] = {0};
    uint8_t status;

    /* 读状态寄存器 + 所有触摸点数据
     * 0x814E: status (1 byte)
     * 0x814F: point1 (8 bytes)
     * 0x8157: point2 (8 bytes)
     * ...
     */
    if (GT911_ReadReg(GT911_REG_READ_COOR, buf, 1 + GT911_MAX_TOUCH * 8) != HAL_OK)
        return HAL_ERROR;

    status = buf[0];

    /* bit7 = 1 表示有新的触摸数据 */
    if (status & 0x80)
    {
        state->touch_count = status & 0x0F;
        if (state->touch_count > GT911_MAX_TOUCH)
            state->touch_count = GT911_MAX_TOUCH;

        for (uint8_t i = 0; i < state->touch_count; i++)
        {
            uint8_t *p = &buf[1 + i * 8];
            state->points[i].track_id = p[0];
            state->points[i].x        = (uint16_t)p[1] | ((uint16_t)p[2] << 8);
            state->points[i].y        = (uint16_t)p[3] | ((uint16_t)p[4] << 8);
            state->points[i].size     = (uint16_t)p[5] | ((uint16_t)p[6] << 8);
        }
    }
    else
    {
        state->touch_count = 0;
    }

    /* 清除状态寄存器（写 0），通知 GT911 数据已读 */
    uint8_t clr = 0;
    GT911_WriteReg(GT911_REG_READ_COOR, &clr, 1);

    return HAL_OK;
}
