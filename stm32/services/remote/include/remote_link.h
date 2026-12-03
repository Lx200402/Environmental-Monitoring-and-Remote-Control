/**
 * @file remote_link.h
 * 远程链路传输层（USART2 重映射：PD5=TX / PD6=RX，115200）
 *
 * 板上标着「UART2」的排针就是这两个脚；USART3(PB10/PB11) 在本板接到液晶座里，
 * 外部排针找不到，所以不用它。
 *
 * 收：逐字节中断 → ISR 写环形缓冲 + 通知任务（任务上下文里再解析帧）
 * 发：构建帧后阻塞发送（短帧，100ms 超时 + 重试）
 */
#ifndef REMOTE_LINK_H
#define REMOTE_LINK_H

#include <stdint.h>
#include "frame_codec.h"
#include "FreeRTOS.h"
#include "task.h"
#include "usart.h"

/* 初始化：自己配置 USART2(PD5/PD6) 并启动中断接收；huart 参数保留但不用 */
void RemoteLink_Init(UART_HandleTypeDef *huart, TaskHandle_t task_handle);

/* 任务上下文：从环形缓冲解析一条命令，成功返回 0 */
int RemoteLink_PopCommand(UART_Command *cmd);

/* 发送：传感器帧 / 命令帧（回应） */
int RemoteLink_SendSensor(const Sensors_Data_Wire *data);
int RemoteLink_SendCommand(uint8_t cmd, const uint8_t *payload, uint8_t len);

#endif /* REMOTE_LINK_H */
