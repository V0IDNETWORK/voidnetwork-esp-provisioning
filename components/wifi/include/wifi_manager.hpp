#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "esp_err.h"

namespace app { struct Config; }

namespace wifi {

struct ScanRecord {
    std::string ssid;
    std::string bssid;
    int8_t rssi{0};
    uint8_t channel{0};
    bool secure{false};
};

class Manager {
public:
    esp_err_t init();
    esp_err_t start_ap(const app::Config& cfg);
    esp_err_t connect_sta(const app::Config& cfg);
    esp_err_t scan(std::vector<ScanRecord>& out);
    std::string status_json() const;

private:
    static void on_wifi_event(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    static std::string bssid_to_string(const uint8_t bssid[6]);
    bool ap_started_{false};
    bool sta_started_{false};
    bool sta_connected_{false};
};

} // namespace wifi
