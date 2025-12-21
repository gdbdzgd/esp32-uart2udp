#include "esp_http_server.h"
#include "config.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "string.h"
#include "cJSON.h"
#include <sys/param.h>

static const char *TAG = "WEB_SERVER";
static httpd_handle_t server = NULL;
static const char config_page_html[] = 
"<!DOCTYPE html>"
"<html lang=\"zh-CN\">"
"<head>"
"<meta charset=\"UTF-8\">"
"<meta name='viewport' content='width=device-width, initial-scale=1'>"
"<title>ESP32 UART2UDP 配置</title>"
"<style>"
"body{font-family:Arial,'Microsoft YaHei',sans-serif;max-width:800px;margin:0 auto;padding:20px;background:#f0f0f0}"
".section{background:white;padding:15px;margin:10px 0;border-radius:8px;box-shadow:0 2px 5px rgba(0,0,0,0.1)}"
"h2{color:#333;border-bottom:2px solid #4CAF50;padding-bottom:5px}"
"label{display:inline-block;width:200px;margin:8px 0;font-weight:bold}"
"input,select{width:250px;padding:8px;margin:5px;border:1px solid #ddd;border-radius:4px}"
"button{background:#4CAF50;color:white;padding:10px 20px;border:none;border-radius:4px;cursor:pointer;margin:10px 5px}"
"button:hover{background:#45a049}"
".gpio-item{display:flex;align-items:center;margin:5px 0}"
".gpio-item span{width:80px}"
".gpio-item select{width:120px}"
"#message{padding:10px;margin:10px 0;border-radius:4px;display:none}"
".success{background:#d4edda;color:#155724;border:1px solid #c3e6cb}"
".error{background:#f8d7da;color:#721c24;border:1px solid #f5c6cb}"
"</style>"
"</head>"
"<body>"
"<h1>ESP32 UART2UDP 配置</h1>"
"<div id='message'></div>"
"<form id='configForm'>"

"<!-- WiFi 配置 -->"
"<div class='section'>"
"<h2>WiFi 配置</h2>"
"<label>WiFi 模式:</label>"
"<select name='wifi_mode' id='wifi_mode'>"
"<option value='AP'>AP 模式</option>"
"<option value='STA'>STA 模式</option>"
"</select><br>"
"<label>AP SSID:</label><input type='text' id='ap_ssid' name='ap_ssid'><br>"
"<label>AP 密码:</label><input type='text' id='ap_password' name='ap_password' placeholder='留空为无密码'><br>"
"<label>STA SSID:</label><input type='text' id='wifi_ssid' name='wifi_ssid'><br>"
"<label>STA 密码:</label><input type='password' id='wifi_password' name='wifi_password'><br>"
"</div>"

"<!-- UART1 配置 -->"
"<div class='section'>"
"<h2>UART1 配置</h2>"
"<label>启用 UART1:</label><input type='checkbox' id='uart1_enabled' name='uart1_enabled'><br>"
"<label>启用 RX:</label><input type='checkbox' id='uart1_rx_enabled' name='uart1_rx_enabled'><br>"
"<label>启用 TX:</label><input type='checkbox' id='uart1_tx_enabled' name='uart1_tx_enabled'><br>"
"<label>波特率:</label><input type='number' id='uart1_baud_rate' name='uart1_baud_rate'><br>"
"<label>TX GPIO:</label><input type='number' id='uart1_tx_gpio' name='uart1_tx_gpio' min='0' max='39'><br>"
"<label>RX GPIO:</label><input type='number' id='uart1_rx_gpio' name='uart1_rx_gpio' min='0' max='39'><br>"
"<label>UDP 发送端口:</label><input type='number' id='uart1_udp_send_port' name='uart1_udp_send_port'><br>"
"<label>UDP 监听端口:</label><input type='number' id='uart1_udp_listen_port' name='uart1_udp_listen_port'><br>"
"</div>"

"<!-- UART2 配置 -->"
"<div class='section'>"
"<h2>UART2 配置</h2>"
"<label>启用 UART2:</label><input type='checkbox' id='uart2_enabled' name='uart2_enabled'><br>"
"<label>启用 RX:</label><input type='checkbox' id='uart2_rx_enabled' name='uart2_rx_enabled'><br>"
"<label>启用 TX:</label><input type='checkbox' id='uart2_tx_enabled' name='uart2_tx_enabled'><br>"
"<label>波特率:</label><input type='number' id='uart2_baud_rate' name='uart2_baud_rate'><br>"
"<label>TX GPIO:</label><input type='number' id='uart2_tx_gpio' name='uart2_tx_gpio' min='0' max='39'><br>"
"<label>RX GPIO:</label><input type='number' id='uart2_rx_gpio' name='uart2_rx_gpio' min='0' max='39'><br>"
"<label>UDP 发送端口:</label><input type='number' id='uart2_udp_send_port' name='uart2_udp_send_port'><br>"
"<label>UDP 监听端口:</label><input type='number' id='uart2_udp_listen_port' name='uart2_udp_listen_port'><br>"
"</div>"

