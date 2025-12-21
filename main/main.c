#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/message_buffer.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "driver/uart.h"
#include "mdns.h"

// ===== 新增头文件 =====
#include "config.h"      // 包含 g_config 变量声明
#include "web_server.h"  // 包含 web_server_start 函数声明

// ===== 新增宏定义 =====
#define RX_BUF_SIZE 1024  // UART 接收缓冲区大小

static const char *TAG = "MAIN";

// Message buffers
MessageBufferHandle_t xMessageBufferRx1 = NULL; // UART1->UDP
MessageBufferHandle_t xMessageBufferTx1 = NULL; // UDP->UART1

MessageBufferHandle_t xMessageBufferRx2 = NULL; // UART2->UDP
MessageBufferHandle_t xMessageBufferTx2 = NULL; // UDP->UART2

// Buffer configuration
size_t xBufferSizeBytes = 1024;
size_t xItemSize = 256;

/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;

/* WiFi event bits */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

static int s_retry_num = 0;

static void event_handler(void* arg, esp_event_base_t event_base,
                        int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < CONFIG_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG,"Failed to connect to AP");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

esp_err_t wifi_init_ap(void) {
    ESP_LOGI(TAG, "===== WiFi AP 初始化开始 =====");
    
    // 关键修复：停止 WiFi 如果已在运行
    ESP_LOGI(TAG, "停止已运行的 WiFi...");
    esp_wifi_stop();

    // 确保网络接口和事件循环只初始化一次
    static bool netif_initialized = false;
    static bool event_loop_initialized = false;

    if(!netif_initialized) {
        ESP_LOGI(TAG, "初始化网络接口...");
        ESP_ERROR_CHECK(esp_netif_init());
        netif_initialized = true;
        ESP_LOGI(TAG, "网络接口初始化完成");
    }

    if(!event_loop_initialized) {
        ESP_LOGI(TAG, "创建默认事件循环...");
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        event_loop_initialized = true;
        ESP_LOGI(TAG, "事件循环创建完成");
    }


    // 创建新的 AP 接口
    ESP_LOGI(TAG, "创建 AP 网络接口...");
    esp_netif_create_default_wifi_ap();

    // 如果 WiFi 未初始化，则初始化；如果已初始化，则忽略 ESP_ERR_INVALID_STATE
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_LOGI(TAG, "初始化 WiFi 驱动...");
    esp_err_t err = esp_wifi_init(&cfg);
    if(err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "WiFi 驱动初始化成功");

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = "",
            .password = "",
            .ssid_len = strlen(g_config.ap_ssid),
            .channel = 1,
            .authmode = WIFI_AUTH_OPEN,
            .max_connection = 4,
        },
    };

    strcpy((char*)wifi_config.ap.ssid, g_config.ap_ssid);
    if(strlen(g_config.ap_password) > 0) {
        ESP_LOGI(TAG, "配置 WPA2 认证模式");
        strncpy((char*)wifi_config.ap.password, g_config.ap_password, sizeof(wifi_config.ap.password)-1);
        wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        ESP_LOGI(TAG, "配置 OPEN 认证模式");
    }

    ESP_LOGI(TAG, "设置 WiFi 模式为 AP");
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    
    ESP_LOGI(TAG, "配置 AP 参数: SSID:%s, Channel:%d", g_config.ap_ssid, wifi_config.ap.channel);
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &wifi_config));
    
    ESP_LOGI(TAG, "启动 WiFi...");
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "===== WiFi AP 模式启动成功 =====");
    ESP_LOGI(TAG, "AP SSID:%s", g_config.ap_ssid);
    ESP_LOGI(TAG, "AP Password:%s", strlen(g_config.ap_password) > 0 ? g_config.ap_password : "无 (开放网络)");
    return ESP_OK;
}

