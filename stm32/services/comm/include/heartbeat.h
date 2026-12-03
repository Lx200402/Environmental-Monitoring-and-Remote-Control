/**
 * @file heartbeat.h
 * 上位机/ESP 在线检测：每 3s 发一个心跳帧，10s 没收到任何帧 → 离线。
 * 收到任意命令帧即恢复在线（Remote_Start 里的接收任务会调用 Heartbeat_Feed）。
 */
#ifndef HEARTBEAT_H
#define HEARTBEAT_H

#include <stdint.h>

#define HEARTBEAT_INTERVAL_MS   3000U
#define HEARTBEAT_TIMEOUT_MS    10000U

typedef enum { LINK_ONLINE = 0, LINK_PENDING, LINK_OFFLINE } eLinkState;

void        Heartbeat_Init(void);
void        Heartbeat_Task(void);      /* 每 500ms 调一次 */
void        Heartbeat_Feed(void);      /* 收到任意命令时调 */
eLinkState  Heartbeat_GetState(void);
uint8_t     Heartbeat_IsOnline(void);

#endif /* HEARTBEAT_H */
