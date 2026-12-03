/**
 * @file tcp_server.h
 * TCP 服务器：手机/PC 连上来以后，字节原样转给 STM32
 */
#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <stdint.h>

/* 启动监听（后台任务） */
void tcp_server_start(uint16_t port);

/* 当前客户端 fd，-1 表示没有连接（给桥接任务用） */
int tcp_server_client_fd(void);

#endif /* TCP_SERVER_H */
