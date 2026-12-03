/**
 * @file main.c
 * 野火 F429（yehuo）工程 —— ESP32 远程桥接固件
 *
 * 作用：把 STM32 的 USART3（PB10/PB11）和 TCP 端口打通。
 *
 *   WiFi(STA) ── 路由器 ── 手机/PC 的 TCP 客户端
 *        │
 *   TCP :9000  <──透传──>  UART2 (GPIO17=TX, GPIO16=RX, 115200)
 *                                │
 *                          STM32 PB10/PB11
 *
 * 引脚：
 *   ESP32 GPIO17 (TX2) → STM32 PB11
 *   ESP32 GPIO16 (RX2) → STM32 PB10
 *   GND 共地，ESP32 用独立 3.3V（≥500mA）
 *
 * 第一次使用：
 *   1. 改下面的 WIFI_SSID / WIFI_PASS
 *   2. idf.py set-target esp32        （工程原来是 esp32s3，必须改）
 *   3. idf.py build flash monitor
 */
#include <stdio.h>

#include "esp_log.h"

#include "wifi_sta.h"
#include "tcp_server.h"
#include "uart_bridge.h"
#include "mqtt_app.h"

/* ======== 改成你自己的 WiFi ======== */
#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"

/* ======== TCP 监听端口 ======== */
#define TCP_PORT    9000

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "yehuo ESP32 bridge: TCP %d <-> UART2", TCP_PORT);

    wifi_sta_init(WIFI_SSID, WIFI_PASS);

    if (wifi_sta_wait(30000))
    {
        ESP_LOGI(TAG, "wifi ready");
    }
    else
    {
        ESP_LOGW(TAG, "wifi not ready in 30s, continue (auto reconnect)");
    }

    uart_bridge_init();
    uart_bridge_start();
    tcp_server_start(TCP_PORT);
    mqtt_app_start();           /* 手机 App 通过 MQTT 控制 */
}