esp_err_t wifi_init_sta(void) {
    ESP_LOGI(TAG, "===== WiFi STA 初始化开始 =====");
    
    // 关键修复：停止 WiFi 如果已在运行
    ESP_LOGI(TAG, "停止已运行的 WiFi...");
    esp_wifi_stop();
    
    // 确保网络接口和事件循环只初始化一次
    static bool netif_initialized = false;
    static bool event_loop_initialized = false;
    
    if(!netif_initialized) {
        ESP_LOGI(TAG, "初始化网络接口...");
        ESP_ERROR_CHECK(esp_netif_init());
        netif_initialized = true;
        ESP_LOGI(TAG, "网络接口初始化完成");
    }
    
    if(!event_loop_initialized) {
        ESP_LOGI(TAG, "创建默认事件循环...");
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        event_loop_initialized = true;
        ESP_LOGI(TAG, "事件循环创建完成");
    }

    // 直接创建 STA 接口（会自动处理已存在的情况）
    ESP_LOGI(TAG, "创建 STA 网络接口...");
    esp_netif_create_default_wifi_sta();

    s_wifi_event_group = xEventGroupCreate();
    ESP_LOGI(TAG, "创建 WiFi 事件组");

    // WiFi 初始化（处理 ESP_ERR_INVALID_STATE）
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_LOGI(TAG, "初始化 WiFi 驱动...");
    esp_err_t err = esp_wifi_init(&cfg);
    if(err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "WiFi 驱动初始化成功");

    // 注册事件处理程序（需要重复注册，因为 WiFi 已停止）
    ESP_LOGI(TAG, "注册 WiFi 事件处理程序...");
    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                       ESP_EVENT_ANY_ID,
                                                       &event_handler,
                                                       NULL,
                                                       &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                       IP_EVENT_STA_GOT_IP,
                                                       &event_handler,
                                                       NULL,
                                                       &instance_got_ip));
    ESP_LOGI(TAG, "事件处理程序注册完成");

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };
    
    // 复制运行时配置
    ESP_LOGI(TAG, "配置目标 AP: SSID:%s", g_config.wifi_ssid);
    strncpy((char*)wifi_config.sta.ssid, g_config.wifi_ssid, sizeof(wifi_config.sta.ssid)-1);
    strncpy((char*)wifi_config.sta.password, g_config.wifi_password, sizeof(wifi_config.sta.password)-1);

    ESP_LOGI(TAG, "设置 WiFi 模式为 STA");
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
    
    ESP_LOGI(TAG, "启动 WiFi 连接...");
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                          WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                          pdFALSE,
                                          pdFALSE,
                                          portMAX_DELAY);

    esp_err_t ret_value = ESP_OK;
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "===== WiFi STA 连接成功 =====");
        ESP_LOGI(TAG, "已连接到 AP SSID:%s", g_config.wifi_ssid);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "===== WiFi STA 连接失败 =====");
        ESP_LOGE(TAG, "无法连接到 AP SSID:%s", g_config.wifi_ssid);
        ret_value = ESP_FAIL;
    } else {
        ESP_LOGE(TAG, "===== WiFi STA 未知事件 =====");
        ret_value = ESP_FAIL;
    }

    ESP_ERROR_CHECK(esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, instance_got_ip));
    ESP_ERROR_CHECK(esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, instance_any_id));
    vEventGroupDelete(s_wifi_event_group);
    return ret_value;
}

