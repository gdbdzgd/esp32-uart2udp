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
#ifdef CONFIG_UART1_ENABLED
MessageBufferHandle_t xMessageBufferRx1 = NULL; // UART1->UDP
MessageBufferHandle_t xMessageBufferTx1 = NULL; // UDP->UART1
#endif

#ifdef CONFIG_UART2_ENABLED
MessageBufferHandle_t xMessageBufferRx2 = NULL; // UART2->UDP
MessageBufferHandle_t xMessageBufferTx2 = NULL; // UDP->UART2
#endif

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
    // 关键修复：停止 WiFi 如果已在运行
    esp_wifi_stop();

    // 确保网络接口和事件循环只初始化一次
    static bool netif_initialized = false;
    static bool event_loop_initialized = false;

    if(!netif_initialized) {
        ESP_ERROR_CHECK(esp_netif_init());
        netif_initialized = true;
    }

    if(!event_loop_initialized) {
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        event_loop_initialized = true;
    }


    // 创建新的 AP 接口
    esp_netif_create_default_wifi_ap();

    // 如果 WiFi 未初始化，则初始化；如果已初始化，则忽略 ESP_ERR_INVALID_STATE
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_wifi_init(&cfg);
    if(err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(err));
        return err;
    }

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
        strncpy((char*)wifi_config.ap.password, g_config.ap_password, sizeof(wifi_config.ap.password)-1);
        wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "AP mode started. SSID:%s", g_config.ap_ssid);
    return ESP_OK;
}