"<!-- 高级配置 -->"
"<div class='section'>"
"<h2>高级配置</h2>"
"<label>UDP 目标 IP:</label><input type='text' id='udp_target_ip' name='udp_target_ip'><br>"
"<label>mDNS 主机名:</label><input type='text' id='mdns_hostname' name='mdns_hostname'><br>"
"</div>"

"<!-- 关键修复：type='button' 阻止表单提交 -->"
"<button type='button' onclick='saveConfig()'>保存配置</button>"
"<button type='button' onclick='rebootDevice()'>保存并重启</button>"
"</form>"

"<script>"
"console.log('JavaScript loaded successfully!');"

"function showMessage(msg,isSuccess){"
"  var msgEl=document.getElementById('message');"
"  msgEl.textContent=msg;"
"  msgEl.className=isSuccess?'success':'error';"
"  msgEl.style.display='block';"
"  setTimeout(()=>{msgEl.style.display='none';},5000);"
"}"


"function loadConfig(){"
"  console.log('[JS] 开始加载配置...');"
"  fetch('/api/config')"
"  .then(r=>{"
"    if(!r.ok)throw new Error('HTTP '+r.status);"
"    return r.json();"
"  })"
"  .then(data=>{"
"    console.log('[JS] 配置加载成功:', data);"
"    for(var k in data){"
"      var el=document.getElementById(k);"
"      if(el){"
"        if(el.type==='checkbox'){"
"          el.checked=data[k];"
"        }else{"
"          el.value=data[k];"
"        }"
"      }"
"    }"
"    console.log('[JS] 配置表单已更新');"
"  })"
"  .catch(err=>{"
"    console.error('[JS] 配置加载失败:', err);"
"    showMessage('加载配置失败: '+err.message, false);"
"  });"
"}"

"function saveConfig(){"
"  console.log('[JS] saveConfig() 被调用');  "
"  "
"  try{"
"    var config={};"
"    document.querySelectorAll('#configForm input, #configForm select').forEach(el=>{"
"      if(el.type==='checkbox'){"
"        config[el.name]=el.checked;"
"      }else{"
"        config[el.name]=el.value;"
"      }"
"    });"
"    console.log('[JS] 准备发送配置:', config);  "
"    "
"    fetch('/api/config',{"
"      method:'POST',"
"      headers:{'Content-Type':'application/json'},"
"      body:JSON.stringify(config)"
"    })"
"    .then(r=>{"
"      if(!r.ok)throw new Error('HTTP '+r.status);"
"      return r.json();"
"    })"
"    .then(data=>{"
"      console.log('[JS] 配置保存响应:', data);  "
"      showMessage(data.success?'配置已保存，重启后生效':'保存失败: '+(data.error||'未知错误'), data.success);"
"    })"
"    .catch(err=>{"
"      console.error('[JS] 配置保存错误:', err);  "
"      showMessage('网络错误: '+err.message, false);"
"    });"
"  }catch(error){"
"    console.error('[JS] JavaScript 执行错误:', error);"
"    showMessage('JavaScript 错误: '+error.message, false);"
"  }"
"}"

"function rebootDevice(){"
"  console.log('[JS] rebootDevice() 被调用');  "
"  "
"  if(!confirm('确定要重启设备以应用新配置吗？')){"
"    console.log('[JS] 用户取消重启');"
"    return;"
"  }"
"  "
"  console.log('[JS] 先保存配置...');"
"  saveConfig();"
"  "
"  setTimeout(()=>{"
"    console.log('[JS] 发送重启命令...');  "
"    fetch('/api/reboot',{method:'POST'})"
"    .then(()=>{"
"      showMessage('设备正在重启，请稍候...',true);"
"      console.log('[JS] 重启命令已发送，5秒后刷新页面');"
"      setTimeout(()=>location.reload(),5000);"
"    })"
"    .catch(err=>{"
"      console.error('[JS] 重启失败:', err);"
"      showMessage('重启失败: '+err.message, false);"
"    });"
"  },500);"
"}"

"window.onload=function(){"
"  console.log('[JS] 页面加载完成，开始初始化...');"
"  loadConfig();"
"}"

