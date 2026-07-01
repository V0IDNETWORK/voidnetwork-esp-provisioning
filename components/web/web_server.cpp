#include "web_server.hpp"
#include "system_monitor.hpp"
#include "wifi_manager.hpp"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <cstring>
#include <vector>

namespace web {

static const char* TAG = "web_server";
static app::Config* g_cfg = nullptr;
static system::Monitor* g_mon = nullptr;
static wifi::Manager* g_wifi = nullptr;
static httpd_handle_t g_server = nullptr;
static std::vector<wifi::ScanRecord> g_last_scan;

static std::string url_decode(std::string s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') out.push_back(' ');
        else if (s[i] == '%' && i + 2 < s.size()) {
            unsigned int v = 0;
            std::sscanf(s.c_str() + i + 1, "%02x", &v);
            out.push_back(static_cast<char>(v));
            i += 2;
        } else out.push_back(s[i]);
    }
    return out;
}

static std::string get_query_arg(httpd_req_t* req, const char* name) {
    char buf[256];
    if (httpd_req_get_url_query_str(req, buf, sizeof(buf)) != ESP_OK) return {};
    char val[256];
    if (httpd_query_key_value(buf, name, val, sizeof(val)) != ESP_OK) return {};
    return url_decode(val);
}

esp_err_t Server::root_get(httpd_req_t* req) {
    const std::string page = html_page();
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, page.c_str(), HTTPD_RESP_USE_STRLEN);
}

esp_err_t Server::status_get(httpd_req_t* req) {
    std::string payload = "{";
    payload += "\"system\":" + g_mon->to_json() + ",";
    payload += "\"wifi\":" + g_wifi->status_json();
    payload += "}";
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, payload.c_str(), HTTPD_RESP_USE_STRLEN);
}

esp_err_t Server::scan_get(httpd_req_t* req) {
    g_wifi->scan(g_last_scan);
    const std::string payload = json_scan(g_last_scan);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, payload.c_str(), HTTPD_RESP_USE_STRLEN);
}

esp_err_t Server::config_post(httpd_req_t* req) {
    char body[512];
    int len = httpd_req_recv(req, body, sizeof(body) - 1);
    if (len <= 0) return ESP_FAIL;
    body[len] = '\0';

    auto parse = [&](const char* key) -> std::string {
        std::string needle = std::string(key) + "=";
        char* pos = std::strstr(body, needle.c_str());
        if (!pos) return {};
        pos += needle.size();
        char* end = std::strchr(pos, '&');
        return url_decode(std::string(pos, end ? end - pos : std::strlen(pos)));
    };

    if (!parse("admin_token").empty() && parse("admin_token") != g_cfg->admin_token) {
        httpd_resp_set_status(req, "403 Forbidden");
        return httpd_resp_sendstr(req, "bad token");
    }

    const std::string ap_ssid = parse("ap_ssid");
    const std::string ap_pass = parse("ap_pass");
    const std::string sta_ssid = parse("sta_ssid");
    const std::string sta_pass = parse("sta_pass");
    const std::string ota_url = parse("ota_url");
    const std::string device_name = parse("device_name");

    if (!ap_ssid.empty()) g_cfg->ap_ssid = ap_ssid;
    if (!ap_pass.empty()) g_cfg->ap_password = ap_pass;
    g_cfg->sta_ssid = sta_ssid;
    g_cfg->sta_password = sta_pass;
    g_cfg->ota_url = ota_url;
    if (!device_name.empty()) g_cfg->device_name = device_name;

    if (const auto v = parse("survey_ms"); !v.empty()) g_cfg->survey_interval_ms = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
    if (const auto v = parse("channel"); !v.empty()) g_cfg->ap_channel = static_cast<uint8_t>(std::strtoul(v.c_str(), nullptr, 10));
    if (const auto v = parse("max_clients"); !v.empty()) g_cfg->max_clients = static_cast<uint8_t>(std::strtoul(v.c_str(), nullptr, 10));

    app::ConfigStore store;
    store.save(*g_cfg);

    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, "saved");
}

esp_err_t Server::ws_handler(httpd_req_t* req) {
    if (req->method == HTTP_GET) {
        ESP_LOGI(TAG, "ws connected");
        return ESP_OK;
    }

    httpd_ws_frame_t frame{};
    frame.type = HTTPD_WS_TYPE_TEXT;
    frame.payload = nullptr;
    httpd_ws_recv_frame(req, &frame, 0);
    if (frame.len == 0) return ESP_OK;

    std::vector<uint8_t> data(frame.len + 1);
    frame.payload = data.data();
    httpd_ws_recv_frame(req, &frame, frame.len);
    data[frame.len] = 0;

    if (std::strcmp(reinterpret_cast<char*>(data.data()), "status") == 0) {
        const std::string payload = std::string("{\"status\":") + g_mon->to_json() + "}";
        httpd_ws_frame_t out{};
        out.type = HTTPD_WS_TYPE_TEXT;
        out.payload = (uint8_t*)payload.data();
        out.len = payload.size();
        return httpd_ws_send_frame(req, &out);
    }

    return ESP_OK;
}

esp_err_t Server::ws_broadcast_status(httpd_handle_t server, const std::string& payload) {
    if (!server) return ESP_FAIL;
    size_t max_sockets = CONFIG_LWIP_MAX_SOCKETS;
    for (size_t fd = 0; fd < max_sockets; ++fd) {
        const int sock = static_cast<int>(fd);
        httpd_ws_frame_t frame{};
        frame.type = HTTPD_WS_TYPE_TEXT;
        frame.payload = (uint8_t*)payload.data();
        frame.len = payload.size();
        if (httpd_ws_send_frame_async(server, sock, &frame) != ESP_OK) {
            continue;
        }
    }
    return ESP_OK;
}

