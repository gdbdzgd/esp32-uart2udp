# README_zh_CN.md

# esp32-uart2udp

esp32-uart2udp 是一个基于 ESP-IDF 框架的项目，实现了 ESP32 开发板上 UART 与 UDP 之间的双向数据转发功能。通过该项目，可将 UART 接口接收的数据转发到指定 UDP 服务器，同时将 UDP 接收的数据转发到 UART 接口，适用于需要在串口设备与网络之间建立数据通信的场景。


## 功能特点

- **双向数据转发**：支持 UART 到 UDP 及 UDP 到 UART 的双向数据传输。
- **多 UART 支持**：可配置启用 UART1 和/或 UART2 接口（通过编译选项控制）。
- **WiFi 连接**：采用 STA 模式连接指定 WiFi 网络。
- **mDNS 服务发现**：内置 mDNS 服务，便于网络中设备发现。
- **可配置参数**：支持通过菜单配置工具自定义 WiFi 信息、UART 波特率、引脚等参数。
- **多任务并发**：基于 FreeRTOS 任务和消息缓冲区实现异步通信，保证数据处理效率。


## 硬件要求

- ESP32 系列开发板（如 ESP32-WROOM-32、ESP32-C3 等）。
- 需根据配置的 UART 引脚连接外部串口设备（如传感器、MCU 等）。
- 稳定的 WiFi 网络环境。


## 软件依赖

- ESP-IDF 5.0 及以上版本（代码中包含版本适配逻辑）。
- mDNS 组件（`espressif/mdns`，版本 ^1.0.3）。


## 编译与烧录

### 1. 环境准备

确保已安装 ESP-IDF 开发环境，参考 [ESP-IDF 官方文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html) 完成环境搭建。

### 2. 克隆仓库

```bash
git clone https://github.com/your-repo/esp32-uart2udp.git
cd esp32-uart2udp
```

### 3. 配置项目

通过 ESP-IDF 菜单配置工具进行参数配置：

```bash
idf.py menuconfig
```

主要配置项：
- **WiFi 配置**：设置 WiFi 名称（SSID）和密码（`Component config -> WiFi -> WiFi STA Settings`）。
- **UART 配置**：
  - 启用 UART1 和/或 UART2（`Component config -> UART Configuration`）。
  - 配置 UART 波特率、TX/RX 引脚（如 `UART1 BAUD RATE`、`UART1 TX GPIO` 等）。
- **mDNS 配置**：设置设备的 mDNS 主机名（`Component config -> mDNS -> Hostname`）。

### 4. 编译与烧录

```bash
# 编译项目
idf.py build

# 烧录到设备（替换 COMx 为实际端口）
idf.py -p COMx flash

# 查看日志
idf.py -p COMx monitor
```


## 工作流程

1. **初始化**：启动后初始化 NVS、WiFi（STA 模式）、UART 接口和 mDNS 服务。
2. **任务创建**：
   - `udp_listener`：监听指定 UDP 端口，接收数据并转发到对应 UART 的发送缓冲区。
   - `udp_client`：从 UART 接收缓冲区读取数据，发送到指定 UDP 服务器。
   - `uartX_rx`：读取 UART 接口数据，写入 UART 接收缓冲区（X 为 1 或 2）。
   - `uartX_tx`：从 UART 发送缓冲区读取数据，通过 UART 接口发送（X 为 1 或 2）。
3. **数据转发**：通过 FreeRTOS 消息缓冲区实现任务间数据传递，保证线程安全。


## 配置说明

| 配置项                | 说明                                  | 配置路径                                  |
|-----------------------|---------------------------------------|-------------------------------------------|
| WiFi SSID             | 目标 WiFi 名称                        | `Component config -> WiFi -> SSID`        |
| WiFi Password         | 目标 WiFi 密码                        | `Component config -> WiFi -> Password`    |
| UART1 使能            | 是否启用 UART1 接口                   | `Component config -> UART Configuration -> Enable UART1` |
| UART1 波特率          | UART1 通信波特率（如 115200）         | `Component config -> UART Configuration -> UART1 BAUD RATE` |
| UART1 TX/RX 引脚      | UART1 发送/接收引脚号                 | `Component config -> UART Configuration -> UART1 TX GPIO` / `UART1 RX GPIO` |
| mDNS 主机名           | 设备在网络中的 mDNS 主机名            | `Component config -> mDNS -> Hostname`    |


## 许可证

本项目基于 GNU General Public License v3.0 开源，详见 [LICENSE](LICENSE) 文件。