// 运行时 UART 初始化
void uart_init_runtime(void) {
    ESP_LOGI(TAG, "===== UART 初始化开始 =====");
    
    if(g_config.uart1_enabled) {
        ESP_LOGI(TAG, "UART1 已启用，配置参数:");
        ESP_LOGI(TAG, "  波特率: %d", g_config.uart1_baud_rate);
        ESP_LOGI(TAG, "  TX 引脚: %s (GPIO %d)", 
                 g_config.uart1_tx_enabled ? "启用" : "禁用",
                 g_config.uart1_tx_gpio);
        ESP_LOGI(TAG, "  RX 引脚: %s (GPIO %d)", 
                 g_config.uart1_rx_enabled ? "启用" : "禁用",
                 g_config.uart1_rx_gpio);

        const uart_config_t uart1_config = {
            .baud_rate = g_config.uart1_baud_rate,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            #if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
            .source_clk = UART_SCLK_DEFAULT,
            #else
            .source_clk = UART_SCLK_APB,
            #endif
        };

        ESP_LOGI(TAG, "配置 UART1 参数...");
        uart_param_config(UART_NUM_1, &uart1_config);
        
        int tx_pin = g_config.uart1_tx_enabled ? g_config.uart1_tx_gpio : UART_PIN_NO_CHANGE;
        int rx_pin = g_config.uart1_rx_enabled ? g_config.uart1_rx_gpio : UART_PIN_NO_CHANGE;
        ESP_LOGI(TAG, "设置 UART1 引脚: TX=%d, RX=%d", tx_pin, rx_pin);

        uart_set_pin(UART_NUM_1, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
        
        ESP_LOGI(TAG, "安装 UART1 驱动...");
        uart_driver_install(UART_NUM_1, RX_BUF_SIZE * 2, 0, 0, NULL, 0);

        ESP_LOGI(TAG, "UART1 初始化完成");
    } else {
        ESP_LOGI(TAG, "UART1 未启用，跳过初始化");
    }

    if(g_config.uart2_enabled) {
        ESP_LOGI(TAG, "UART2 已启用，配置参数:");
        ESP_LOGI(TAG, "  波特率: %d", g_config.uart2_baud_rate);
        ESP_LOGI(TAG, "  TX 引脚: %s (GPIO %d)", 
                 g_config.uart2_tx_enabled ? "启用" : "禁用",
                 g_config.uart2_tx_gpio);
        ESP_LOGI(TAG, "  RX 引脚: %s (GPIO %d)", 
                 g_config.uart2_rx_enabled ? "启用" : "禁用",
                 g_config.uart2_rx_gpio);

        const uart_config_t uart2_config = {
            .baud_rate = g_config.uart2_baud_rate,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            #if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
            .source_clk = UART_SCLK_DEFAULT,
            #else
            .source_clk = UART_SCLK_APB,
            #endif
        };

        ESP_LOGI(TAG, "配置 UART2 参数...");
        uart_param_config(UART_NUM_2, &uart2_config);

        int tx_pin = g_config.uart2_tx_enabled ? g_config.uart2_tx_gpio : UART_PIN_NO_CHANGE;
        int rx_pin = g_config.uart2_rx_enabled ? g_config.uart2_rx_gpio : UART_PIN_NO_CHANGE;
        ESP_LOGI(TAG, "设置 UART2 引脚: TX=%d, RX=%d", tx_pin, rx_pin);

        uart_set_pin(UART_NUM_2, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

        ESP_LOGI(TAG, "安装 UART2 驱动...");
        uart_driver_install(UART_NUM_2, RX_BUF_SIZE * 2, 0, 0, NULL, 0);
        
        ESP_LOGI(TAG, "UART2 初始化完成");
    } else {
        ESP_LOGI(TAG, "UART2 未启用，跳过初始化");
    }

    ESP_LOGI(TAG, "===== UART 初始化完成 =====");
}

// 运行时 mDNS 初始化
void initialise_mdns_runtime(void) {
    ESP_LOGI(TAG, "===== mDNS 初始化开始 =====");
    
    ESP_LOGI(TAG, "初始化 mDNS...");
    ESP_ERROR_CHECK(mdns_init());
    
    ESP_LOGI(TAG, "设置 mDNS 主机名: %s", g_config.mdns_hostname);
    ESP_ERROR_CHECK(mdns_hostname_set(g_config.mdns_hostname));
    ESP_LOGI(TAG, "mDNS hostname set to: [%s]", g_config.mdns_hostname);
    
    ESP_LOGI(TAG, "注册 mDNS 服务: _uart2udp._udp");
    ESP_ERROR_CHECK(mdns_service_add(NULL, "_uart2udp", "_udp", 5353, NULL, 0));
    
    ESP_LOGI(TAG, "===== mDNS 初始化完成 =====");
}

// 函数原型声明
void udp_client(void *pvParameters);
void udp_listener(void *pvParameters);

void uart1_tx(void *pvParameters);
void uart1_rx(void *pvParameters);

void uart2_tx(void *pvParameters);
void uart2_rx(void *pvParameters);

void app_main(void) {
    //esp_log_level_set("WEB_SERVER", ESP_LOG_INFO);
    ESP_LOGI(TAG, "****************************************");
    ESP_LOGI(TAG, "***** 系统启动，应用程序主函数开始 *****");
    ESP_LOGI(TAG, "****************************************");

    // Initialize NVS
    ESP_LOGI(TAG, "步骤 1: 初始化 NVS 存储...");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS 空间不足或版本不匹配，正在擦除...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "NVS 存储初始化完成");

    // 加载配置（如果不存在则使用默认值）
    ESP_LOGI(TAG, "步骤 2: 加载系统配置...");
    ESP_LOGI(TAG, "正在从 NVS 加载配置数据...");
    config_load();
    ESP_LOGI(TAG, "配置加载完成");

    //
    // 根据配置启动 WiFi
    ESP_LOGI(TAG, "步骤 3: 根据配置启动 WiFi 模式...");
    ESP_LOGI(TAG, "配置的 WiFi 模式: %s", g_config.wifi_mode);
    
    if(strcmp(g_config.wifi_mode, "AP") == 0) {
        ESP_LOGI(TAG, "启动 WiFi AP 模式...");
        wifi_init_ap();
    } else {
        ESP_LOGI(TAG, "启动 WiFi STA 模式，尝试连接到: %s", g_config.wifi_ssid);
        if ( ESP_OK != wifi_init_sta() ){
            ESP_LOGE(TAG, "STA 模式连接失败，切换到 AP 模式");
            ESP_LOGI(TAG, "修改配置为 AP 模式并保存...");
            strcpy(g_config.wifi_mode, "AP");
            config_save();
            
            ESP_LOGI(TAG, "准备重启系统...");
            esp_restart();
        }
    }

    // 启动 Web 服务器
    ESP_LOGI(TAG, "步骤 4: 启动 Web 服务器...");
    web_server_start();
    ESP_LOGI(TAG, "Web 服务器启动完成");

    // 初始化 UART（使用运行时配置）
    ESP_LOGI(TAG, "步骤 5: 初始化 UART 串口...");
    uart_init_runtime();

    // 初始化 mDNS（使用运行时配置）
    ESP_LOGI(TAG, "步骤 6: 初始化 mDNS 服务...");
    initialise_mdns_runtime();

    // 创建消息缓冲区
    ESP_LOGI(TAG, "步骤 7: 创建消息缓冲区...");
    int buffer_count = 0;
    
    if(g_config.uart1_enabled) {
        if(g_config.uart1_rx_enabled) {
            ESP_LOGI(TAG, "创建 UART1-RX 消息缓冲区...");
            xMessageBufferRx1 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferRx1);
            buffer_count++;
        }
        if(g_config.uart1_tx_enabled) {
            ESP_LOGI(TAG, "创建 UART1-TX 消息缓冲区...");
            xMessageBufferTx1 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferTx1);
            buffer_count++;
        }
    }

    if(g_config.uart2_enabled) {
        if(g_config.uart2_rx_enabled) {
            ESP_LOGI(TAG, "创建 UART2-RX 消息缓冲区...");
            xMessageBufferRx2 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferRx2);
            buffer_count++;
        }
        if(g_config.uart2_tx_enabled) {
            ESP_LOGI(TAG, "创建 UART2-TX 消息缓冲区...");
            xMessageBufferTx2 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferTx2);
            buffer_count++;
        }
    }
    
    ESP_LOGI(TAG, "消息缓冲区创建完成，共创建 %d 个缓冲区", buffer_count);

    // 延迟确保 UART 驱动完全就绪
    ESP_LOGI(TAG, "等待 1 秒确保 UART 驱动就绪...");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 创建任务时检查配置
    ESP_LOGI(TAG, "步骤 8: 创建 FreeRTOS 任务...");
    int task_count = 0;
    
    xTaskCreate(udp_client, "UDP_CLIENT", 4096, NULL, 2, NULL);
