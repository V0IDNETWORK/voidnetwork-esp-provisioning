#pragma once
#include <string>
#include "esp_err.h"

namespace ota {

class Manager {
public:
    esp_err_t update_from_url(const std::string& url, std::string& details);
};

} // namespace ota
