#include "config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "string.h"

static const char *TAG = "CONFIG";
system_config_t g_config;

// 默认配置（首次启动或恢复出厂设置）
void config_set_default(void) {
    memset(&g_config, 0, sizeof(g_config));
    
    // WiFi 默认 AP 模式
    strcpy(g_config.wifi_mode, "STA");
    strcpy(g_config.ap_ssid, "esp32UART2udp");
    strcpy(g_config.ap_password, "");  // 空密码
    strcpy(g_config.wifi_ssid, "");
    strcpy(g_config.wifi_password, "");
    
    // UART1 默认配置
    g_config.uart1_enabled = true;
    g_config.uart1_rx_enabled = true;
    g_config.uart1_tx_enabled = false;
    g_config.uart1_baud_rate = 38400;
    g_config.uart1_tx_gpio = 10;
    g_config.uart1_rx_gpio = 12;
    g_config.uart1_udp_send_port = 4001;
    g_config.uart1_udp_listen_port = 4002;
    
    // UART2 默认禁用
    g_config.uart2_enabled = true;
    g_config.uart2_rx_enabled = true;
    g_config.uart2_tx_enabled = false;
    g_config.uart2_baud_rate = 38400;
    g_config.uart2_tx_gpio = 11;
    g_config.uart2_rx_gpio = 13;
    g_config.uart2_udp_send_port = 4003;
    g_config.uart2_udp_listen_port = 4004;
    
    // UDP 目标
    strcpy(g_config.udp_target_ip, "192.168.0.48");
    
    // mDNS
    strcpy(g_config.mdns_hostname, "esp32-uart2udp");
    

    /*    ESP_LOG_NONE,    // 不输出任何日志
    ESP_LOG_ERROR,   // 仅输出错误日志
    ESP_LOG_WARN,    // 输出错误和警告日志
    ESP_LOG_INFO,    // 输出错误、警告和信息日志
    ESP_LOG_DEBUG,   // 输出所有日志（最详细）
    ESP_LOG_VERBOSE  // 比 DEBUG 更详细（极少使用
    */
    g_config.loglevel = ESP_LOG_DEBUG;
}

// 从 NVS 加载配置
esp_err_t config_load(void) {
    nvs_handle_t nvs;
    //config_set_default();
    //config_save();
    esp_err_t err = nvs_open("uart2udp", NVS_READONLY, &nvs);
    
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "No config found, using defaults");
        config_set_default();
        return ESP_OK;
    }
    
    if (err != ESP_OK) return err;
    
    size_t config_size = sizeof(g_config);
    err = nvs_get_blob(nvs, "config", &g_config, &config_size);
    
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "Config not found, using defaults");
        config_set_default();
        err = ESP_OK;
    }
    
    nvs_close(nvs);
    return err;
}

// 保存配置到 NVS
esp_err_t config_save(void) {
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("uart2udp", NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;
    
    err = nvs_set_blob(nvs, "config", &g_config, sizeof(g_config));
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    
    nvs_close(nvs);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Config saved to NVS");
    } else {
        ESP_LOGE(TAG, "Failed to save config: %s", esp_err_to_name(err));
    }
    
    return err;
}

// 应用配置（重启服务）
esp_err_t config_apply(void) {
    // 标记需要重启的标志
    // 实际重启在 HTTP API 处理后执行
    return ESP_OK;
}
