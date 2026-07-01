idf_component_register(SRCS "app_main.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES app_config system wifi web ota logging nvs_flash esp_wifi esp_event esp_netif esp_http_server esp_https_ota app_update)
