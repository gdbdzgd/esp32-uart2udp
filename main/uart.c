#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/message_buffer.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "config.h"

// Message buffers for UART1
#ifdef CONFIG_UART1_ENABLED
extern MessageBufferHandle_t xMessageBufferRx1;   // UART1接收->UDP发送
extern MessageBufferHandle_t xMessageBufferTx1;   // UDP接收->UART1发送
#endif

// Message buffers for UART2
#ifdef CONFIG_UART2_ENABLED
extern MessageBufferHandle_t xMessageBufferRx2;   // UART2接收->UDP发送
extern MessageBufferHandle_t xMessageBufferTx2;   // UDP接收->UART2发送
#endif

extern size_t xItemSize;

#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_TX_ENABLED
void uart1_tx(void* pvParameters) {
    ESP_LOGI(pcTaskGetName(NULL), "UART1 TX started (GPIO%d)", CONFIG_UART1_TX_GPIO);

    char buffer[xItemSize];
    while(1) {
        size_t received = xMessageBufferReceive(xMessageBufferTx1, buffer, sizeof(buffer), portMAX_DELAY);
        if (received > 0) {
            ESP_LOG_BUFFER_HEXDUMP("UART2-TX", buffer, received, ESP_LOG_DEBUG);
            int txBytes = uart_write_bytes(UART_NUM_1, buffer, received);
            if (txBytes != received) {
                ESP_LOGE("UART2-TX", "Send failed (tx=%d, expected=%d)", txBytes, received);
                break;
            }
        }
	vTaskDelay(pdMS_TO_TICKS(1));
    }
    vTaskDelete(NULL);
}
#endif

#ifdef CONFIG_UART1_RX_ENABLED
void uart1_rx(void* pvParameters) {
    // 关键修复：如果 UART1 被禁用，直接退出任务
    if (!g_config.uart1_enabled || !g_config.uart1_rx_enabled) {
        ESP_LOGW(pcTaskGetName(NULL), "UART1 RX disabled, task exiting");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(pcTaskGetName(NULL), "UART1 RX started (GPIO%d)", g_config.uart1_rx_gpio);

    char buffer[xItemSize];
    int error_count = 0;  // 错误计数器

    while(1) {
        int received = uart_read_bytes(UART_NUM_1, buffer, xItemSize, pdMS_TO_TICKS(50));

        if (received > 0) {
            error_count = 0;  // 成功时重置错误计数
            ESP_LOGD("UART1-RX", "Received %d bytes", received);
            size_t sended = xMessageBufferSend(xMessageBufferRx1, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE("UART1-RX", "Buffer send failed (send=%d, received=%d)", sended, received);
                break;
            }
        } else if (received < 0) {
            // 关键修复：抑制重复错误日志
            error_count++;
            if (error_count <= 3) {  // 只打印前3次错误
                ESP_LOGE("UART1-RX", "uart_read_bytes error: %d", received);
            } else if (error_count == 4) {
                ESP_LOGE("UART1-RX", "Further errors suppressed");
            }
            vTaskDelay(pdMS_TO_TICKS(1000));  // 出错时延迟1秒再试
        }

        vTaskDelay(pdMS_TO_TICKS(1));  // 主动让出CPU
    }
    vTaskDelete(NULL);
}

#endif

#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
void uart2_tx(void* pvParameters) {
    ESP_LOGI(pcTaskGetName(NULL), "UART2 TX started (GPIO%d)", CONFIG_UART2_TX_GPIO);

    char buffer[xItemSize];
    while(1) {
        size_t received = xMessageBufferReceive(xMessageBufferTx2, buffer, sizeof(buffer), portMAX_DELAY);
        if (received > 0) {
            ESP_LOG_BUFFER_HEXDUMP("UART2-TX", buffer, received, ESP_LOG_DEBUG);
            int txBytes = uart_write_bytes(UART_NUM_2, buffer, received);
            if (txBytes != received) {
                ESP_LOGE("UART2-TX", "Send failed (tx=%d, expected=%d)", txBytes, received);
                break;
            }
        }
	vTaskDelay(pdMS_TO_TICKS(1));
    }
    vTaskDelete(NULL);
}
#endif
#ifdef CONFIG_UART2_RX_ENABLED
void uart2_rx(void* pvParameters) {
    if (!g_config.uart2_enabled || !g_config.uart2_rx_enabled) {
        ESP_LOGW(pcTaskGetName(NULL), "UART2 RX disabled, task exiting");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(pcTaskGetName(NULL), "UART2 RX started (GPIO%d)", g_config.uart2_rx_gpio);

    char buffer[xItemSize];
    int error_count = 0;
    
    while(1) {
        int received = uart_read_bytes(UART_NUM_2, buffer, xItemSize, pdMS_TO_TICKS(50));
        
        if (received > 0) {
            error_count = 0;
            ESP_LOGD("UART2-RX", "Received %d bytes", received);
            size_t sended = xMessageBufferSend(xMessageBufferRx2, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE("UART2-RX", "Buffer send failed (send=%d, received=%d)", sended, received);
                break;
            }
        } else if (received < 0) {
            error_count++;
            if (error_count <= 3) {
                ESP_LOGE("UART2-RX", "uart_read_bytes error: %d", received);
            } else if (error_count == 4) {
                ESP_LOGE("UART2-RX", "Further errors suppressed");
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        
        vTaskDelay(pdMS_TO_TICKS(1));  // 主动让出CPU
    }
    vTaskDelete(NULL);
}
#endif
#endif
