#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <stdlib.h>

/* DATA 引脚 = PA4（CubeMX 生成的宏） */
#define DHT_PORT  DHT11_DATA_GPIO_Port
#define DHT_PIN   DHT11_DATA_Pin

/* ================================================================
 * DWT 精确微秒延时（180MHz 下分辨率约 5.6ns）
 * ================================================================ */
static void DWT_DelayInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  /* 使能调试计数器 */
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}

static void DWT_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000U);
    while ((DWT->CYCCNT - start) < ticks) { }
}

/* ================================================================
 * GPIO 方向切换：输出（推挽）/ 输入（上拉由外部电阻提供）
 * ================================================================ */
static void DHT_SetOutput(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = DHT_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DHT_PORT, &gpio);
}

static void DHT_SetInput(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = DHT_PIN;
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_PULLUP;   /* 内部上拉，防止总线浮空（外部有上拉则不冲突） */
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DHT_PORT, &gpio);
}

#define DHT_HIGH()  HAL_GPIO_WritePin(DHT_PORT, DHT_PIN, GPIO_PIN_SET)
#define DHT_LOW()   HAL_GPIO_WritePin(DHT_PORT, DHT_PIN, GPIO_PIN_RESET)
#define DHT_READ()  HAL_GPIO_ReadPin(DHT_PORT, DHT_PIN)

/* 诊断用：最近一次失败发生在哪一步（0=成功） */
volatile uint8_t dht11_fail_stage = 0;
/* 诊断用：起始信号前总线空闲电平（1=有上拉，0=被拉死/短路） */
volatile uint8_t dht11_idle_level = 0;
/* 诊断用：主机拉低后回读电平（应为 0，若为 1 说明引脚没被真正拉低） */
volatile uint8_t dht11_low_readback = 0;
/* 诊断用：最近一帧的原始 5 字节（校验失败时也能看到读到了什么） */
volatile uint8_t dht11_raw[5] = {0};
/* 最近一次成功读取识别出的型号：0=DHT11 格式，1=DHT22/AM2302 格式 */
volatile uint8_t dht11_is_dht22 = 0;

void DHT11_Init(void)
{
    DWT_DelayInit();
    /* 空闲状态：拉高释放总线 */
    DHT_SetOutput();
    DHT_HIGH();
}

/* 等待引脚到达期望电平，超时返回 1（us 级） */
static uint8_t DHT_WaitLevel(GPIO_PinState level, uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = timeout_us * (SystemCoreClock / 1000000U);
    while (DHT_READ() != level)
    {
        if ((DWT->CYCCNT - start) > ticks) return 1;
    }
    return 0;
}

