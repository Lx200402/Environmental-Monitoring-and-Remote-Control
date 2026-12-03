/**
 * @file mqtt_app.c
 * MQTT 客户端：把 STM32 的状态发上去，把 App 的 JSON 命令转成二进制帧发给 STM32
 */
#include "mqtt_app.h"
#include "protocol.h"
#include "uart_bridge.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "mqtt_client.h"      /* ESP-IDF 的 esp-mqtt（组件自带头文件） */
#include "esp_log.h"

/* ================= 可改配置 ================= */
#define MQTT_URI        "mqtt://broker.emqx.io:1883"
#define TOPIC_STATUS    "yehuo/c8f3/status"   /* 一条 JSON，适合 IoT MQTT Panel */
#define TOPIC_CMD       "yehuo/c8f3/cmd"
/* 单值 topic（纯数字），适合 MQTT Dash 这种简单 App */
#define TOPIC_T         "yehuo/c8f3/t"
#define TOPIC_H         "yehuo/c8f3/h"
#define TOPIC_L         "yehuo/c8f3/l"
#define TOPIC_B         "yehuo/c8f3/b"
#define TOPIC_RELAY     "yehuo/c8f3/relay"
#define TOPIC_FAN       "yehuo/c8f3/fan"
/* =========================================== */

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t s_client = NULL;
static volatile int s_relay  = 0;
static volatile int s_fan    = 0;
static volatile int s_manual = 0;

/* 从 JSON 里取一个整数键，取不到返回 def */
static int json_int(const char *s, size_t len, const char *key, int def)
{
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);

    const char *p = strstr(s, pat);
    if (p == NULL)
    {
        return def;
    }
    p += strlen(pat);
    while ((p < s + len) && (*p != ':'))
    {
        p++;
    }
    if (p >= s + len)
    {
        return def;
    }
    return atoi(p + 1);
}

/* 把 App 的 JSON 命令转成二进制帧 */
static void handle_command(const char *data, size_t len)
{
    uint8_t  frame[16];
    uint16_t n = 0;
    int v;

    v = json_int(data, len, "relay", -1);
    if (v >= 0)
    {
        uint8_t p = (v != 0) ? 1 : 0;
        n = proto_build_cmd(CMD_RELAY, &p, 1, frame);
        uart_bridge_send(frame, n);
        s_relay = p;
        ESP_LOGI(TAG, "cmd relay=%d", p);
        return;
    }

    v = json_int(data, len, "fan", -1);
    if (v >= 0)
    {
        if (v > 100) v = 100;
        uint16_t duty = (uint16_t)(v * 19999 / 100);
        uint8_t p[2] = { (uint8_t)(duty & 0xFF), (uint8_t)(duty >> 8) };
        n = proto_build_cmd(CMD_FAN, p, 2, frame);
        uart_bridge_send(frame, n);
        s_fan = v;
        ESP_LOGI(TAG, "cmd fan=%d%%", v);
        return;
    }

    v = json_int(data, len, "servo", -1);
    if (v >= 0)
    {
        if (v > 180) v = 180;
        uint16_t us = (uint16_t)(500 + v * 2000 / 180);
        uint8_t p[2] = { (uint8_t)(us & 0xFF), (uint8_t)(us >> 8) };
        n = proto_build_cmd(CMD_SERVO, p, 2, frame);
        uart_bridge_send(frame, n);
        ESP_LOGI(TAG, "cmd servo=%d deg", v);
        return;
    }

    v = json_int(data, len, "mode", -1);
    if (v >= 0)
    {
        uint8_t p = (v != 0) ? 1 : 0;
        n = proto_build_cmd(CMD_AUTO_EN, &p, 1, frame);
        uart_bridge_send(frame, n);
        s_manual = (p != 0) ? 0 : 1;
        ESP_LOGI(TAG, "cmd mode=%s", p ? "auto" : "manual");
        return;
    }

    ESP_LOGW(TAG, "unknown cmd: %.*s", (int)len, data);
}

static void mqtt_event(void *args, esp_event_base_t base, int32_t id, void *event_data)
{
    (void)args;
    (void)base;

    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "connected");
        esp_mqtt_client_subscribe(s_client, TOPIC_CMD, 1);
        mqtt_app_publish();
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "disconnected, retrying...");
        break;

    case MQTT_EVENT_DATA:
        handle_command(ev->data, (size_t)ev->data_len);
        break;

    default:
        break;
    }
}

void mqtt_app_start(void)
{
    esp_mqtt_client_config_t cfg = {0};
    cfg.broker.address.uri = MQTT_URI;

    s_client = esp_mqtt_client_init(&cfg);
    if (s_client == NULL)
    {
        ESP_LOGE(TAG, "init failed");
        return;
    }

    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event, NULL);
    esp_mqtt_client_start(s_client);

    ESP_LOGI(TAG, "broker=%s", MQTT_URI);
    ESP_LOGI(TAG, "pub=%s sub=%s", TOPIC_STATUS, TOPIC_CMD);
}

void mqtt_app_publish(void)
{
    if (s_client == NULL)
    {
        return;
    }

    const sensor_wire_t *s = proto_latest();
    char buf[160];
    char one[24];

    /* 1) 一整条 JSON（IoT MQTT Panel 用 JSON 路径取字段） */
    int n = snprintf(buf, sizeof(buf),
                     "{\"t\":%.1f,\"h\":%.1f,\"l\":%u,\"b\":%.2f,\"relay\":%d,\"fan\":%d,\"manual\":%d}",
                     s->temperature, s->humidity, (unsigned)s->light, s->battery_v,
                     s_relay, s_fan, s_manual);
    esp_mqtt_client_publish(s_client, TOPIC_STATUS, buf, n, 1, 0);

    /* 2) 单值 topic（纯数字，MQTT Dash 这类 App 直接显示） */
    n = snprintf(one, sizeof(one), "%.1f", s->temperature);
    esp_mqtt_client_publish(s_client, TOPIC_T, one, n, 1, 0);
    n = snprintf(one, sizeof(one), "%.1f", s->humidity);
    esp_mqtt_client_publish(s_client, TOPIC_H, one, n, 1, 0);
    n = snprintf(one, sizeof(one), "%u", (unsigned)s->light);
    esp_mqtt_client_publish(s_client, TOPIC_L, one, n, 1, 0);
    n = snprintf(one, sizeof(one), "%.2f", s->battery_v);
    esp_mqtt_client_publish(s_client, TOPIC_B, one, n, 1, 0);
    n = snprintf(one, sizeof(one), "%d", s_relay);
    esp_mqtt_client_publish(s_client, TOPIC_RELAY, one, n, 1, 0);
    n = snprintf(one, sizeof(one), "%d", s_fan);
    esp_mqtt_client_publish(s_client, TOPIC_FAN, one, n, 1, 0);
}
