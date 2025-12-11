set(srcs "main.c" 
         "udp_listener.c" 
         "udp_client.c" 
         "uart.c"
 	 "config.c"
 	 "web_server.c")

idf_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "."
	REQUIRES nvs_flash mdns esp_http_server cjson driver esp_wifi
	)
