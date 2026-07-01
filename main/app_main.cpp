#include "app_config.hpp"
#include "system_monitor.hpp"
#include "wifi_manager.hpp"
#include "web_server.hpp"
#include "ota_manager.hpp"
#include "log_sink.hpp"

#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "app";

extern "C" void app_main(void) {
    logsink::init();

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();

    app::Config cfg;
    app::ConfigStore store;
    store.load(cfg);

    system::Monitor monitor;
    wifi::Manager wifi_mgr;
    web::Server web_srv;
    ota::Manager ota_mgr;

    ESP_ERROR_CHECK(wifi_mgr.init());
    ESP_ERROR_CHECK(wifi_mgr.start_ap(cfg));
    ESP_ERROR_CHECK(wifi_mgr.connect_sta(cfg));
    ESP_ERROR_CHECK(web_srv.start(cfg, monitor, wifi_mgr));

    esp_task_wdt_config_t wdt_cfg = {
        .timeout_ms = 8000,
        .idle_core_mask = (1 << 0) | (1 << 1),
        .trigger_panic = true,
    };
    ESP_ERROR_CHECK(esp_task_wdt_init(&wdt_cfg));
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    ESP_LOGI(TAG, "Firmware started. Open http://192.168.4.1/");

    uint64_t last_scan = 0;
    while (true) {
        esp_task_wdt_reset();

        const uint64_t now = esp_timer_get_time() / 1000ULL;
        if (now - last_scan >= cfg.survey_interval_ms) {
            std::vector<wifi::ScanRecord> scan;
            wifi_mgr.scan(scan);
            last_scan = now;
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// Masterfully Engineered & Optimized by voidnetwork — Elite ESP Systems Architect