"</script>"
"</body></html>";

// 打印配置内容（调试用）
static void print_config_for_debug(void) {
    config_load();
    ESP_LOGI(TAG, "========== 当前配置内容 ==========");
    ESP_LOGI(TAG, "WiFi Mode: %s", g_config.wifi_mode);
    ESP_LOGI(TAG, "WiFi SSID: %s", g_config.wifi_ssid);
    ESP_LOGI(TAG, "AP SSID: %s", g_config.ap_ssid);
    ESP_LOGI(TAG, "UART1 Enabled: %d, RX: %d, TX: %d", 
             g_config.uart1_enabled, g_config.uart1_rx_enabled, g_config.uart1_tx_enabled);
    ESP_LOGI(TAG, "UART1 Baud: %d, TX_GPIO: %d, RX_GPIO: %d",
             g_config.uart1_baud_rate, g_config.uart1_tx_gpio, g_config.uart1_rx_gpio);
    ESP_LOGI(TAG, "UART1 UDP Send: %d, Listen: %d",
             g_config.uart1_udp_send_port, g_config.uart1_udp_listen_port);
    ESP_LOGI(TAG, "UART2 Enabled: %d, RX: %d, TX: %d",
             g_config.uart2_enabled, g_config.uart2_rx_enabled, g_config.uart2_tx_enabled);
    ESP_LOGI(TAG, "UART2 Baud: %d, TX_GPIO: %d, RX_GPIO: %d",
             g_config.uart2_baud_rate, g_config.uart2_tx_gpio, g_config.uart2_rx_gpio);
    ESP_LOGI(TAG, "UART2 UDP Send: %d, Listen: %d",
             g_config.uart2_udp_send_port, g_config.uart2_udp_listen_port);
    ESP_LOGI(TAG, "UDP Target IP: %s", g_config.udp_target_ip);
    ESP_LOGI(TAG, "mDNS Hostname: %s", g_config.mdns_hostname);
    ESP_LOGI(TAG, "==================================");
}

// GET /api/config - 获取配置
static esp_err_t api_get_config_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "收到 GET /api/config 请求，客户端: %s", 
             "connected");
    
    cJSON *root = cJSON_CreateObject();
    
    // WiFi 配置
    cJSON_AddStringToObject(root, "wifi_mode", g_config.wifi_mode);
    cJSON_AddStringToObject(root, "wifi_ssid", g_config.wifi_ssid);
    cJSON_AddStringToObject(root, "wifi_password", g_config.wifi_password);
    cJSON_AddStringToObject(root, "ap_ssid", g_config.ap_ssid);
    cJSON_AddStringToObject(root, "ap_password", g_config.ap_password);
    
    // UART1
    cJSON_AddBoolToObject(root, "uart1_enabled", g_config.uart1_enabled);
    cJSON_AddBoolToObject(root, "uart1_rx_enabled", g_config.uart1_rx_enabled);
    cJSON_AddBoolToObject(root, "uart1_tx_enabled", g_config.uart1_tx_enabled);
    cJSON_AddNumberToObject(root, "uart1_baud_rate", g_config.uart1_baud_rate);
    cJSON_AddNumberToObject(root, "uart1_tx_gpio", g_config.uart1_tx_gpio);
    cJSON_AddNumberToObject(root, "uart1_rx_gpio", g_config.uart1_rx_gpio);
    cJSON_AddNumberToObject(root, "uart1_udp_send_port", g_config.uart1_udp_send_port);
    cJSON_AddNumberToObject(root, "uart1_udp_listen_port", g_config.uart1_udp_listen_port);
    
    // UART2
    cJSON_AddBoolToObject(root, "uart2_enabled", g_config.uart2_enabled);
    cJSON_AddBoolToObject(root, "uart2_rx_enabled", g_config.uart2_rx_enabled);
    cJSON_AddBoolToObject(root, "uart2_tx_enabled", g_config.uart2_tx_enabled);
    cJSON_AddNumberToObject(root, "uart2_baud_rate", g_config.uart2_baud_rate);
    cJSON_AddNumberToObject(root, "uart2_tx_gpio", g_config.uart2_tx_gpio);
    cJSON_AddNumberToObject(root, "uart2_rx_gpio", g_config.uart2_rx_gpio);
    cJSON_AddNumberToObject(root, "uart2_udp_send_port", g_config.uart2_udp_send_port);
    cJSON_AddNumberToObject(root, "uart2_udp_listen_port", g_config.uart2_udp_listen_port);
    
    // 其他
    cJSON_AddStringToObject(root, "udp_target_ip", g_config.udp_target_ip);
    cJSON_AddStringToObject(root, "mdns_hostname", g_config.mdns_hostname);
    
    char *json_str = cJSON_Print(root);
    ESP_LOGI(TAG, "发送配置数据: %s", json_str);
    
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Content-Type", "application/json; charset=utf-8");
    httpd_resp_send(req, json_str, strlen(json_str));
    
    free(json_str);
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "配置数据发送完成");
    return ESP_OK;
}
// In web_server.c, replace the entire api_post_config_handler function:

