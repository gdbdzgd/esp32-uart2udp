#ifndef UDP_H
#define UDP_H

#include "freertos/FreeRTOS.h"
#include "lwip/sockets.h"

typedef struct {
    int local_port;         // 本地监听端口
    char remote_ip[16];     // 远程IP地址
    int remote_port;        // 远程端口
    QueueHandle_t tx_queue; // 接收UART数据，转发到UDP
    QueueHandle_t rx_queue; // 接收UDP数据，转发到UART
    bool tx_enable;         // 允许UDP发送
    bool rx_enable;         // 允许UDP接收
} udp_dev_t;

// 初始化UDP（创建队列）
void udp_init(udp_dev_t *dev);
// 启动UDP收发任务
void udp_start_tasks(udp_dev_t *dev);

#endif
