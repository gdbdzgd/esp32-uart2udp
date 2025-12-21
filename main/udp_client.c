#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/message_buffer.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/sockets.h"
#include "config.h"

// Message buffers
extern MessageBufferHandle_t xMessageBufferRx1;

extern MessageBufferHandle_t xMessageBufferRx2;

extern size_t xItemSize;
extern system_config_t g_config;

static const char *TAG = "UDP-CLIENT";

void udp_client(void *pvParameters) {
    ESP_LOGI(TAG, "UDP Client started");
    ESP_LOGI(TAG, "UDP Client target IP : %s ", g_config.udp_target_ip);
    ESP_LOGI(TAG, "UDP Client uart1 target PORT : %d ", g_config.uart1_udp_send_port);
    ESP_LOGI(TAG, "UDP Client uart2 target PORT : %d ", g_config.uart2_udp_send_port);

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
    addr.sin_addr.s_addr = inet_addr(g_config.udp_target_ip);

    char buffer[xItemSize];

    while(1) {
        // Handle UART1 data
        size_t recv1 = xMessageBufferReceive(xMessageBufferRx1, buffer, sizeof(buffer), 0);
        if (recv1 > 0) {
            addr.sin_port = htons(g_config.uart1_udp_send_port);
            int ret = sendto(sock, buffer, recv1, 0, (struct sockaddr *)&addr, sizeof(addr));
            if (ret != recv1) {
                ESP_LOGE(TAG, "UART1 sendto failed: ret=%d, expected=%d", ret, recv1);
            } else {
                ESP_LOGD(TAG, "Sent %d bytes from UART1 to %s:%d", 
                         recv1, g_config.udp_target_ip, g_config.uart1_udp_send_port);
            }
        }

        // Handle UART2 data
        size_t recv2 = xMessageBufferReceive(xMessageBufferRx2, buffer, sizeof(buffer), 0);
        if (recv2 > 0) {
            addr.sin_port = htons(g_config.uart2_udp_send_port);
            int ret = sendto(sock, buffer, recv2, 0, (struct sockaddr *)&addr, sizeof(addr));
            if (ret != recv2) {
                ESP_LOGE(TAG, "UART2 sendto failed: ret=%d, expected=%d", ret, recv2);
            } else {
                ESP_LOGD(TAG, "Sent %d bytes from UART2 to %s:%d", 
                         recv1, g_config.udp_target_ip, g_config.uart2_udp_send_port);
            }
        }

        vTaskDelay(10 / portTICK_PERIOD_MS);
    }

    close(sock);
    vTaskDelete(NULL);
}
