idf_component_register(SRCS "main.c"
                            "wifi_sta.c"
                            "tcp_server.c"
                            "uart_bridge.c"
                            "protocol.c"
                            "mqtt_app.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp_wifi esp_netif nvs_flash driver mqtt)
