/**
 * @file tcp_server.c
 * TCP 服务器：监听端口，同一时刻只保留一个客户端（新连接会踢掉旧的）。
 */
#include "tcp_server.h"

#include <string.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "esp_log.h"

static const char *TAG = "tcp";
static volatile int s_client_fd = -1;

int tcp_server_client_fd(void)
{
    return s_client_fd;
}

static void accept_task(void *arg)
{
    uint16_t port = (uint16_t)(uintptr_t)arg;

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0)
    {
        ESP_LOGE(TAG, "socket failed");
        vTaskDelete(NULL);
        return;
    }

    int yes = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        ESP_LOGE(TAG, "bind %u failed", (unsigned)port);
        close(srv);
        vTaskDelete(NULL);
        return;
    }

    if (listen(srv, 2) < 0)
    {
        ESP_LOGE(TAG, "listen failed");
        close(srv);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "listening on port %u", (unsigned)port);

    for (;;)
    {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int fd = accept(srv, (struct sockaddr *)&peer, &peer_len);

        if (fd < 0)
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        ESP_LOGI(TAG, "client %s:%d connected", inet_ntoa(peer.sin_addr), ntohs(peer.sin_port));

        int old = s_client_fd;
        s_client_fd = fd;

        if (old >= 0)
        {
            close(old);   /* 踢掉旧连接 */
        }
    }
}

void tcp_server_start(uint16_t port)
{
    xTaskCreate(accept_task, "tcp_accept", 4096, (void *)(uintptr_t)port, 5, NULL);
}
