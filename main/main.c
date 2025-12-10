#include <stdio.h>
#include <inttypes.h>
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

static const char *TAG = "MAIN";

// Message buffers
#ifdef CONFIG_UART1_ENABLED
MessageBufferHandle_t xMessageBufferRx1 = NULL;  // UART1->UDP
MessageBufferHandle_t xMessageBufferTx1 = NULL;  // UDP->UART1
#endif

#ifdef CONFIG_UART2_ENABLED
MessageBufferHandle_t xMessageBufferRx2 = NULL;  // UART2->UDP
MessageBufferHandle_t xMessageBufferTx2 = NULL;  // UDP->UART2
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

esp_err_t wifi_init_sta(void) {
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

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
            .ssid = CONFIG_ESP_WIFI_SSID,
            .password = CONFIG_ESP_WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };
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
        ESP_LOGI(TAG, "Connected to AP SSID:%s", CONFIG_ESP_WIFI_SSID);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s", CONFIG_ESP_WIFI_SSID);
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

#define RX_BUF_SIZE 1024

void uart_init(void) {
#ifdef CONFIG_UART1_ENABLED
    const uart_config_t uart1_config = {
        .baud_rate = CONFIG_UART1_BAUD_RATE,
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
    
    uart_driver_install(UART_NUM_1, RX_BUF_SIZE * 2, 0, 0, NULL, 0);
    uart_param_config(UART_NUM_1, &uart1_config);
    
    int tx_pin = UART_PIN_NO_CHANGE;
    int rx_pin = UART_PIN_NO_CHANGE;
    
#ifdef CONFIG_UART1_TX_ENABLED
    tx_pin = CONFIG_UART1_TX_GPIO;
#endif
#ifdef CONFIG_UART1_RX_ENABLED
    rx_pin = CONFIG_UART1_RX_GPIO;
#endif
    
    uart_set_pin(UART_NUM_1, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
#endif

#ifdef CONFIG_UART2_ENABLED
    const uart_config_t uart2_config = {
        .baud_rate = CONFIG_UART2_BAUD_RATE,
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
    
    uart_driver_install(UART_NUM_2, RX_BUF_SIZE * 2, 0, 0, NULL, 0);
    uart_param_config(UART_NUM_2, &uart2_config);
    
    
#ifdef CONFIG_UART2_TX_ENABLED
    tx_pin = CONFIG_UART2_TX_GPIO;
#endif
#ifdef CONFIG_UART2_RX_ENABLED
    rx_pin = CONFIG_UART2_RX_GPIO;
#endif
    
    uart_set_pin(UART_NUM_2, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
#endif
}

void initialise_mdns(void) {
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(CONFIG_MDNS_HOSTNAME));
    ESP_LOGI(TAG, "mDNS hostname set to: [%s]", CONFIG_MDNS_HOSTNAME);
    ESP_ERROR_CHECK(mdns_service_add(NULL, "_uart2udp", "_udp", 5353, NULL, 0));
}

// Function prototypes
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

    // Initialize WiFi
    ESP_ERROR_CHECK(wifi_init_sta());

    // Initialize UART
    uart_init();

    // Initialize mDNS
    initialise_mdns();

    // Create message buffers based on enabled UARTs
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_RX_ENABLED
    xMessageBufferRx1 = xMessageBufferCreate(xBufferSizeBytes);
    configASSERT(xMessageBufferRx1);
#endif
#ifdef CONFIG_UART1_TX_ENABLED
    xMessageBufferTx1 = xMessageBufferCreate(xBufferSizeBytes);
    configASSERT(xMessageBufferTx1);
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_RX_ENABLED
    xMessageBufferRx2 = xMessageBufferCreate(xBufferSizeBytes);
    configASSERT(xMessageBufferRx2);
#endif
#ifdef CONFIG_UART2_TX_ENABLED
    xMessageBufferTx2 = xMessageBufferCreate(xBufferSizeBytes);
    configASSERT(xMessageBufferTx2);
#endif
#endif

    // Start UDP tasks
    xTaskCreate(udp_listener, "UDP-LISTENER-MANAGER", 1024*2, NULL, 2, NULL);
    xTaskCreate(udp_client, "UDP-CLIENT", 1024*3, NULL, 2, NULL);

    // Start UART tasks based on configuration
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_TX_ENABLED
    xTaskCreate(uart1_tx, "UART1-TX", 1024*3, NULL, 2, NULL);
#endif
#ifdef CONFIG_UART1_RX_ENABLED
    xTaskCreate(uart1_rx, "UART1-RX", 1024*3, NULL, 2, NULL);
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
    xTaskCreate(uart2_tx, "UART2-TX", 1024*3, NULL, 2, NULL);
#endif
#ifdef CONFIG_UART2_RX_ENABLED
    xTaskCreate(uart2_rx, "UART2-RX", 1024*3, NULL, 2, NULL);
#endif
#endif
}
