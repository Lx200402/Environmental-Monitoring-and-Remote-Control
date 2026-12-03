/**
 * @file remote_link.c
 * 远程链路传输层实现 —— USART2 重映射到 PD5(TX) / PD6(RX)，115200
 *
 * 为什么不用 USART3(PB10/PB11)：本板 PB10/PB11 接到液晶排线座上，外部排针找不到；
 * 板上「UART2」排针正是 PD5/PD6（USART2 重映射），所以改走这里。
 *
 * 数据流：USART2 中断 → 环形缓冲（ISR 写 head，任务读 tail）
 *        → 任务里追加到"装配缓冲" → 线性解析帧 → 取出一条命令
 * 环形缓冲是单生产者/单消费者，16 位下标在 M4 上读写原子，无需临界区。
 */
#include "remote_link.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>

#define RING_BUF_SIZE   256U
#define ASM_BUF_SIZE    256U

static uint8_t            s_ring[RING_BUF_SIZE];
static volatile uint16_t  s_head = 0U;          /* ISR 写 */
static volatile uint16_t  s_tail = 0U;          /* 任务读 */
static volatile uint8_t   s_rx_byte = 0U;
static TaskHandle_t       s_task = NULL;

/* 装配缓冲：跨调用保留未解析完的半帧 */
static uint8_t  s_asm[ASM_BUF_SIZE];
static uint16_t s_asm_len = 0U;

static uint8_t s_tx_buf[MAX_CMD_FRAME_SIZE];

/* 自己维护 USART2 句柄（CubeMX 没有生成 USART2） */
static UART_HandleTypeDef s_huart2;

/* ---------- USART2 硬件初始化 ---------- */
static void usart2_hw_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    /* PD5 = USART2_TX, PD6 = USART2_RX, AF7 */
    gpio.Pin       = GPIO_PIN_5 | GPIO_PIN_6;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOD, &gpio);

    s_huart2.Instance          = USART2;
    s_huart2.Init.BaudRate     = 115200;
    s_huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    s_huart2.Init.StopBits     = UART_STOPBITS_1;
    s_huart2.Init.Parity       = UART_PARITY_NONE;
    s_huart2.Init.Mode         = UART_MODE_TX_RX;
    s_huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_huart2.Init.OverSampling = UART_OVERSAMPLING_16;

    (void)HAL_UART_Init(&s_huart2);

    HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

/* ---------- ISR ---------- */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        uint16_t next = (uint16_t)((s_head + 1U) % RING_BUF_SIZE);
        if (next != s_tail)                 /* 没满才写，满了丢新字节 */
        {
            s_ring[s_head] = s_rx_byte;
            s_head = next;
        }

        HAL_UART_Receive_IT(&s_huart2, (uint8_t *)&s_rx_byte, 1U);

        if (s_task != NULL)
        {
            BaseType_t higher = pdFALSE;
            vTaskNotifyGiveFromISR(s_task, &higher);
            portYIELD_FROM_ISR(higher);
        }
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        HAL_UART_Receive_IT(&s_huart2, (uint8_t *)&s_rx_byte, 1U);
    }
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&s_huart2);
}

/* ---------- 对外接口 ---------- */
void RemoteLink_Init(UART_HandleTypeDef *huart_unused, TaskHandle_t task_handle)
{
    (void)huart_unused;      /* 句柄由本模块自己管理 */

    s_task    = task_handle;
    s_head    = 0U;
    s_tail    = 0U;
    s_asm_len = 0U;

    usart2_hw_init();

    HAL_UART_Receive_IT(&s_huart2, (uint8_t *)&s_rx_byte, 1U);
}

int RemoteLink_PopCommand(UART_Command *cmd)
{
    /* 1. 把环形缓冲里已有的字节搬到装配缓冲 */
    while ((s_tail != s_head) && (s_asm_len < ASM_BUF_SIZE))
    {
        s_asm[s_asm_len++] = s_ring[s_tail];
        s_tail = (uint16_t)((s_tail + 1U) % RING_BUF_SIZE);
    }

    if (s_asm_len == 0U)
    {
        return -1;
    }

    /* 2. 线性解析 */
    uint16_t consumed = 0U;
    int r = frame_parse_command(s_asm, s_asm_len, cmd, &consumed);

    /* 【临时诊断】把解析结果打出来 */
    {
        printf("[RL] asm=%u cons=%u r=%d", (unsigned)s_asm_len, (unsigned)consumed, r);
        if (r == 0)
        {
            printf(" cmd=0x%02X len=%u", (unsigned)cmd->command_id, (unsigned)cmd->length);
        }
        if (s_asm_len > 0U)
        {
            printf(" head=");
            for (uint16_t i = 0U; (i < s_asm_len) && (i < 8U); i++)
            {
                printf("%02X ", s_asm[i]);
            }
        }
        printf("\r\n");
    }

    /* 3. 丢弃已消费的字节（含前面的垃圾） */
    if ((consumed > 0U) && (consumed <= s_asm_len))
    {
        memmove(s_asm, &s_asm[consumed], (size_t)(s_asm_len - consumed));
        s_asm_len = (uint16_t)(s_asm_len - consumed);
    }

    if ((r != 0) && (s_asm_len >= ASM_BUF_SIZE))
    {
        /* 缓冲塞满还拼不出帧：丢掉大部分，只留够一个最大帧的长度 */
        uint16_t keep = MAX_CMD_FRAME_SIZE;
        if (keep > s_asm_len)
        {
            keep = s_asm_len;
        }
        memmove(s_asm, &s_asm[s_asm_len - keep], keep);
        s_asm_len = keep;
    }

    return (r == 0) ? 0 : -1;
}

int RemoteLink_SendSensor(const Sensors_Data_Wire *data)
{
    uint8_t  buf[UART_FRAME_SIZE];
    uint16_t len = frame_build_sensor(data, buf);
    uint8_t  retry = 0U;

    while (HAL_UART_Transmit(&s_huart2, buf, len, 100U) != HAL_OK)
    {
        if (++retry >= 3U)
        {
            return -1;
        }
    }
    return 0;
}

int RemoteLink_SendCommand(uint8_t cmd, const uint8_t *payload, uint8_t len)
{
    uint16_t n = frame_build_command(cmd, payload, len, s_tx_buf);
    uint8_t  retry = 0U;

    while (HAL_UART_Transmit(&s_huart2, s_tx_buf, n, 100U) != HAL_OK)
    {
        if (++retry >= 3U)
        {
            return -1;
        }
    }
    return 0;
}
