基于 STM32F429 的环境监测与远程控制系统
# 基于 STM32F429 的环境监测与远程控制系统

一个从**传感器采集 → 本地图形界面 → 阈值联动 → 手机远程控制**的完整物联网小系统：

- **STM32F429**（野火挑战者 V2）：采集温湿度/光照/电压，驱动继电器/舵机/风扇，800×480 触摸屏 + LVGL 界面
- **ESP32**：串口 ↔ TCP/MQTT 桥接
- **手机**：MQTT 面板 App（IoT MQTT Panel）实时查看与控制

---

## 效果预览

| STM32F429 主界面 | 手机端 MQTT 面板 |
|---|---|
| ![界面](docs/screenshots/ui.png) | ![手机端](docs/screenshots/app.jpg) |

![接线实物](docs/screenshots/hardware.jpg)

---

## 1. 系统结构

```
             ┌───────────── STM32F429 ─────────────┐
 DHT11 ─PA4─▶│                                     │
 光敏  ─PC1─▶│ 采集 → 阈值联动 → 执行器            │──LTDC──▶ 800×480 LCD (LVGL)
 分压  ─PC5─▶│            │                        │
             │      USART2 (PD5/PD6) 115200        │
             └────────────┼────────────────────────┘
                          │ 二进制帧（AA 55 ... XOR ... 55 AA）
                     ┌────▼────┐
                     │  ESP32  │  UART2 ↔ TCP:9000 + MQTT
                     └────┬────┘
                          │ WiFi
                     ┌────▼─────────────┐
                     │ broker.emqx.io   │
                     └────┬─────────────┘
                     ┌────▼────┐
                     │ 手机 App │
                     └─────────┘
```

## 2. 功能

| 模块 | 功能 |
|---|---|
| 采集 | DHT11 温湿度（2s）、光敏 ADC（1s，4 次平均）、电池分压（预留） |
| 显示 | 5 个页面：主页 / 环境详情 / 光照详情 / 电压详情 / 执行器；温湿度与光照曲线 |
| 交互 | KEY1 短按切焦点、长按切自动/手动；KEY2 短按确认、长按返回 |
| 控制 | 阈值联动：温度超限风扇调速、低温加热、高湿除湿、弱光补光；带迟滞防抖 |
| 远程 | USART2 二进制帧；ESP32 转 TCP 9000 / MQTT；手机 App 按钮控制 |
| 诊断 | 串口分级日志、心跳在线检测、DHT 掉线检测 |

## 3. 硬件接线

### STM32 侧

| 功能 | 引脚 | 备注 |
|---|---|---|
| DHT11 数据 | PA4 | 4.7k~10k 上拉 |
| 光照 | PC1 | ADC1_IN11，模块 AO |
| 电池分压 | PC5 | ADC1_IN15（未接电池时读数≈0） |
| 继电器 | PF8 | 高电平吸合 |
| 蜂鸣器 | PC6 | 低电平响 |
| 舵机 | PA6 | TIM3_CH1，50Hz，500~2500µs |
| 风扇 | PA7 | TIM3_CH2，50Hz PWM |
| 按键 | PA0 / PC13 | 按下为高 |
| 远程串口 | PD5 / PD6 | USART2 重映射（板上 J40 第 2 行） |

### ESP32 侧（ESP32-WROOM-32）

```
ESP32 GPIO17 (TX2) → STM32 PD6 (USART2_RX)
ESP32 GPIO16 (RX2) → STM32 PD5 (USART2_TX)
ESP32 GND          ↔ STM32 GND
ESP32 3V3          → 独立 3.3V（≥500mA）
```

## 4. 通信协议

帧格式（数值小端）：

```
命令帧： AA 55 | cmd | len | payload | XOR | 55 AA
数据帧： AA 55 | 24 字节结构体 | XOR | 55 AA
XOR = cmd/数据部分逐字节异或
```

| 命令 | 功能 | Payload |
|---|---|---|
| 0x01 | 继电器 | 1 字节 0/1 |
| 0x02 | 蜂鸣器 | 2 字节 ms |
| 0x03 | 设置阈值 | Thresholds（24 字节） |
| 0x04 | 读阈值 | 无（回 0x84） |
| 0x05 | 自动/手动 | 1 字节 1=自动 |
| 0x10 | 心跳 | 无 |
| 0x11 | 风扇 | 2 字节 0~19999 |
| 0x12 | 舵机 | 2 字节 500~2500µs |

数据帧结构（1 字节对齐）：

```c
struct {
    float temperature;    // ℃
    float humidity;       // %RH
    uint16_t light;       // 0~100 %
    float soil_humidity;  // 本板无
    float mq2_raw;        // 本板无
    uint16_t lux;         // 本板无
    float battery_v;      // V
}
```

## 5. MQTT 主题

| 方向 | Topic | 内容 |
|---|---|---|
| 上行 | `yehuo/c8f3/status` | JSON：`{"t":18.2,"h":41.0,"l":100,"b":0.00,"relay":0,"fan":0,"manual":0}` |
| 上行 | `yehuo/c8f3/t` `h` `l` `b` `relay` `fan` | 单值（纯文本） |
| 下行 | `yehuo/c8f3/cmd` | `{"relay":1}` / `{"fan":40}` / `{"servo":90}` / `{"mode":1}` |

Broker：`broker.emqx.io:1883`（公共测试服务器，无认证）

## 6. 编译与烧录

### STM32

```bash
cmake -B build/Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug
# 烧录（ST-Link）
STM32_Programmer_CLI -c port=SWD -w build/Debug/yehuo.elf -v -rst
```

### ESP32（ESP-IDF 5.5）

```bash
cd esp32
idf.py set-target esp32
idf.py -p COMx build flash monitor
```

烧录前先把 `esp32/main/main.c` 里的 `WIFI_SSID` / `WIFI_PASS` 改成你的 WiFi（仅 2.4G）。

## 7. 手机端

1. 安装 **IoT MQTT Panel**（Android）
2. 新建连接：Broker `broker.emqx.io`，Port `1883`，用户/密码留空
3. 添加控件：
   - Text Output ×4 → `yehuo/c8f3/t` `h` `l` `b`
   - Button → Topic `yehuo/c8f3/cmd`，Payload 分别填 `{"relay":1}`、`{"fan":40}` 等

## 8. 目录说明

```
stm32/                  STM32F429 工程（CubeMX + CMake）
  app/                  业务层：数据共享、阈值设置、LVGL 界面定制
  services/             驱动层：dht11 / actuator / protocol / remote / comm / display
  Core/                 CubeMX 生成的外设初始化与 FreeRTOS 任务
esp32/                  ESP-IDF 桥接工程
  main/                 wifi_sta / tcp_server / uart_bridge / protocol / mqtt_app
tools/                  PC 端测试脚本（串口/TCP/MQTT）
docs/                   设计说明
```

