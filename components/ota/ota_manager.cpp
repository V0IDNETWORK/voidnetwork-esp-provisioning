#include "ota_manager.hpp"
#include "esp_https_ota.h"
#include "esp_log.h"

namespace ota {

static const char* TAG = "ota_manager";

esp_err_t Manager::update_from_url(const std::string& url, std::string& details) {
    if (url.empty()) {
        details = "no OTA URL configured";
        return ESP_ERR_INVALID_ARG;
    }

    esp_http_client_config_t http_cfg{};
    http_cfg.url = url.c_str();

    esp_https_ota_config_t ota_cfg{};
    ota_cfg.http_config = &http_cfg;

    details = "starting OTA";
    const esp_err_t err = esp_https_ota(&ota_cfg);
    if (err != ESP_OK) {
        details = "OTA failed";
        ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(err));
        return err;
    }

    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t state{};
    if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
    }
    details = "OTA succeeded";
    return ESP_OK;
}

} // namespace ota
