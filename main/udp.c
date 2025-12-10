#include "udp.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "string.h"

static const char *TAG = "UDP";

// UDP发送任务：从tx_queue取数据并发送到远程
static void udp_tx_task(void *arg) {
    udp_dev_t *dev = (udp_dev_t *)arg;
    int sock = -1;

    // 创建UDP socket
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "创建UDP发送socket失败: %d", errno);
        vTaskDelete(NULL);
    }

    // 配置远程地址
    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(dev->remote_port);
    if (inet_pton(AF_INET, dev->remote_ip, &dest_addr.sin_addr.s_addr) <= 0) {
        ESP_LOGE(TAG, "无效的远程IP: %s", dev->remote_ip);
        close(sock);
        vTaskDelete(NULL);
    }

    uint8_t data[1024];
    while (1) {
        // 从队列取数据（阻塞）
        if (xQueueReceive(dev->tx_queue, data, portMAX_DELAY)) {
            int len = strlen((char *)data);
            // 发送UDP数据
            int sent = sendto(sock, data, len, 0, 
                             (struct sockaddr *)&dest_addr, 
                             sizeof(dest_addr));
            if (sent != len) {
                ESP_LOGE(TAG, "UDP发送失败: 预期%d, 实际%d", len, sent);
            } else {
                ESP_LOGD(TAG, "UDP发送: %.*s", len, data);
            }
        }
    }

    close(sock);
    vTaskDelete(NULL);
}

// UDP接收任务：监听本地端口，接收数据并放入rx_queue
static void udp_rx_task(void *arg) {
    udp_dev_t *dev = (udp_dev_t *)arg;
    int sock = -1;

    // 创建UDP socket
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "创建UDP接收socket失败: %d", errno);
        vTaskDelete(NULL);
    }

    // 配置本地地址（绑定端口）
    struct sockaddr_in local_addr;
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = htons(dev->local_port);
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY); // 监听所有本地IP
    if (bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0) {
        ESP_LOGE(TAG, "绑定端口%d失败: %d", dev->local_port, errno);
        close(sock);
        vTaskDelete(NULL);
    }

    uint8_t data[1024];
    struct sockaddr_in source_addr;
    socklen_t source_addr_len = sizeof(source_addr);
    while (1) {
        // 接收UDP数据
        int len = recvfrom(sock, data, sizeof(data)-1, 0,
                          (struct sockaddr *)&source_addr, 
                          &source_addr_len);
        if (len < 0) {
            ESP_LOGE(TAG, "接收失败: %d", errno);
            continue;
        }
        if (len > 0) {
            data[len] = '\0';
            char src_ip[16];
            inet_ntop(AF_INET, &source_addr.sin_addr, src_ip, sizeof(src_ip));
            ESP_LOGD(TAG, "UDP从%s:%d接收: %.*s", 
                     src_ip, ntohs(source_addr.sin_port), len, data);
            // 发送到队列（阻塞）
            if (xQueueSend(dev->rx_queue, data, portMAX_DELAY) != pdPASS) {
                ESP_LOGE(TAG, "UDP队列满，数据丢失");
            }
        }
    }

    close(sock);
    vTaskDelete(NULL);
}

// 初始化UDP（创建消息队列）
void udp_init(udp_dev_t *dev) {
    // 创建队列（10个消息，每个最大1024字节）
    dev->tx_queue = xQueueCreate(10, 1024);
    dev->rx_queue = xQueueCreate(10, 1024);
    configASSERT(dev->tx_queue && dev->rx_queue); // 确保队列创建成功
}

// 启动UDP任务（根据使能配置）
void udp_start_tasks(udp_dev_t *dev) {
    if (dev->tx_enable) {
        xTaskCreate(udp_tx_task, "udp_tx_task", 4096, dev, 5, NULL);
    }
    if (dev->rx_enable) {
        xTaskCreate(udp_rx_task, "udp_rx_task", 4096, dev, 5, NULL);
    }
}
