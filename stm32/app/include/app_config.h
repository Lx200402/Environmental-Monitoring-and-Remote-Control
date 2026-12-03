#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 应用层集中配置
 *   - 任务优先级（数字越大越高，FreeRTOS 由 configMAX_PRIORITIES 决定上限）
 *   - 任务栈大小（单位：words，1 word = 4 byte on Cortex-M4）
 *   - 任务运行周期（毫秒）
 *   - 常量值
 *
 * 改这里就等于改整个系统的调度行为，不用去每个 .c 里找宏
 */

/* ====== FreeRTOS 任务优先级 ====== */
#define TASK_PRIO_RECV        osPriorityHigh       /* 串口接收，要快 */
#define TASK_PRIO_COMMAND     osPriorityAboveNormal
#define TASK_PRIO_SENSOR      osPriorityNormal
#define TASK_PRIO_AUTOCTRL    osPriorityNormal
#define TASK_PRIO_SEND        osPriorityBelowNormal
#define TASK_PRIO_HEARTBEAT   osPriorityLow
#define TASK_PRIO_LCD         osPriorityLow
#define TASK_PRIO_BUTTON      osPriorityLow

/* ====== FreeRTOS 任务栈 ====== */
#define STACK_LARGE           512    /* 需要浮点/数组的任务 */
#define STACK_MEDIUM          256
#define STACK_SMALL           128    /* 简单轮询 */

/* ====== 任务周期（毫秒） ====== */
#define PERIOD_SENSOR_MS      1000   /* 1秒采集一次 */
#define PERIOD_AUTOCTRL_MS    2000   /* 2秒决策一次 */
#define PERIOD_HEARTBEAT_MS   500
#define PERIOD_BUTTON_MS      10
#define PERIOD_POWER_MS       5000

/* ====== 阈值（默认值，EEPROM 存的是用户改过的） ====== */
#define DEFAULT_TEMP_HIGH     32.0f
#define DEFAULT_TEMP_LOW       5.0f
#define DEFAULT_HUMI_HIGH     90.0f
#define DEFAULT_HUMI_LOW      40.0f
#define DEFAULT_LIGHT_HIGH  3500.0f
#define DEFAULT_SOIL_LOW      30.0f

/* ====== EEPROM 地址 ====== */
#define EEPROM_ADDR_MAGIC      0x00    /* 4B 魔术字 0xA5B5 */
#define EEPROM_ADDR_VERSION    0x04    /* 1B 版本号 */
#define EEPROM_ADDR_THRESHOLD  0x10    /* 阈值起始 */

/* ====== SPI Flash 地址 ====== */
#define FLASH_ADDR_LOG_START   0x00100000   /* 日志区：从 1MB 位置开始 */

/* ====== 阈值联动（自动模式） ======
   温度/湿度用 ×10 的整数（0.1℃ / 0.1%），光照用百分比。 */
#define TH_TEMP_HIGH_X10     300     /* 30.0℃ 超上限：风扇按温差提速 + 报警 */
#define TH_TEMP_LOW_X10       80     /*  8.0℃ 低于下限：继电器吸合（加热）+ 报警 */
#define TH_HUMI_HIGH_X10     800     /* 80.0% 超上限：风扇通风 + 继电器吸合（除湿）*/
#define TH_HUMI_LOW_X10      300     /* 30.0% 低于下限：报警（提醒加湿） */
#define TH_LIGHT_LOW_PCT      20     /* 光照低于 20%：继电器吸合（补光）+ 报警 */

/* 迟滞：防止数值在阈值附近抖动导致继电器/风扇反复开关 */
#define TH_HYST_TEMP_X10      10     /* 1.0℃ */
#define TH_HYST_HUMI_X10      20     /* 2.0% */
#define TH_HYST_LIGHT_PCT      3     /* 3% */

/* ====== 协议常量 ====== */
#define FRAME_HEADER           0xAA55
#define FRAME_TAIL             0x55AA

/* ====== ADC 换算 ====== */
/* 电池分压：VBAT --- R_TOP ---+--- ADC(PC5)
                             |
                            R_BOT
                             |
                            GND
   实际电压 = 引脚电压 × (R_TOP + R_BOT) / R_BOT
   默认按 100k / 10k（11 倍）配置；用万用表量一下电池实际电压，
   对照串口 [ADC] 打印的换算值微调这两个数即可。 */
#define BAT_ADC_R_TOP_K        100
#define BAT_ADC_R_BOT_K        10

/* ====== 光照来源 ======
   1 = 板载 AP3216C（I2C1，需底板焊了这颗芯片）
   0 = 外部光敏模块接 PC1（ADC），按下面的 DARK/BRIGHT 标定
   当前底板扫描 I2C1 没有任何器件，用外接模块。 */
#define USE_AP3216C            0

/* 光照（PC1）：只需要填传感器输出电压的最小/最大值，方向由 INVERT 决定。
   实测（你的模块）：遮住光敏电阻 2953mV，手移开 1204mV
   —— 越亮电压越低，所以 INVERT = 1。
   换成其它模块时，看串口 [CTRL] 里的 L=xxxmV 重新填这两个数即可：
     LIGHT_MV_MIN = 最亮（手电筒直照）时的电压
     LIGHT_MV_MAX = 全黑（遮住）时的电压
   注意 MIN 必须小于 MAX，代码会自动裁剪。 */
#define LIGHT_MV_MIN         600
#define LIGHT_MV_MAX        3000
#define LIGHT_ADC_INVERT       1

#ifdef __cplusplus
}
#endif

#endif /* __APP_CONFIG_H__ */