std::string Server::html_page() {
    return R"HTML(
<!doctype html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>VoidNetwork Dashboard</title>
<style>
body{font-family:system-ui,Segoe UI,sans-serif;margin:24px;background:#0b0f14;color:#e8eef7}
.card{background:#121926;border:1px solid #223047;border-radius:16px;padding:16px;margin-bottom:16px}
input,button{padding:10px 12px;border-radius:10px;border:1px solid #31445f;background:#0e1622;color:#e8eef7}
button{cursor:pointer}
table{width:100%;border-collapse:collapse}
td,th{padding:8px;border-bottom:1px solid #243247;text-align:left}
small{color:#90a4bf}
</style>
</head>
<body>
<h1>VoidNetwork Dashboard</h1>
<div class="card">
  <div id="sys">Loading…</div>
  <button onclick="refresh()">Refresh</button>
  <button onclick="scan()">Scan Wi-Fi</button>
</div>
<div class="card">
  <h3>Configuration</h3>
  <form id="cfg">
    <input name="admin_token" placeholder="Admin token"><br><br>
    <input name="device_name" placeholder="Device name"><br><br>
    <input name="ap_ssid" placeholder="AP SSID"><br><br>
    <input name="ap_pass" placeholder="AP password" type="password"><br><br>
    <input name="sta_ssid" placeholder="STA SSID"><br><br>
    <input name="sta_pass" placeholder="STA password" type="password"><br><br>
    <input name="ota_url" placeholder="OTA URL"><br><br>
    <input name="channel" placeholder="Channel"><br><br>
    <input name="max_clients" placeholder="Max clients"><br><br>
    <input name="survey_ms" placeholder="Survey interval ms"><br><br>
    <button type="button" onclick="save()">Save</button>
  </form>
</div>
<div class="card">
  <h3>Wi-Fi scan</h3>
  <table id="scan"><thead><tr><th>SSID</th><th>BSSID</th><th>RSSI</th><th>CH</th><th>Secure</th></tr></thead><tbody></tbody></table>
</div>
<script>
let ws;
function connectWs(){
  ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = ()=>ws.send("status");
  ws.onmessage = ev => console.log("ws", ev.data);
  ws.onclose = ()=>setTimeout(connectWs, 1500);
}
async function refresh(){
  const r = await fetch('/api/status');
  document.getElementById('sys').textContent = JSON.stringify(await r.json(), null, 2);
}
async function scan(){
  const r = await fetch('/api/scan');
  const data = await r.json();
  const tbody = document.querySelector('#scan tbody');
  tbody.innerHTML = '';
  for (const row of data){
    const tr = document.createElement('tr');
    tr.innerHTML = `<td>${row.ssid}</td><td>${row.bssid}</td><td>${row.rssi}</td><td>${row.channel}</td><td>${row.secure}</td>`;
    tbody.appendChild(tr);
  }
}
async function save(){
  const fd = new FormData(document.getElementById('cfg'));
  await fetch('/api/config', {method:'POST', body:new URLSearchParams(fd)});
  alert('saved');
}
connectWs(); refresh();
</script>
</body>
</html>
)HTML";
}

std::string Server::json_scan(const std::vector<wifi::ScanRecord>& scan) {
    std::string out = "[";
    for (size_t i = 0; i < scan.size(); ++i) {
        const auto& s = scan[i];
        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      R"({"ssid":"%s","bssid":"%s","rssi":%d,"channel":%u,"secure":%s})",
                      s.ssid.c_str(), s.bssid.c_str(), s.rssi, s.channel, s.secure ? "true" : "false");
        out += buf;
        if (i + 1 != scan.size()) out += ",";
    }
    out += "]";
    return out;
}

esp_err_t Server::start(app::Config& cfg, system::Monitor& mon, wifi::Manager& wifi_mgr) {
    g_cfg = &cfg;
    g_mon = &mon;
    g_wifi = &wifi_mgr;

    httpd_config_t conf = HTTPD_DEFAULT_CONFIG();
    conf.server_port = 80;
    conf.ctrl_port = 32768;
    conf.max_uri_handlers = 16;
    ESP_ERROR_CHECK(httpd_start(&g_server, &conf));

    httpd_uri_t root{ .uri="/", .method=HTTP_GET, .handler=root_get, .user_ctx=nullptr };
    httpd_uri_t status{ .uri="/api/status", .method=HTTP_GET, .handler=status_get, .user_ctx=nullptr };
    httpd_uri_t scan{ .uri="/api/scan", .method=HTTP_GET, .handler=scan_get, .user_ctx=nullptr };
    httpd_uri_t config{ .uri="/api/config", .method=HTTP_POST, .handler=config_post, .user_ctx=nullptr };
    httpd_uri_t ws{ .uri="/ws", .method=HTTP_GET, .handler=ws_handler, .is_websocket=true, .user_ctx=nullptr };

    httpd_register_uri_handler(g_server, &root);
    httpd_register_uri_handler(g_server, &status);
    httpd_register_uri_handler(g_server, &scan);
    httpd_register_uri_handler(g_server, &config);
    httpd_register_uri_handler(g_server, &ws);
    return ESP_OK;
}

void Server::stop() {
    if (g_server) {
        httpd_stop(g_server);
        g_server = nullptr;
    }
}

} // namespace web