static esp_err_t api_post_config_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "收到 POST /api/config 请求，内容长度: %d 字节", req->content_len);
    
    // 如果content_len太大，拒绝请求
    if (req->content_len > 8192) {
        ESP_LOGE(TAG, "请求内容过大: %d 字节", req->content_len);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "请求内容过大");
        return ESP_FAIL;
    }
    
    // 动态分配缓冲区
    char *buf = malloc(req->content_len + 1);
    if (!buf) {
        ESP_LOGE(TAG, "内存分配失败");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "内存不足");
        return ESP_FAIL;
    }
    
    int ret = httpd_req_recv(req, buf, req->content_len);
    if(ret < 0) {
        ESP_LOGE(TAG, "接收数据失败，错误码: %d", ret);
        free(buf);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "接收数据失败");
        return ESP_FAIL;
    }
    buf[ret] = '\0';
    
    ESP_LOGI(TAG, "接收到的原始数据: %s", buf);
    
    cJSON *root = cJSON_Parse(buf);
    free(buf); // 立即释放缓冲区
    
    if(!root) {
        ESP_LOGE(TAG, "JSON 解析失败，数据格式错误");
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr) {
            ESP_LOGE(TAG, "JSON错误位置: %s", error_ptr);
        }
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "无效的 JSON 格式");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "开始解析并更新配置...");
    
    // 使用临时变量存储配置，防止部分更新导致的不一致
    system_config_t temp_config = g_config;
    memcpy(&temp_config, &g_config, sizeof(system_config_t));  // ✅ 安全明确

    
    // 解析并更新配置 - 添加字段存在性检查
    // WiFi配置
    cJSON *item = cJSON_GetObjectItem(root, "wifi_mode");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.wifi_mode, item->valuestring, sizeof(temp_config.wifi_mode)-1);
    }
    
    item = cJSON_GetObjectItem(root, "wifi_ssid");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.wifi_ssid, item->valuestring, sizeof(temp_config.wifi_ssid)-1);
    }
    
    item = cJSON_GetObjectItem(root, "wifi_password");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.wifi_password, item->valuestring, sizeof(temp_config.wifi_password)-1);
    }
    
    item = cJSON_GetObjectItem(root, "ap_ssid");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.ap_ssid, item->valuestring, sizeof(temp_config.ap_ssid)-1);
    }
    
    item = cJSON_GetObjectItem(root, "ap_password");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.ap_password, item->valuestring, sizeof(temp_config.ap_password)-1);
    }
    
    // UART1配置
    item = cJSON_GetObjectItem(root, "uart1_enabled");
    if (item) temp_config.uart1_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart1_rx_enabled");
    if (item) temp_config.uart1_rx_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart1_tx_enabled");
    if (item) temp_config.uart1_tx_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart1_baud_rate");
    if (item && cJSON_IsNumber(item)) temp_config.uart1_baud_rate = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart1_tx_gpio");
    if (item && cJSON_IsNumber(item)) temp_config.uart1_tx_gpio = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart1_rx_gpio");
    if (item && cJSON_IsNumber(item)) temp_config.uart1_rx_gpio = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart1_udp_send_port");
    if (item && cJSON_IsNumber(item)) temp_config.uart1_udp_send_port = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart1_udp_listen_port");
    if (item && cJSON_IsNumber(item)) temp_config.uart1_udp_listen_port = item->valueint;
    
    // UART2配置
    item = cJSON_GetObjectItem(root, "uart2_enabled");
    if (item) temp_config.uart2_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart2_rx_enabled");
    if (item) temp_config.uart2_rx_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart2_tx_enabled");
    if (item) temp_config.uart2_tx_enabled = cJSON_IsTrue(item);
    
    item = cJSON_GetObjectItem(root, "uart2_baud_rate");
    if (item && cJSON_IsNumber(item)) temp_config.uart2_baud_rate = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart2_tx_gpio");
    if (item && cJSON_IsNumber(item)) temp_config.uart2_tx_gpio = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart2_rx_gpio");
    if (item && cJSON_IsNumber(item)) temp_config.uart2_rx_gpio = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart2_udp_send_port");
    if (item && cJSON_IsNumber(item)) temp_config.uart2_udp_send_port = item->valueint;
    
    item = cJSON_GetObjectItem(root, "uart2_udp_listen_port");
    if (item && cJSON_IsNumber(item)) temp_config.uart2_udp_listen_port = item->valueint;
    
    // 其他配置
    item = cJSON_GetObjectItem(root, "udp_target_ip");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.udp_target_ip, item->valuestring, sizeof(temp_config.udp_target_ip)-1);
    }
    
    item = cJSON_GetObjectItem(root, "mdns_hostname");
    if (item && cJSON_IsString(item)) {
        strncpy(temp_config.mdns_hostname, item->valuestring, sizeof(temp_config.mdns_hostname)-1);
    }
    
    cJSON_Delete(root);
    
    // 验证配置的有效性
    if (strlen(temp_config.wifi_mode) == 0 || 
        (strcmp(temp_config.wifi_mode, "AP") != 0 && strcmp(temp_config.wifi_mode, "STA") != 0)) {
        ESP_LOGE(TAG, "无效的WiFi模式: %s", temp_config.wifi_mode);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "无效的WiFi模式");
        return ESP_FAIL;
    }
    
    // 所有验证通过后，更新全局配置
    //g_config = temp_config;
    memcpy(&g_config, &temp_config,  sizeof(system_config_t));  // ✅ 安全明确
    
    ESP_LOGI(TAG, "配置解析完成，准备保存到NVS...");
    
    // 保存到 NVS
    ESP_LOGI(TAG, "正在保存配置到 NVS...");
    esp_err_t err = config_save();
    
    cJSON *response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "success", err == ESP_OK);
    
    if(err == ESP_OK) {
        ESP_LOGI(TAG, "配置已成功保存到 NVS");
        print_config_for_debug();
        cJSON_AddStringToObject(response, "message", "配置已保存，重启后生效");
    } else {
        ESP_LOGE(TAG, "NVS 保存失败: %s", esp_err_to_name(err));
        cJSON_AddStringToObject(response, "error", esp_err_to_name(err));
    }
    
    char *resp_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    
    free(resp_str);
    cJSON_Delete(response);
    
    ESP_LOGI(TAG, "配置保存请求处理完成");
    return ESP_OK;
}