//    xTaskCreate(udp_server, "UDP_SERVER", 2048, NULL, 2, NULL);

    if(g_config.uart1_enabled) {
        if(g_config.uart1_tx_enabled) {
            ESP_LOGI(TAG, "创建 UART1-TX 任务...");
            xTaskCreate(uart1_tx, "UART1-TX", 4096, NULL, 2, NULL);
            task_count++;
        }
        if(g_config.uart1_rx_enabled) {
            ESP_LOGI(TAG, "创建 UART1-RX 任务...");
            xTaskCreate(uart1_rx, "UART1-RX", 4096, NULL, 2, NULL);
            task_count++;
        }
    }

    if(g_config.uart2_enabled) {
        if(g_config.uart2_tx_enabled) {
            ESP_LOGI(TAG, "创建 UART2-TX 任务...");
            xTaskCreate(uart2_tx, "UART2-TX", 4096, NULL, 2, NULL);
            task_count++;
        }
        if(g_config.uart2_rx_enabled) {
            ESP_LOGI(TAG, "创建 UART2-RX 任务...");
            xTaskCreate(uart2_rx, "UART2-RX", 4096, NULL, 2, NULL);
            task_count++;
        }
    }

    ESP_LOGI(TAG, "任务创建完成，共创建 %d 个任务", task_count);

    ESP_LOGI(TAG, "****************************************");
    ESP_LOGI(TAG, "***** 系统启动完成，所有功能已就绪 *****");
    ESP_LOGI(TAG, "****************************************");
}
