/**
 * @file remote_cmd.h
 * 远程控制任务层：接收任务 + 命令处理任务 + 心跳任务
 */
#ifndef REMOTE_CMD_H
#define REMOTE_CMD_H

/* 创建队列和任务（在调度器启动前调用） */
void Remote_Start(void);

/* 把当前状态打包成传感器帧发给上位机（周期上报 / 命令处理后调用） */
void Remote_SendStatus(void);

#endif /* REMOTE_CMD_H */
