/**
 * @file mqtt_app.h
 * MQTT：手机 App（IoT MQTT Panel / MQTT Dash 等）通过 broker 控制
 *
 *   上行  yehuo/c8f3/status   {"t":18.2,"h":41.0,"l":100,"b":0.00,"relay":0,"fan":0,"manual":0}
 *   下行  yehuo/c8f3/cmd      {"relay":1} / {"fan":50} / {"servo":90} / {"mode":1}
 */
#ifndef MQTT_APP_H
#define MQTT_APP_H

void mqtt_app_start(void);

/* 每解析到一帧传感器数据时调用，把状态发到 broker */
void mqtt_app_publish(void);

#endif /* MQTT_APP_H */
