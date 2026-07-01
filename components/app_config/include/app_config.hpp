#pragma once
#include <string>
#include <cstdint>

namespace app {

struct Config {
    std::string device_name{"VoidNetwork"};
    std::string ap_ssid{"VoidNetwork-Diag"};
    std::string ap_password{"voidnetwork123"};
    std::string sta_ssid{};
    std::string sta_password{};
    std::string ota_url{};
    std::string admin_token{"change-me"};
    uint8_t ap_channel{1};
    uint8_t max_clients{4};
    uint32_t survey_interval_ms{15000};
};

class ConfigStore {
public:
    bool load(Config& cfg);
    bool save(const Config& cfg);
};

} // namespace app
