#ifndef __SPI_FLASH_H__
#define __SPI_FLASH_H__

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* W25Q256 基本参数 */
#define W25Q256_JEDEC_ID     0xEF4019   /* JEDEC ID: EFh = Winbond, 40h = 256Mbit, 19h */
#define W25Q256_FLASH_SIZE   (32 * 1024 * 1024)   /* 256Mbit = 32MB */
#define W25Q256_SECTOR_SIZE  4096       /* 扇区大小 4KB */
#define W25Q256_PAGE_SIZE    256        /* 页大小 256B */

/* 命令字 */
#define CMD_JEDEC_ID         0x9F
#define CMD_READ_DATA        0x03
#define CMD_PAGE_PROGRAM     0x02
#define CMD_SECTOR_ERASE     0x20
#define CMD_BULK_ERASE       0xC7
#define CMD_WRITE_ENABLE     0x06
#define CMD_WRITE_DISABLE    0x04
#define CMD_READ_SR1         0x05

/* 板载引脚定义（CubeMX USer Label: FLASH_CS） */
#define FLASH_CS_GPIO_Port   GPIOF
#define FLASH_CS_Pin         GPIO_PIN_6
#define FLASH_CS_LOW()       HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_RESET)
#define FLASH_CS_HIGH()      HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_SET)

/* 初始化 + 读 JEDEC ID 验证 */
bool SPI_Flash_Init(void);
uint32_t SPI_Flash_Read_JEDEC_ID(void);

/* 数据读写 */
void SPI_Flash_Read(uint32_t addr, uint8_t *buf, uint32_t len);
void SPI_Flash_PageProgram(uint32_t addr, const uint8_t *buf, uint16_t len);
void SPI_Flash_SectorErase(uint32_t addr);
void SPI_Flash_BulkErase(void);

#ifdef __cplusplus
}
#endif

#endif /* __SPI_FLASH_H__ */
