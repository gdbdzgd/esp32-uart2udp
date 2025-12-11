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
"  console.log('Loading config...');"
"  fetch('/api/config')"
"  .then(r=>{"
"    if(!r.ok)throw new Error('HTTP '+r.status);"
"    return r.json();"
"  })"
"  .then(data=>{"
"    console.log('Config loaded:', data);"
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
"  })"
"  .catch(err=>{"
"    console.error('Load error:', err);"
"    showMessage('加载配置失败: '+err.message, false);"
"  });"
"}"

"function saveConfig(){"
"  console.log('saveConfig() called');  "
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
"    console.log('Sending config:', config);  "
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
"      console.log('Save response:', data);  "
"      showMessage(data.success?'配置已保存，重启后生效':'保存失败: '+(data.error||'未知错误'), data.success);"
"    })"
"    .catch(err=>{"
"      console.error('Save error:', err);  "
"      showMessage('网络错误: '+err.message, false);"
"    });"
"  }catch(error){"
"    console.error('JavaScript error:', error);"
"    showMessage('JavaScript 错误: '+error.message, false);"
"  }"
"}"

"function rebootDevice(){"
"  console.log('rebootDevice() called');  "
"  "
"  if(!confirm('确定要重启设备以应用新配置吗？'))return;"
"  "
"  saveConfig();"
"  "
"  setTimeout(()=>{"
"    console.log('Sending reboot command...');  "
"    fetch('/api/reboot',{method:'POST'})"
"    .then(()=>{"
"      showMessage('设备正在重启，请稍候...',true);"
"      setTimeout(()=>location.reload(),5000);"
"    })"
"    .catch(err=>{"
"      console.error('Reboot error:', err);"
"      showMessage('重启失败: '+err.message, false);"
"    });"
"  },500);"
"}"

"window.onload=function(){"
"  console.log('Page loaded, initializing...');"
"  loadConfig();"
"}"

"</script>"
"</body></html>";

// GET /api/config - 获取配置
static esp_err_t api_get_config_handler(httpd_req_t *req) {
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
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Content-Type", "application/json; charset=utf-8");
    httpd_resp_send(req, json_str, strlen(json_str));
    
    free(json_str);
    cJSON_Delete(root);
    return ESP_OK;
}

// POST /api/config - 保存配置
static esp_err_t api_post_config_handler(httpd_req_t *req) {
    char buf[2048];
    int ret = httpd_req_recv(req, buf, MIN(req->content_len, sizeof(buf)-1));
    if(ret < 0) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "接收数据失败");
        return ESP_FAIL;
    }
    buf[ret] = '\0';
    
    cJSON *root = cJSON_Parse(buf);
    if(!root) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "无效的 JSON");
        return ESP_FAIL;
    }
    
    // 解析并更新配置
    // WiFi
    strcpy(g_config.wifi_mode, cJSON_GetObjectItem(root, "wifi_mode")->valuestring);
    strcpy(g_config.wifi_ssid, cJSON_GetObjectItem(root, "wifi_ssid")->valuestring);
    strcpy(g_config.wifi_password, cJSON_GetObjectItem(root, "wifi_password")->valuestring);
    strcpy(g_config.ap_ssid, cJSON_GetObjectItem(root, "ap_ssid")->valuestring);
    strcpy(g_config.ap_password, cJSON_GetObjectItem(root, "ap_password")->valuestring);
    
    // UART1
    g_config.uart1_enabled = cJSON_GetObjectItem(root, "uart1_enabled")->valueint;
    g_config.uart1_rx_enabled = cJSON_GetObjectItem(root, "uart1_rx_enabled")->valueint;
    g_config.uart1_tx_enabled = cJSON_GetObjectItem(root, "uart1_tx_enabled")->valueint;
    g_config.uart1_baud_rate = cJSON_GetObjectItem(root, "uart1_baud_rate")->valueint;
    g_config.uart1_tx_gpio = cJSON_GetObjectItem(root, "uart1_tx_gpio")->valueint;
    g_config.uart1_rx_gpio = cJSON_GetObjectItem(root, "uart1_rx_gpio")->valueint;
    g_config.uart1_udp_send_port = cJSON_GetObjectItem(root, "uart1_udp_send_port")->valueint;
    g_config.uart1_udp_listen_port = cJSON_GetObjectItem(root, "uart1_udp_listen_port")->valueint;
    
    // UART2
    g_config.uart2_enabled = cJSON_GetObjectItem(root, "uart2_enabled")->valueint;
    // ... 类似解析
    
    strcpy(g_config.udp_target_ip, cJSON_GetObjectItem(root, "udp_target_ip")->valuestring);
    strcpy(g_config.mdns_hostname, cJSON_GetObjectItem(root, "mdns_hostname")->valuestring);
    
    
    // 保存到 NVS
    esp_err_t err = config_save();
    
    cJSON_Delete(root);
    
    cJSON *response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "success", err == ESP_OK);
    if(err != ESP_OK) {
        cJSON_AddStringToObject(response, "error", esp_err_to_name(err));
    }
    
    char *resp_str = cJSON_Print(response);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    
    free(resp_str);
    cJSON_Delete(response);
    return ESP_OK;
}

// POST /api/reboot - 重启设备
static esp_err_t api_reboot_handler(httpd_req_t *req) {
    httpd_resp_send(req, "{\"success\":true}", 16);
    ESP_LOGI(TAG, "Rebooting in 2 seconds...");
    vTaskDelay(pdMS_TO_TICKS(2000));
    esp_restart();
    return ESP_OK;
}

// GET / - 返回配置页面
static esp_err_t index_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Type", "text/html; charset=utf-8");
    httpd_resp_send(req, config_page_html, strlen(config_page_html));
    return ESP_OK;
}

// 启动 Web 服务器
esp_err_t web_server_start(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.stack_size = 8192;
    config.task_priority = 5;
    
    if(httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP Server start failed");
        return ESP_FAIL;
    }
    
    // 注册 URI 处理器
    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &index_uri);
    
    httpd_uri_t config_get_uri = {
        .uri = "/api/config",
        .method = HTTP_GET,
        .handler = api_get_config_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &config_get_uri);
    
    httpd_uri_t config_post_uri = {
        .uri = "/api/config",
        .method = HTTP_POST,
        .handler = api_post_config_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &config_post_uri);
    
    httpd_uri_t reboot_uri = {
        .uri = "/api/reboot",
        .method = HTTP_POST,
        .handler = api_reboot_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &reboot_uri);
    
    ESP_LOGI(TAG, "Web server started on port %d", config.server_port);
    return ESP_OK;
}
