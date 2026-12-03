/**
 * @file wifi_sta.h
 * WiFi STA 连接（断线自动重连）
 */
#ifndef WIFI_STA_H
#define WIFI_STA_H

#include <stdbool.h>
#include <stdint.h>

/* 初始化并开始连接（ssid/pass 不能为空） */
void wifi_sta_init(const char *ssid, const char *pass);

/* 等待拿到 IP，超时返回 false（之后仍会继续自动重连） */
bool wifi_sta_wait(uint32_t timeout_ms);

/* 当前是否已连接 */
bool wifi_sta_connected(void);

#endif /* WIFI_STA_H */
