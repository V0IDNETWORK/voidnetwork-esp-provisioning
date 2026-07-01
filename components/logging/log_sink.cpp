#include "log_sink.hpp"
#include "esp_log.h"
namespace logsink {
void init() {
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("wifi", ESP_LOG_WARN);
}
}
