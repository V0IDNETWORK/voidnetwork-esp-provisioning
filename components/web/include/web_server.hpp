#pragma once
#include <string>
#include <vector>
#include "esp_err.h"
#include "app_config.hpp"

namespace system { class Monitor; }
namespace wifi { class Manager; struct ScanRecord; }
struct httpd_handle_s;
using httpd_handle_t = httpd_handle_s*;

namespace web {

class Server {
public:
    esp_err_t start(app::Config& cfg, system::Monitor& mon, wifi::Manager& wifi_mgr);
    void stop();

private:
    static esp_err_t root_get(httpd_req_t* req);
    static esp_err_t status_get(httpd_req_t* req);
    static esp_err_t scan_get(httpd_req_t* req);
    static esp_err_t config_post(httpd_req_t* req);
    static esp_err_t ws_handler(httpd_req_t* req);
    static esp_err_t ws_broadcast_status(httpd_handle_t server, const std::string& payload);

    static std::string html_page();
    static std::string json_scan(const std::vector<wifi::ScanRecord>& scan);
};

} // namespace web
