#include "wifi_manager.hpp"
#include "app_config.hpp"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"
#include <cstdio>
#include <cstring>

namespace wifi {

static const char* TAG = "wifi_manager";

void Manager::on_wifi_event(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    auto* self = static_cast<Manager*>(arg);
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_START) {
        self->ap_started_ = true;
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STOP) {
        self->ap_started_ = false;
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        self->sta_started_ = true;
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        self->sta_connected_ = false;
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        self->sta_connected_ = true;
    }
}

esp_err_t Manager::init() {
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &Manager::on_wifi_event, this, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &Manager::on_wifi_event, this, nullptr));
    return ESP_OK;
}

esp_err_t Manager::start_ap(const app::Config& cfg) {
    wifi_config_t ap_config{};
    std::snprintf(reinterpret_cast<char*>(ap_config.ap.ssid), sizeof(ap_config.ap.ssid), "%s", cfg.ap_ssid.c_str());
    std::snprintf(reinterpret_cast<char*>(ap_config.ap.password), sizeof(ap_config.ap.password), "%s", cfg.ap_password.c_str());
    ap_config.ap.ssid_len = static_cast<uint8_t>(cfg.ap_ssid.size());
    ap_config.ap.channel = cfg.ap_channel;
    ap_config.ap.authmode = cfg.ap_password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    ap_config.ap.max_connection = cfg.max_clients;
    ap_config.ap.beacon_interval = 100;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    return ESP_OK;
}

esp_err_t Manager::connect_sta(const app::Config& cfg) {
    if (cfg.sta_ssid.empty()) return ESP_OK;
    wifi_config_t sta_config{};
    std::snprintf(reinterpret_cast<char*>(sta_config.sta.ssid), sizeof(sta_config.sta.ssid), "%s", cfg.sta_ssid.c_str());
    std::snprintf(reinterpret_cast<char*>(sta_config.sta.password), sizeof(sta_config.sta.password), "%s", cfg.sta_password.c_str());
    sta_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    sta_config.sta.pmf_cfg.capable = true;
    sta_config.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));
    ESP_ERROR_CHECK(esp_wifi_connect());
    return ESP_OK;
}

std::string Manager::bssid_to_string(const uint8_t bssid[6]) {
    char out[18];
    std::snprintf(out, sizeof(out), "%02X:%02X:%02X:%02X:%02X:%02X",
                  bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
    return out;
}

esp_err_t Manager::scan(std::vector<ScanRecord>& out) {
    wifi_scan_config_t scan_cfg{};
    scan_cfg.show_hidden = true;
    scan_cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_cfg, true));

    uint16_t ap_num = 16;
    std::vector<wifi_ap_record_t> records(ap_num);
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_num, records.data()));

    out.clear();
    out.reserve(ap_num);
    for (uint16_t i = 0; i < ap_num; ++i) {
        ScanRecord r;
        r.ssid = reinterpret_cast<char*>(records[i].ssid);
        r.bssid = bssid_to_string(records[i].bssid);
        r.rssi = records[i].rssi;
        r.channel = records[i].primary;
        r.secure = records[i].authmode != WIFI_AUTH_OPEN;
        out.emplace_back(std::move(r));
    }
    ESP_LOGI(TAG, "scan found %u APs", static_cast<unsigned>(out.size()));
    return ESP_OK;
}

std::string Manager::status_json() const {
    char buf[192];
    std::snprintf(buf, sizeof(buf),
                  R"({"ap_started":%s,"sta_started":%s,"sta_connected":%s})",
                  ap_started_ ? "true" : "false",
                  sta_started_ ? "true" : "false",
                  sta_connected_ ? "true" : "false");
    return buf;
}

} // namespace wifi