HAL_StatusTypeDef DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                             uint8_t *temp_int, uint8_t *temp_dec)
{
    uint8_t data[5] = {0};
    uint32_t i;
    HAL_StatusTypeDef ret = HAL_ERROR;

    /* ---------- 0. 空闲电平自检：释放总线后看外部上拉是否把线拉高 ---------- */
    DHT_SetInput();
    DWT_DelayUs(100);
    dht11_idle_level = (uint8_t)DHT_READ();

    /* ---------- 1. 主机起始信号：拉低 >=18ms，再推挽拉高 30us ----------
       拉高必须用推挽输出：靠内部 40k 上拉拉高时上升沿太缓，
       DHT11 可能识别不到上升沿而不响应。
       这里用 DWT 计时而不是 HAL_Delay：SysTick 在 180MHz 下被重配过，
       若 tick 频率不对会拉低不足 18ms，传感器直接不响应。 */
    DHT_SetOutput();
    DHT_LOW();
    DWT_DelayUs(20000);     /* 20ms，超过手册要求的 18ms */
    dht11_low_readback = (uint8_t)DHT_READ();   /* 推挽输出低，应回读 0 */

    /* 从拉高的那一刻起就必须禁止任务切换：
       传感器在上升沿后 20~40us 就开始拉低应答，整帧只有约 5ms，
       而 Task02 优先级低于 keyTask(LVGL)，一旦在这 30us 里被抢占，
       等回来时响应窗口已经过去（表现为 stage=1）。
       20ms 低电平阶段允许被抢占，不影响传感器，所以挂起放在这里。 */
    vTaskSuspendAll();
    DHT_HIGH();
    DWT_DelayUs(30);        /* 手册要求 20~40us */

    /* ---------- 2. 释放总线并立即读取 ---------- */
    DHT_SetInput();
    DWT_DelayUs(5);

    /* 响应：80us 低 + 80us 高。
       关键：必须等这个 80us 高电平【结束】再进取数循环。
       只等到它的上升沿就进循环，循环里第一个 WaitLevel(SET) 会立刻返回，
       把响应高当成第 1 个数据位 1，整帧右移一位——移位后校验和还经常能
       碰上，但数值全是错的（现象：stage=0/stage=6 混杂、数值离谱）。 */
    if (DHT_WaitLevel(GPIO_PIN_RESET, 120)) { dht11_fail_stage = 1; goto done; }
    if (DHT_WaitLevel(GPIO_PIN_SET, 120))   { dht11_fail_stage = 2; goto done; }
    if (DHT_WaitLevel(GPIO_PIN_RESET, 120)) { dht11_fail_stage = 7; goto done; }

    /* ---------- 3. 读取 40bit：每 bit 50us 低电平起始 ---------- */
    for (i = 0; i < 40; i++)
    {
        /* 等待本 bit 的低电平起始结束 */
        if (DHT_WaitLevel(GPIO_PIN_SET, 70)) { dht11_fail_stage = 3; goto done; }

        /* 测量高电平时长：26~28us = "0"，70us = "1" */
        uint32_t t0 = DWT->CYCCNT;
        if (DHT_WaitLevel(GPIO_PIN_RESET, 100)) { dht11_fail_stage = 4; goto done; }
        uint32_t high_us = (DWT->CYCCNT - t0) / (SystemCoreClock / 1000000U);

        data[i / 8] <<= 1;
        /* 分界取 55us：DHT11 "0" 高 26~28us、"1" 高 70us。
           杜邦线较长时上升沿变缓，"0" 会被测得更长，
           阈值取 40us 太靠近，容易把 "0" 误判成 "1"。 */
        if (high_us > 55) data[i / 8] |= 1;
    }

    /* ---------- 4. 校验 ---------- */
    /* 先把原始 5 字节存下来，校验失败时也能看到这一帧到底读到了什么 */
    for (i = 0; i < 5; i++) dht11_raw[i] = data[i];

    uint8_t sum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (sum != data[4]) { dht11_fail_stage = 5; goto done; }

    /* 先按 8 位格式（DHT11 及 DHT12 一类兼容件）解：湿度 0~100、小数 0~9、
       温度 0~80、小数 0~9。不少“DHT11 模块”实际会给出 0.1℃ 的小数位，
       所以不能再用“小数位必须为 0”来判断型号。
       DHT22/AM2302 的 16 位数值放不进这个范围，会落到下面的 16 位分支。 */
    if (data[0] <= 100U && data[1] <= 9U && data[2] <= 80U && data[3] <= 9U)
    {
        *humi_int = data[0];
        *humi_dec = data[1];
        *temp_int = data[2];
        *temp_dec = data[3];
        dht11_is_dht22 = 0U;
    }
    else
    {
        uint16_t rh  = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
        uint16_t raw = (uint16_t)(((uint16_t)(data[2] & 0x7FU) << 8) | data[3]);

        /* DHT22 量程：0~100%RH、-40~+80℃（按绝对值判） */
        if (rh > 1000U || raw > 800U) { dht11_fail_stage = 6; goto done; }

        *humi_int = (uint8_t)(rh / 10U);
        *humi_dec = (uint8_t)(rh % 10U);
        *temp_int = (uint8_t)(raw / 10U);
        *temp_dec = (uint8_t)(raw % 10U);
        dht11_is_dht22 = 1U;
    }

    dht11_fail_stage = 0;
    ret = HAL_OK;

done:
    xTaskResumeAll();
    return ret;
}
