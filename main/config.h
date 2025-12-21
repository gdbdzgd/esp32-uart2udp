#ifndef __RUNTIME_CONFIG_H__
#define __RUNTIME_CONFIG_H__

#include <stdbool.h>
#include "esp_err.h"  // 添加这行！
#include <stdint.h>
#include "esp_log.h"

// 配置结构体，与 Web 表单对应
typedef struct {
    // WiFi 配置
    char wifi_mode[8];          // "AP" 或 "STA"
    char wifi_ssid[32];
    char wifi_password[64];
    char ap_ssid[32];           // AP 模式 SSID
    char ap_password[64];       // AP 模式密码
    
    // UART1 配置
    bool uart1_enabled;
    bool uart1_rx_enabled;
    bool uart1_tx_enabled;
    uint32_t uart1_baud_rate;
    int uart1_tx_gpio;
    int uart1_rx_gpio;
    uint16_t uart1_udp_send_port;
    uint16_t uart1_udp_listen_port;
    
    // UART2 配置
    bool uart2_enabled;
    bool uart2_rx_enabled;
    bool uart2_tx_enabled;
    uint32_t uart2_baud_rate;
    int uart2_tx_gpio;
    int uart2_rx_gpio;
    uint16_t uart2_udp_send_port;
    uint16_t uart2_udp_listen_port;
    
    // UDP 目标
    char udp_target_ip[16];
    
    // mDNS
    char mdns_hostname[32];
    
    esp_log_level_t loglevel;
    
} system_config_t;

// 全局配置实例
extern system_config_t g_config;

// 函数声明
esp_err_t config_load(void);
esp_err_t config_save(void);
esp_err_t config_apply(void);
void config_set_default(void);

#endif
