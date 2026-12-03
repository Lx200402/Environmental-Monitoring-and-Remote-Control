/**
 * @file uart_bridge.h
 * UART2（GPIO16=RX, GPIO17=TX, 115200）与 TCP / 网页的双向桥
 */
#ifndef UART_BRIDGE_H
#define UART_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#define BRIDGE_UART_TX_PIN   17
#define BRIDGE_UART_RX_PIN   16

/* 初始化 UART2 */
void uart_bridge_init(void);

/* 启动两个转发任务（TCP→UART、UART→TCP） */
void uart_bridge_start(void);

/* 往 UART2 发一帧（网页控制用） */
void uart_bridge_send(const uint8_t *data, size_t len);

#endif /* UART_BRIDGE_H */
