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
#ifdef CONFIG_UART1_TX_ENABLED
extern MessageBufferHandle_t xMessageBufferTx1;
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
extern MessageBufferHandle_t xMessageBufferTx2;
#endif
#endif

extern size_t xItemSize;

static const char *TAG = "UDP-LISTENER";

#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_TX_ENABLED
static void udp_listener1(void *pvParameters) {
    ESP_LOGI(TAG, "UDP Listener 1 started on port %d", CONFIG_UART1_UDP_LISTEN_PORT);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(CONFIG_UART1_UDP_LISTEN_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Failed to create socket for UART1 listener");
        vTaskDelete(NULL);
        return;
    }

    int ret = bind(sock, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0) {
        ESP_LOGE(TAG, "Failed to bind socket for UART1 listener");
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in senderInfo;
    socklen_t senderInfoLen = sizeof(senderInfo);
    char buffer[xItemSize];

    while(1) {
        memset(buffer, 0, sizeof(buffer));
        int received = recvfrom(sock, buffer, sizeof(buffer), 0, 
                               (struct sockaddr*)&senderInfo, &senderInfoLen);
        
        if (received < 0) {
            ESP_LOGE(TAG, "UART1 recvfrom failed: errno %d", errno);
            break;
        }
        
        if (received > 0) {
            char senderstr[16];
            inet_ntop(AF_INET, &senderInfo.sin_addr, senderstr, sizeof(senderstr));
            ESP_LOGD(TAG, "Received %d bytes from %s:%d for UART1", 
                     received, senderstr, ntohs(senderInfo.sin_port));

            // Ensure data ends with LF for Arduino compatibility
            if (buffer[received-1] != 0x0a) {
                if (received < xItemSize - 1) {
                    buffer[received] = 0x0a;
                    received++;
                }
            }

            size_t sended = xMessageBufferSend(xMessageBufferTx1, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE(TAG, "UART1 buffer send failed (sent=%d, received=%d)", sended, received);
                break;
            }
        }
    }

    close(sock);
    vTaskDelete(NULL);
}
#endif
#endif

#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
static void udp_listener2(void *pvParameters) {
    ESP_LOGI(TAG, "UDP Listener 2 started on port %d", CONFIG_UART2_UDP_LISTEN_PORT);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(CONFIG_UART2_UDP_LISTEN_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Failed to create socket for UART2 listener");
        vTaskDelete(NULL);
        return;
    }

    int ret = bind(sock, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0) {
        ESP_LOGE(TAG, "Failed to bind socket for UART2 listener");
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in senderInfo;
    socklen_t senderInfoLen = sizeof(senderInfo);
    char buffer[xItemSize];

    while(1) {
        memset(buffer, 0, sizeof(buffer));
        int received = recvfrom(sock, buffer, sizeof(buffer), 0, 
                               (struct sockaddr*)&senderInfo, &senderInfoLen);
        
        if (received < 0) {
            ESP_LOGE(TAG, "UART2 recvfrom failed: errno %d", errno);
            break;
        }
        
        if (received > 0) {
            char senderstr[16];
            inet_ntop(AF_INET, &senderInfo.sin_addr, senderstr, sizeof(senderstr));
            ESP_LOGD(TAG, "Received %d bytes from %s:%d for UART2", 
                     received, senderstr, ntohs(senderInfo.sin_port));

            // Ensure data ends with LF for Arduino compatibility
            if (buffer[received-1] != 0x0a) {
                if (received < xItemSize - 1) {
                    buffer[received] = 0x0a;
                    received++;
                }
            }

            size_t sended = xMessageBufferSend(xMessageBufferTx2, buffer, received, 100);
            if (sended != received) {
                ESP_LOGE(TAG, "UART2 buffer send failed (sent=%d, received=%d)", sended, received);
                break;
            }
        }
    }

    close(sock);
    vTaskDelete(NULL);
}
#endif
#endif

void udp_listener(void *pvParameters) {
    // Start UART1 listener if enabled
#ifdef CONFIG_UART1_ENABLED
#ifdef CONFIG_UART1_TX_ENABLED
    xTaskCreate(udp_listener1, "UDP-LISTENER1", 1024*3, NULL, 2, NULL);
#endif
#endif

    // Start UART2 listener if enabled
#ifdef CONFIG_UART2_ENABLED
#ifdef CONFIG_UART2_TX_ENABLED
    xTaskCreate(udp_listener2, "UDP-LISTENER2", 1024*3, NULL, 2, NULL);
#endif
#endif

    // This task can exit as it's only responsible for starting the listeners
    vTaskDelete(NULL);
}
