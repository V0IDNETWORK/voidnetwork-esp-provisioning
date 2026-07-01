#pragma once
#include <cstdint>
#include <string>

namespace system {

struct Snapshot {
    uint32_t free_heap{0};
    uint32_t min_free_heap{0};
    uint64_t uptime_ms{0};
    int reset_reason{0};
    std::string chip_model;
    std::string chip_features;
};

class Monitor {
public:
    Snapshot snapshot() const;
    std::string to_json() const;
};

} // namespace system
