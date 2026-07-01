#include "app_config.hpp"
#include "nvs_flash.h"
#include "nvs.h"

namespace app {

static constexpr const char* kNamespace = "voidnet";
static constexpr const char* kKeyDevice  = "device";
static constexpr const char* kKeyApSsid   = "ap_ssid";
static constexpr const char* kKeyApPass   = "ap_pass";
static constexpr const char* kKeyStaSsid  = "sta_ssid";
static constexpr const char* kKeyStaPass  = "sta_pass";
static constexpr const char* kKeyOtaUrl   = "ota_url";
static constexpr const char* kKeyAdminTok = "admin_tok";
static constexpr const char* kKeyChannel  = "channel";
static constexpr const char* kKeyClients  = "clients";
static constexpr const char* kKeySurvey   = "survey";

static bool get_str(nvs_handle_t h, const char* key, std::string& out) {
    size_t len = 0;
    esp_err_t err = nvs_get_str(h, key, nullptr, &len);
    if (err != ESP_OK || len == 0) return false;
    std::string tmp(len, '\0');
    err = nvs_get_str(h, key, tmp.data(), &len);
    if (err != ESP_OK) return false;
    if (!tmp.empty() && tmp.back() == '\0') tmp.pop_back();
    out = std::move(tmp);
    return true;
}

static void set_str(nvs_handle_t h, const char* key, const std::string& v) {
    if (!v.empty()) {
        nvs_set_str(h, key, v.c_str());
    }
}

bool ConfigStore::load(Config& cfg) {
    nvs_handle_t h{};
    if (nvs_open(kNamespace, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }

    get_str(h, kKeyDevice, cfg.device_name);
    get_str(h, kKeyApSsid, cfg.ap_ssid);
    get_str(h, kKeyApPass, cfg.ap_password);
    get_str(h, kKeyStaSsid, cfg.sta_ssid);
    get_str(h, kKeyStaPass, cfg.sta_password);
    get_str(h, kKeyOtaUrl, cfg.ota_url);
    get_str(h, kKeyAdminTok, cfg.admin_token);

    uint8_t u8 = 0;
    uint32_t u32 = 0;
    if (nvs_get_u8(h, kKeyChannel, &u8) == ESP_OK && u8 >= 1 && u8 <= 13) cfg.ap_channel = u8;
    if (nvs_get_u8(h, kKeyClients, &u8) == ESP_OK && u8 >= 1 && u8 <= 10) cfg.max_clients = u8;
    if (nvs_get_u32(h, kKeySurvey, &u32) == ESP_OK && u32 >= 1000) cfg.survey_interval_ms = u32;

    nvs_close(h);
    return true;
}

bool ConfigStore::save(const Config& cfg) {
    nvs_handle_t h{};
    if (nvs_open(kNamespace, NVS_READWRITE, &h) != ESP_OK) {
        return false;
    }

    nvs_set_str(h, kKeyDevice, cfg.device_name.c_str());
    nvs_set_str(h, kKeyApSsid, cfg.ap_ssid.c_str());
    nvs_set_str(h, kKeyApPass, cfg.ap_password.c_str());
    nvs_set_str(h, kKeyStaSsid, cfg.sta_ssid.c_str());
    nvs_set_str(h, kKeyStaPass, cfg.sta_password.c_str());
    nvs_set_str(h, kKeyOtaUrl, cfg.ota_url.c_str());
    nvs_set_str(h, kKeyAdminTok, cfg.admin_token.c_str());
    nvs_set_u8(h, kKeyChannel, cfg.ap_channel);
    nvs_set_u8(h, kKeyClients, cfg.max_clients);
    nvs_set_u32(h, kKeySurvey, cfg.survey_interval_ms);

    esp_err_t err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

} // namespace app
