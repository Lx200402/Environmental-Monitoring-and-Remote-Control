#ifndef __EEPROM_H__
#define __EEPROM_H__

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 24C02 参数 */
#define EEPROM_DEV_ADDR      0xA0    /* 7位地址 0x50，左移1位 + R/W = 0xA0 */
#define EEPROM_PAGE_SIZE     16      /* 页写缓冲 16B */
#define EEPROM_TOTAL_SIZE    256     /* 总容量 256B × 8 */

/* 初始化 + 读回一个字节验证 */
bool EEPROM_Init(void);

/* 读写 */
HAL_StatusTypeDef EEPROM_WriteByte(uint16_t addr, uint8_t data);
HAL_StatusTypeDef EEPROM_ReadByte(uint16_t addr, uint8_t *data);
HAL_StatusTypeDef EEPROM_WriteBuf(uint16_t addr, const uint8_t *buf, uint16_t len);
HAL_StatusTypeDef EEPROM_ReadBuf(uint16_t addr, uint8_t *buf, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __EEPROM_H__ */
