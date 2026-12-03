#include "eeprom.h"
#include "uart_debug.h"
#include <string.h>

/* 外部 I2C1 句柄，CubeMX 生成后自动链接 */
extern I2C_HandleTypeDef hi2c1;

/* 24C02 的"伪写"来等 ACK（刚写完之后设备内部还在烧，立即写会 NACK） */
static HAL_StatusTypeDef EEPROM_WaitReady(void)
{
    uint32_t timeout = 1000;
    while (HAL_I2C_IsDeviceReady(&hi2c1, EEPROM_DEV_ADDR, 3, 10) != HAL_OK) {
        if (--timeout == 0) return HAL_TIMEOUT;
        HAL_Delay(1);
    }
    return HAL_OK;
}

bool EEPROM_Init(void)
{
    /* 先等 24C02 上电就绪 */
    HAL_StatusTypeDef st = EEPROM_WaitReady();
    if (st != HAL_OK) {
        UART_Debug_Println("[EEPROM] 24C02 not ready, check wiring");
        return false;
    }
    /* 写读一个标志字节验证 */
    HAL_Delay(10);
    st = EEPROM_WriteByte(0x00, 0xAA);
    if (st != HAL_OK) { UART_Debug_Println("[EEPROM] write FAILED"); return false; }
    HAL_Delay(10);
    uint8_t back = 0;
    st = EEPROM_ReadByte(0x00, &back);
    if (st != HAL_OK || back != 0xAA) {
        UART_Debug_Println("[EEPROM] read-back mismatch");
        return false;
    }
    UART_Debug_Println("[EEPROM] 24C02 OK (256B)");
    return true;
}

HAL_StatusTypeDef EEPROM_WriteByte(uint16_t addr, uint8_t data)
{
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c1, EEPROM_DEV_ADDR, (uint8_t)addr,
                                             I2C_MEMADD_SIZE_8BIT, &data, 1, HAL_MAX_DELAY);
    if (st != HAL_OK) return st;
    return EEPROM_WaitReady();
}

HAL_StatusTypeDef EEPROM_ReadByte(uint16_t addr, uint8_t *data)
{
    return HAL_I2C_Mem_Read(&hi2c1, EEPROM_DEV_ADDR, (uint8_t)addr,
                            I2C_MEMADD_SIZE_8BIT, data, 1, HAL_MAX_DELAY);
}

HAL_StatusTypeDef EEPROM_WriteBuf(uint16_t addr, const uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c1, EEPROM_DEV_ADDR, (uint8_t)addr,
                                             I2C_MEMADD_SIZE_8BIT, (uint8_t *)buf, len, HAL_MAX_DELAY);
    if (st != HAL_OK) return st;
    return EEPROM_WaitReady();
}

HAL_StatusTypeDef EEPROM_ReadBuf(uint16_t addr, uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1, EEPROM_DEV_ADDR, (uint8_t)addr,
                            I2C_MEMADD_SIZE_8BIT, buf, len, HAL_MAX_DELAY);
}