esp_err_t wifi_init_sta(void) {
    // 关键修复：停止 WiFi 如果已在运行
    esp_wifi_stop();
    
    // 确保网络接口和事件循环只初始化一次
    static bool netif_initialized = false;
    static bool event_loop_initialized = false;
    
    if(!netif_initialized) {
        ESP_ERROR_CHECK(esp_netif_init());
        netif_initialized = true;
    }
    
    if(!event_loop_initialized) {
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        event_loop_initialized = true;
    }

    // 直接创建 STA 接口（会自动处理已存在的情况）
    esp_netif_create_default_wifi_sta();

    s_wifi_event_group = xEventGroupCreate();

    // WiFi 初始化（处理 ESP_ERR_INVALID_STATE）
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_wifi_init(&cfg);
    if(err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(err));
        return err;
    }

    // 注册事件处理程序（需要重复注册，因为 WiFi 已停止）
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
    strncpy((char*)wifi_config.sta.ssid, g_config.wifi_ssid, sizeof(wifi_config.sta.ssid)-1);
    strncpy((char*)wifi_config.sta.password, g_config.wifi_password, sizeof(wifi_config.sta.password)-1);

    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                          WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                          pdFALSE,
                                          pdFALSE,
                                          portMAX_DELAY);

    esp_err_t ret_value = ESP_OK;
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to AP SSID:%s", g_config.wifi_ssid);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s", g_config.wifi_ssid);
        ret_value = ESP_FAIL;
    } else {
        ESP_LOGE(TAG, "Unexpected event");
        ret_value = ESP_FAIL;
    }

    ESP_ERROR_CHECK(esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, instance_got_ip));
    ESP_ERROR_CHECK(esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, instance_any_id));
    vEventGroupDelete(s_wifi_event_group);
    return ret_value;
}
// 运行时 UART 初始化
void uart_init_runtime(void) {
#ifdef CONFIG_UART1_ENABLED
    if(g_config.uart1_enabled) {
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

        uart_param_config(UART_NUM_1, &uart1_config);
        int tx_pin = g_config.uart1_tx_enabled ? g_config.uart1_tx_gpio : UART_PIN_NO_CHANGE;
        int rx_pin = g_config.uart1_rx_enabled ? g_config.uart1_rx_gpio : UART_PIN_NO_CHANGE;

        uart_set_pin(UART_NUM_1, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
        uart_driver_install(UART_NUM_1, RX_BUF_SIZE * 2, 0, 0, NULL, 0);

    }
#endif

#ifdef CONFIG_UART2_ENABLED
    if(g_config.uart2_enabled) {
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

        uart_param_config(UART_NUM_2, &uart2_config);

        int tx_pin = g_config.uart2_tx_enabled ? g_config.uart2_tx_gpio : UART_PIN_NO_CHANGE;
        int rx_pin = g_config.uart2_rx_enabled ? g_config.uart2_rx_gpio : UART_PIN_NO_CHANGE;

        uart_set_pin(UART_NUM_2, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

        uart_driver_install(UART_NUM_2, RX_BUF_SIZE * 2, 0, 0, NULL, 0);
    }
#endif
}

// 运行时 mDNS 初始化
void initialise_mdns_runtime(void) {
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(g_config.mdns_hostname));
    ESP_LOGI(TAG, "mDNS hostname set to: [%s]", g_config.mdns_hostname);
    ESP_ERROR_CHECK(mdns_service_add(NULL, "_uart2udp", "_udp", 5353, NULL, 0));
}

// 函数原型声明
void udp_client(void *pvParameters);
void udp_listener(void *pvParameters);

#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_TX_ENABLED
void uart1_tx(void *pvParameters);
#endif
#ifdef CONFIG_UART1_RX_ENABLED
void uart1_rx(void *pvParameters);
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
void uart2_tx(void *pvParameters);
#endif
#ifdef CONFIG_UART2_RX_ENABLED
void uart2_rx(void *pvParameters);
#endif
#endif

void app_main(void) {
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 加载配置（如果不存在则使用默认值）
    ESP_LOGI(TAG, "Loading configuration...");
    config_load();

    // 根据配置启动 WiFi
    if(strcmp(g_config.wifi_mode, "AP") == 0) {
        ESP_LOGI(TAG, "Starting WiFi AP mode...");
        wifi_init_ap();
    } else {
        ESP_LOGI(TAG, "Starting WiFi STA mode...");
        if ( ESP_OK != wifi_init_sta() ){
        	ESP_LOGI(TAG, "BACK TO AP  mode...");
    		strcpy(g_config.wifi_mode, "AP");
		config_save();
    		esp_restart();
	}
    }

    // 启动 Web 服务器
    ESP_LOGI(TAG, "Starting web server...");
    web_server_start();

    // 初始化 UART（使用运行时配置）
    uart_init_runtime();

    // 初始化 mDNS（使用运行时配置）
    initialise_mdns_runtime();

        // 创建消息缓冲区
    if(g_config.uart1_enabled) {
#ifdef CONFIG_UART1_RX_ENABLED
        if(g_config.uart1_rx_enabled) {
            xMessageBufferRx1 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferRx1);
        }
#endif
#ifdef CONFIG_UART1_TX_ENABLED
        if(g_config.uart1_tx_enabled) {
            xMessageBufferTx1 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferTx1);
        }
#endif
    }

    if(g_config.uart2_enabled) {
#ifdef CONFIG_UART2_RX_ENABLED
        if(g_config.uart2_rx_enabled) {
            xMessageBufferRx2 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferRx2);
        }
#endif
#ifdef CONFIG_UART2_TX_ENABLED
        if(g_config.uart2_tx_enabled) {
            xMessageBufferTx2 = xMessageBufferCreate(xBufferSizeBytes);
            configASSERT(xMessageBufferTx2);
        }
#endif
    }

    // 延迟确保 UART 驱动完全就绪
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 创建任务时检查配置
    if(g_config.uart1_enabled) {
#ifdef CONFIG_UART1_TX_ENABLED
        if(g_config.uart1_tx_enabled) {
            xTaskCreate(uart1_tx, "UART1-TX", 4096, NULL, 2, NULL);
        }
#endif
#ifdef CONFIG_UART1_RX_ENABLED
        if(g_config.uart1_rx_enabled) {
            xTaskCreate(uart1_rx, "UART1-RX", 4096, NULL, 2, NULL);
        }
#endif
    }

    if(g_config.uart2_enabled) {
#ifdef CONFIG_UART2_TX_ENABLED
        if(g_config.uart2_tx_enabled) {
            xTaskCreate(uart2_tx, "UART2-TX", 4096, NULL, 2, NULL);
        }
#endif
#ifdef CONFIG_UART2_RX_ENABLED
        if(g_config.uart2_rx_enabled) {
            xTaskCreate(uart2_rx, "UART2-RX", 4096, NULL, 2, NULL);
        }
#endif
    }


    ESP_LOGI(TAG, "System startup complete!");
}