// POST /api/reboot - 重启设备
static esp_err_t api_reboot_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "收到重启请求，2秒后重启设备");
    
    httpd_resp_send(req, "{\"success\":true}", 16);
    ESP_LOGI(TAG, "重启响应已发送，准备重启...");
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "正在重启设备！");
    esp_restart();
    
    return ESP_OK;
}

// GET / - 返回配置页面
static esp_err_t index_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "收到首页请求，发送配置页面 (客户端: %s)", "connected");
    
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Type", "text/html; charset=utf-8");
    httpd_resp_send(req, config_page_html, strlen(config_page_html));
    
    ESP_LOGI(TAG, "配置页面发送完成，大小: %d 字节", strlen(config_page_html));
    return ESP_OK;
}

// 启动 Web 服务器
esp_err_t web_server_start(void) {
    ESP_LOGI(TAG, "启动 Web 服务器...");
    
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.stack_size = 8192;
    config.task_priority = 5;
    
    ESP_LOGI(TAG, "服务器配置 - 端口: %d, 堆栈: %d, 优先级: %d", 
             config.server_port, config.stack_size, config.task_priority);
    
    if(httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Web 服务器启动失败！");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Web 服务器启动成功，注册 URI 处理器...");
    
    // 注册 URI 处理器
    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &index_uri);
    ESP_LOGI(TAG, "注册处理器: GET /");
    
    httpd_uri_t config_get_uri = {
        .uri = "/api/config",
        .method = HTTP_GET,
        .handler = api_get_config_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &config_get_uri);
    ESP_LOGI(TAG, "注册处理器: GET /api/config");
    
    httpd_uri_t config_post_uri = {
        .uri = "/api/config",
        .method = HTTP_POST,
        .handler = api_post_config_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &config_post_uri);
    ESP_LOGI(TAG, "注册处理器: POST /api/config");
    
    httpd_uri_t reboot_uri = {
        .uri = "/api/reboot",
        .method = HTTP_POST,
        .handler = api_reboot_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &reboot_uri);
    ESP_LOGI(TAG, "注册处理器: POST /api/reboot");
    
    ESP_LOGI(TAG, "Web 服务器已完全启动，监听端口: %d", config.server_port);
    return ESP_OK;
}
