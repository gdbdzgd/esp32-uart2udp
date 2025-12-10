#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/message_buffer.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/sockets.h"

// Message buffers
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_RX_ENABLED
extern MessageBufferHandle_t xMessageBufferRx1;
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_RX_ENABLED
extern MessageBufferHandle_t xMessageBufferRx2;
#endif
#endif

extern size_t xItemSize;

static const char *TAG = "UDP-CLIENT";

void udp_client(void *pvParameters) {
    ESP_LOGI(TAG, "UDP Client started");
    ESP_LOGI(TAG, "UDP Client target IP : %s ", CONFIG_UDP_TARGET_IP);
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_RX_ENABLED
    ESP_LOGI(TAG, "UDP Client uart1 target PORT : %d ", CONFIG_UART1_UDP_SEND_PORT);
#endif
#endif
#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_RX_ENABLED
    ESP_LOGI(TAG, "UDP Client uart2 target PORT : %d ", CONFIG_UART2_UDP_SEND_PORT);
#endif
#endif

    // Create socket
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Failed to create socket");
        vTaskDelete(NULL);
        return;
    }

    // Common address structure
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(CONFIG_UDP_TARGET_IP);

    char buffer[xItemSize];

    while(1) {
        // Handle UART1 data
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_RX_ENABLED
        size_t recv1 = xMessageBufferReceive(xMessageBufferRx1, buffer, sizeof(buffer), 0);
        if (recv1 > 0) {
            addr.sin_port = htons(CONFIG_UART1_UDP_SEND_PORT);
            int ret = sendto(sock, buffer, recv1, 0, (struct sockaddr *)&addr, sizeof(addr));
            if (ret != recv1) {
                ESP_LOGE(TAG, "UART1 sendto failed: ret=%d, expected=%d", ret, recv1);
            } else {
                ESP_LOGD(TAG, "Sent %d bytes from UART1 to %s:%d", 
                         recv1, CONFIG_UDP_TARGET_IP, CONFIG_UART1_UDP_SEND_PORT);
            }
        }
#endif
#endif

        // Handle UART2 data
#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_RX_ENABLED
        size_t recv2 = xMessageBufferReceive(xMessageBufferRx2, buffer, sizeof(buffer), 0);
        if (recv2 > 0) {
            addr.sin_port = htons(CONFIG_UART2_UDP_SEND_PORT);
            int ret = sendto(sock, buffer, recv2, 0, (struct sockaddr *)&addr, sizeof(addr));
            if (ret != recv2) {
                ESP_LOGE(TAG, "UART2 sendto failed: ret=%d, expected=%d", ret, recv2);
            } else {
                ESP_LOGD(TAG, "Sent %d bytes from UART2 to %s:%d", 
                         recv2, CONFIG_UDP_TARGET_IP, CONFIG_UART2_UDP_SEND_PORT);
            }
        }
#endif
#endif

        vTaskDelay(10 / portTICK_PERIOD_MS);
    }

    close(sock);
    vTaskDelete(NULL);
}
