#include "spi_flash.h"
#include "uart_debug.h"
#include <string.h>
#include <stdio.h>

/* 外部 SPI5 句柄，CubeMX 生成后自动链接 */
extern SPI_HandleTypeDef hspi5;

/* SPI 底层收发（阻塞，每次只发/收一个字节，简单稳定） */
static uint8_t SPI_Transfer(uint8_t tx)
{
    uint8_t rx = 0;
    HAL_SPI_TransmitReceive(&hspi5, &tx, &rx, 1, HAL_MAX_DELAY);
    return rx;
}

/* 等写完成（SR1 的 BUSY 位 = bit0） */
static void SPI_Flash_WaitBusy(void)
{
    FLASH_CS_LOW();
    SPI_Transfer(CMD_READ_SR1);
    do {
        FLASH_CS_HIGH();
        /* 短暂释放再继续读，避免一直占用 SPI 总线 */
        FLASH_CS_LOW();
        SPI_Transfer(CMD_READ_SR1);
    } while ((SPI_Transfer(0) & 0x01));
    FLASH_CS_HIGH();
}

/* 写使能（擦写前必须先写使能） */
static void SPI_Flash_WriteEnable(void)
{
    FLASH_CS_LOW();
    SPI_Transfer(CMD_WRITE_ENABLE);
    FLASH_CS_HIGH();
}

bool SPI_Flash_Init(void)
{
    FLASH_CS_HIGH();  /* 默认拉高，片选无效 */
    uint32_t id = SPI_Flash_Read_JEDEC_ID();
    if (id == W25Q256_JEDEC_ID) {
        UART_Debug_Println("[SPI Flash] W25Q256 detected OK (16MB)");
        return true;
    } else {
        UART_Debug_Print("[SPI Flash] WARN: unexpected JEDEC ID = 0x");
        char hexbuf[16];
        snprintf(hexbuf, sizeof(hexbuf), "%06lX\r\n", id);
        UART_Debug_Print(hexbuf);
        return false;
    }
}

uint32_t SPI_Flash_Read_JEDEC_ID(void)
{
    FLASH_CS_LOW();
    SPI_Transfer(CMD_JEDEC_ID);
    uint32_t id = ((uint32_t)SPI_Transfer(0) << 16)
                | ((uint32_t)SPI_Transfer(0) << 8)
                |  (uint32_t)SPI_Transfer(0);
    FLASH_CS_HIGH();
    return id;
}

void SPI_Flash_Read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    FLASH_CS_LOW();
    SPI_Transfer(CMD_READ_DATA);
    SPI_Transfer((addr >> 16) & 0xFF);
    SPI_Transfer((addr >> 8)  & 0xFF);
    SPI_Transfer( addr         & 0xFF);
    for (uint32_t i = 0; i < len; i++) {
        buf[i] = SPI_Transfer(0);
    }
    FLASH_CS_HIGH();
}

void SPI_Flash_PageProgram(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    SPI_Flash_WriteEnable();
    FLASH_CS_LOW();
    SPI_Transfer(CMD_PAGE_PROGRAM);
    SPI_Transfer((addr >> 16) & 0xFF);
    SPI_Transfer((addr >> 8)  & 0xFF);
    SPI_Transfer( addr         & 0xFF);
    for (uint16_t i = 0; i < len; i++) {
        SPI_Transfer(buf[i]);
    }
    FLASH_CS_HIGH();
    SPI_Flash_WaitBusy();
}

void SPI_Flash_SectorErase(uint32_t addr)
{
    SPI_Flash_WriteEnable();
    FLASH_CS_LOW();
    SPI_Transfer(CMD_SECTOR_ERASE);
    SPI_Transfer((addr >> 16) & 0xFF);
    SPI_Transfer((addr >> 8)  & 0xFF);
    SPI_Transfer( addr         & 0xFF);
    FLASH_CS_HIGH();
    SPI_Flash_WaitBusy();
}

void SPI_Flash_BulkErase(void)
{
    SPI_Flash_WriteEnable();
    FLASH_CS_LOW();
    SPI_Transfer(CMD_BULK_ERASE);
    FLASH_CS_HIGH();
    SPI_Flash_WaitBusy();
}
