/**
 * @file uart_bridge.c
 * UART2 <-> TCP 双向透传
 *
 *  - tcp_to_uart：阻塞 recv，收到什么就原样写进 UART2
 *  - uart_to_tcp：20ms 超时读 UART2，收到什么就 send 给当前客户端
 *
 * 全程按字节处理，不对内容做任何假设（STM32 发的是二进制帧）。
 */
#include "uart_bridge.h"
#include "tcp_server.h"
#include "protocol.h"
#include "mqtt_app.h"

#include <string.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "lwip/sockets.h"
#include "esp_log.h"

#define BRIDGE_UART_PORT   UART_NUM_2
#define BRIDGE_BAUD        115200
#define BRIDGE_BUF_SIZE    512

static const char *TAG = "bridge";

void uart_bridge_init(void)
{
    uart_config_t cfg = {
        .baud_rate  = BRIDGE_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(BRIDGE_UART_PORT, 4096, 4096, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(BRIDGE_UART_PORT, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(BRIDGE_UART_PORT,
                                 BRIDGE_UART_TX_PIN, BRIDGE_UART_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_LOGI(TAG, "UART%d %d 8N1, TX=%d RX=%d",
             BRIDGE_UART_PORT, BRIDGE_BAUD, BRIDGE_UART_TX_PIN, BRIDGE_UART_RX_PIN);
}

/* ---------- 文本命令（手机用 TCP 助手直接打字就能控制） ---------- */
static char   s_line[64];
static size_t s_line_len = 0;

static void exec_text_line(void)
{
    if (s_line_len == 0U)
    {
        return;
    }
    s_line[s_line_len] = '\0';
    s_line_len = 0;

    char word[16] = {0};
    int  val = -1;
    int  got = sscanf(s_line, "%15s %d", word, &val);

    uint8_t  frame[16];
    uint16_t n = 0;

    if ((got >= 1) && (strcmp(word, "relay") == 0))
    {
        uint8_t p = (val != 0) ? 1 : 0;
        n = proto_build_cmd(CMD_RELAY, &p, 1, frame);
    }
    else if ((got >= 2) && (strcmp(word, "fan") == 0))
    {
        if (val < 0)   val = 0;
        if (val > 100) val = 100;
        uint16_t duty = (uint16_t)(val * 19999 / 100);
        uint8_t p[2] = { (uint8_t)(duty & 0xFF), (uint8_t)(duty >> 8) };
        n = proto_build_cmd(CMD_FAN, p, 2, frame);
    }
    else if ((got >= 2) && (strcmp(word, "servo") == 0))
    {
        if (val < 0)   val = 0;
        if (val > 180) val = 180;
        uint16_t us = (uint16_t)(500 + val * 2000 / 180);
        uint8_t p[2] = { (uint8_t)(us & 0xFF), (uint8_t)(us >> 8) };
        n = proto_build_cmd(CMD_SERVO, p, 2, frame);
    }
    else if ((got >= 2) && (strcmp(word, "mode") == 0))
    {
        uint8_t p = (val != 0) ? 1 : 0;
        n = proto_build_cmd(CMD_AUTO_EN, &p, 1, frame);
    }
    else if ((got >= 1) && (strcmp(word, "th") == 0))
    {
        n = proto_build_cmd(CMD_GET_TH, NULL, 0, frame);
    }
    else
    {
        ESP_LOGW(TAG, "unknown text cmd: %s", s_line);
        return;
    }

    if (n > 0U)
    {
        uart_bridge_send(frame, n);
        ESP_LOGI(TAG, "text cmd: %s", s_line);
    }
}

static void tcp_to_uart_task(void *arg)
{
    (void)arg;
    uint8_t buf[BRIDGE_BUF_SIZE];

    for (;;)
    {
        int fd = tcp_server_client_fd();
        if (fd < 0)
        {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        int n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0)
        {
            vTaskDelay(pdMS_TO_TICKS(20));   /* 断开/无数据 */
            continue;
        }

        /* 二进制帧一定以 0xAA 开头；否则按文本命令逐行处理 */
        if (buf[0] == 0xAAU)
        {
            uart_bridge_send(buf, (size_t)n);
        }
        else
        {
            for (int i = 0; i < n; i++)
            {
                char c = (char)buf[i];
                if ((c == '\n') || (c == '\r'))
                {
                    exec_text_line();
                }
                else if (s_line_len < sizeof(s_line) - 1U)
                {
                    s_line[s_line_len++] = c;
                }
            }
        }
    }
}

static void uart_to_tcp_task(void *arg)
{
    (void)arg;
    uint8_t buf[BRIDGE_BUF_SIZE];

    for (;;)
    {
        int n = uart_read_bytes(BRIDGE_UART_PORT, buf, sizeof(buf), pdMS_TO_TICKS(20));
        if (n <= 0)
        {
            continue;
        }

        /* 解析给 MQTT 用（数据帧 → 最新温湿度），解析到就上报一次 */
        if (proto_feed(buf, (size_t)n))
        {
            mqtt_app_publish();
        }

        int fd = tcp_server_client_fd();
        if (fd < 0)
        {
            continue;   /* 没人连，丢弃（STM32 会周期重发） */
        }

        if (send(fd, buf, (size_t)n, 0) < 0)
        {
            /* 发送失败通常是客户端断开，accept 任务会处理 */
        }
    }
}

void uart_bridge_send(const uint8_t *data, size_t len)
{
    if ((data != NULL) && (len > 0U))
    {
        uart_write_bytes(BRIDGE_UART_PORT, data, len);
    }
}

void uart_bridge_start(void)
{
    xTaskCreate(tcp_to_uart_task, "tcp2uart", 4096, NULL, 6, NULL);
    xTaskCreate(uart_to_tcp_task, "uart2tcp", 4096, NULL, 6, NULL);
}
