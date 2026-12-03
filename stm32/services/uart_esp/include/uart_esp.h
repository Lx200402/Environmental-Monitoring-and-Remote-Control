#ifndef __UART_ESP_H__
#define __UART_ESP_H__

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ESP32 通信参数 */
#define ESP_BAUD_RATE       115200
#define ESP_RX_BUF_SIZE     64
#define ESP_TX_BUF_SIZE     64

/* 初始化 USART2 + 启动 DMA/中断接收 */
void UART_ESP_Init(void);

/* 发送数据（阻塞） */
void UART_ESP_Send(const uint8_t *data, uint16_t len);
void UART_ESP_SendStr(const char *str);

/* 轮询式收（暂用，后续 FreeRTOS 里改 DMA + 队列） */
int  UART_ESP_Available(void);
uint8_t UART_ESP_ReadByte(void);

#ifdef __cplusplus
}
#endif

#endif /* __UART_ESP_H__ */
