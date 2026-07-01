# VoidNetwork ESP Firmware

A production-oriented ESP-IDF firmware for **authorized** device provisioning, Wi-Fi diagnostics, OTA updates with rollback, and a lightweight web dashboard.

## What this firmware does

- Starts an AP for local provisioning and management
- Scans nearby Wi-Fi networks and exposes the results over HTTP
- Serves a compact web dashboard
- Supports configuration persistence in NVS
- Supports OTA updates with rollback protection
- Provides runtime telemetry: heap, uptime, reset reason, chip info
- Exposes a WebSocket endpoint for live status updates

## What this firmware does not include

This project deliberately excludes wireless attack capabilities such as deauthentication, beacon flooding, rogue access points, or credential-harvesting portals.

## Build

```bash
idf.py set-target esp32
idf.py build flash monitor
```

For ESP32-S3 or ESP32-C3, set the target accordingly:

```bash
idf.py set-target esp32s3
# or
idf.py set-target esp32c3
```

## Default behavior

- AP SSID: `VoidNetwork-Diag`
- AP password: `voidnetwork123`
- Management UI: `http://192.168.4.1/`
- JSON status: `http://192.168.4.1/api/status`
- Wi-Fi scan: `http://192.168.4.1/api/scan`
- WebSocket: `ws://192.168.4.1/ws`

## Suggested production options

- Enable flash encryption
- Enable secure boot
- Store STA credentials in NVS only
- Put the AP behind a physical provisioning button
- Require a local admin token for configuration changes

## Project layout

- `main/` — application entrypoint
- `components/app_config/` — persisted configuration
- `components/system/` — telemetry and health monitoring
- `components/wifi/` — AP/STA control and scan orchestration
- `components/web/` — HTTP server, dashboard, and WebSocket endpoint
- `components/ota/` — OTA download and rollback
- `components/logging/` — logging sink helpers
