#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/message_buffer.h"
#include "driver/uart.h"
#include "esp_log.h"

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
            ESP_LOG_BUFFER_HEXDUMP("UART1-TX", buffer, received, ESP_LOG_DEBUG);
            int txBytes = uart_write_bytes(UART_NUM_1, buffer, received);
            if (txBytes != received) {
                ESP_LOGE("UART1-TX", "Send failed (tx=%d, expected=%d)", txBytes, received);
                break;
            }
        }
    }
    vTaskDelete(NULL);
}
#endif

#ifdef CONFIG_UART1_RX_ENABLED
void uart1_rx(void* pvParameters) {
    ESP_LOGI(pcTaskGetName(NULL), "UART1 RX started (GPIO%d)", CONFIG_UART1_RX_GPIO);

    char buffer[xItemSize];
    while(1) {
        int received = uart_read_bytes(UART_NUM_1, buffer, xItemSize, 10 / portTICK_PERIOD_MS);
        if (received > 0) {
            ESP_LOG_BUFFER_HEXDUMP("UART1-RX", buffer, received, ESP_LOG_DEBUG);
            size_t sended = xMessageBufferSend(xMessageBufferRx1, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE("UART1-RX", "Buffer send failed (send=%d, received=%d)", sended, received);
                break;
            }
        }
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
    }
    vTaskDelete(NULL);
}
#endif

#ifdef CONFIG_UART2_RX_ENABLED
void uart2_rx(void* pvParameters) {
    ESP_LOGI(pcTaskGetName(NULL), "UART2 RX started (GPIO%d)", CONFIG_UART2_RX_GPIO);

    char buffer[xItemSize];
    while(1) {
        int received = uart_read_bytes(UART_NUM_2, buffer, xItemSize, 10 / portTICK_PERIOD_MS);
        if (received > 0) {
            ESP_LOG_BUFFER_HEXDUMP("UART2-RX", buffer, received, ESP_LOG_DEBUG);
            size_t sended = xMessageBufferSend(xMessageBufferRx2, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE("UART2-RX", "Buffer send failed (send=%d, received=%d)", sended, received);
                break;
            }
        }
    }
    vTaskDelete(NULL);
}
#endif
#endif
