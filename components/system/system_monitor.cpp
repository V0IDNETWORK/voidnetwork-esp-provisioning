#include "system_monitor.hpp"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_timer.h"
#include <cstdio>

namespace system {

Snapshot Monitor::snapshot() const {
    Snapshot s;
    s.free_heap = esp_get_free_heap_size();
    s.min_free_heap = esp_get_minimum_free_heap_size();
    s.uptime_ms = static_cast<uint64_t>(esp_timer_get_time() / 1000ULL);
    s.reset_reason = static_cast<int>(esp_reset_reason());

    esp_chip_info_t info{};
    esp_chip_info(&info);

    char chip[64];
    std::snprintf(chip, sizeof(chip), "cores=%d, rev=%d, bt=%s, ble=%s, wifi=%s",
                  info.cores,
                  info.revision,
                  (info.features & CHIP_FEATURE_BT) ? "yes" : "no",
                  (info.features & CHIP_FEATURE_BLE) ? "yes" : "no",
                  (info.features & CHIP_FEATURE_WIFI_BGN) ? "yes" : "no");
    s.chip_model = chip;
    s.chip_features = chip;
    return s;
}

std::string Monitor::to_json() const {
    const Snapshot s = snapshot();
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  R"({"free_heap":%u,"min_free_heap":%u,"uptime_ms":%llu,"reset_reason":%d,"chip":"%s"})",
                  s.free_heap, s.min_free_heap,
                  static_cast<unsigned long long>(s.uptime_ms),
                  s.reset_reason, s.chip_model.c_str());
    return buf;
}

} // namespace system
