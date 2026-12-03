#include "uart_esp.h"
#include "uart_debug.h"
#include "usart.h"
#include <string.h>

/* 说明：远程/ESP 链路现在由 services/remote/remote_link.c 独占 USART2（PD5/PD6），
   本文件保留给以后做 ESP 透传用，当前 main() 只是调一次 Init 打一行日志。 */
extern UART_HandleTypeDef huart3;

void UART_ESP_Init(void)
{
    UART_Debug_Println("[LINK] remote/ESP on USART2 (PD5=TX, PD6=RX) 115200");
}

void UART_ESP_Send(const uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(&huart3, (uint8_t *)data, len, HAL_MAX_DELAY);
}

void UART_ESP_SendStr(const char *str)
{
    UART_ESP_Send((const uint8_t *)str, (uint16_t)strlen(str));
}

int UART_ESP_Available(void)
{
    /* 简易轮询：非阻塞读一个字节，读不到返回 0 */
    uint8_t ch = 0;
    if (HAL_UART_Receive(&huart3, &ch, 1, 0) == HAL_OK) {
        return 1;
    }
    return 0;
}

uint8_t UART_ESP_ReadByte(void)
{
    uint8_t ch = 0;
    HAL_UART_Receive(&huart3, &ch, 1, HAL_MAX_DELAY);
    return ch;
}
