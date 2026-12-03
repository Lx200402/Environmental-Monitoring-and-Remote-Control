# 设计说明

## 1. 软件分层

```
应用层   app/ui_huanjing/custom/custom.c   页面切换、按键焦点、数据刷新
         app/settings.c                    运行时阈值
服务层   services/dht11                    单总线驱动
         services/actuator                 继电器/蜂鸣器
         services/remote                   USART2 传输 + 命令任务
         services/comm/heartbeat           在线检测
         services/protocol/frame_codec     纯协议（与硬件无关）
         services/lvgl_port                双缓冲 + DMA2D + LTDC
驱动层   HAL：ADC / TIM / UART / LTDC / DMA2D / FMC
```

关键设计：`frame_codec.c` 不依赖 HAL，可在 PC 上编译并做单元测试。

## 2. FreeRTOS 任务

| 任务 | 优先级 | 周期 | 职责 |
|---|---|---|---|
| test02 | BelowNormal | 1s / 100ms(手动) | 采集、阈值联动、PWM 输出、周期上报 |
| myTask03 | BelowNormal1 | — | SDRAM/LCD 初始化，继电器跟随，远程命令处理 |
| keyTask | Normal | 5~20ms | LVGL 刷新 |
| remoteRecv | High | 事件 | 中断通知 → 解帧 → 入队 |
| remoteCmd | AboveNormal | 事件 | 执行命令 |
| remoteHb | Low | 500ms | 心跳（3s 发 / 10s 超时） |

同步机制：
- **互斥量** `g_app_data_mutex` 保护共享结构体
- **二值信号量** `s_disp_ready` 通知 UI 显示硬件就绪
- **任务通知** 替代轮询，UART 收到字节即唤醒接收任务

## 3. 显示优化

| 问题 | 方案 |
|---|---|
| 撕裂/闪烁 | 双缓冲 + 场消隐（RRIF）切换 |
| 软件填充慢（约 13MB/s） | DMA2D 硬件填充/拷贝（约 128MB/s） |
| 冗余重绘 | 只重绘失效区；值不变不刷新 |
| 切页残影 | 用 `lv_scr_load()` 而非动画切换（避免 prev_scr 残留） |

## 4. 控制策略

| 条件 | 动作 |
|---|---|
| 温度 > 30℃ | 风扇按温差线性提速（40%→100%），报警 |
| 温度 < 8℃ | 继电器吸合（加热），报警 |
| 湿度 > 80% | 风扇 ≥50% 通风 + 继电器吸合（除湿） |
| 湿度 < 30% | 报警 |
| 光照 < 20% | 继电器吸合（补光），报警 |

迟滞：温度 ±1.0℃、湿度 ±2%、光照 ±3%，防止阈值附近抖动。

## 5. 调试记录（问题与解决）

| 现象 | 根因 | 解决 |
|---|---|---|
| DHT11 读不到 | 引脚配置与实际接线不一致（PE2 vs PA4） | 统一为 PA4 |
| 屏幕闪/撕裂 | 单缓冲直接写正在扫描的显存 | 双缓冲 + 场消隐切换 |
| 切页后旧界面残留 | 用动画切页导致 prev_scr 未清 | 改用 `lv_scr_load()` |
| 远程继电器命令无效 | 自动模式每秒写回覆盖了命令 | 写回前再次确认仍处于自动模式 |
| 板子反复复位 | 仅靠 ST-Link 3.3V 供电，带不动 LCD | 改用独立 USB 供电 |
| ESP32 烧录失败 | CH340 未接 EN/IO0，无法自动进下载模式 | 手动 BOOT+EN 或 VS Code 烧录 |
