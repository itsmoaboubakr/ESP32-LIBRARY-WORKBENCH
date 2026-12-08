#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Firmware information
struct FirmwareInfo {
    static constexpr const char* VERSION = "0.1.0";
    static constexpr const char* BUILD_DATE = __DATE__;
};

// Wi‑Fi credentials (max 15‑char NVS keys)
struct WiFiCredentials {
    static constexpr const char* SSID_KEY = "wifi_ssid";      // NVS key
    static constexpr const char* PASS_KEY = "wifi_pass";      // NVS key
    // runtime values – filled from NVS at startup
    char ssid[33] = {0};
    char pass[65] = {0};
};

// Server configuration (ThingsBoard, OTA, etc.)
struct ServerConfig {
    static constexpr const char* HOST_KEY = "srv_host";
    static constexpr const char* USER_KEY = "srv_user";
    static constexpr const char* PASS_KEY = "srv_pass";
    static constexpr const char* TOKEN_KEY = "tb_token";
    static constexpr const char* DEV_ID_KEY = "tb_dev_id";
    char host[64] = {0};
    char user[33] = {0};
    char pass[33] = {0};
    char token[128] = {0};
    char dev_id[33] = {0};
};

// Pin definitions (example, user can edit)
struct PinDefinitions {
    static constexpr uint8_t LED_PIN = 2; // built‑in LED
    // add more pins as needed
};

// Timing parameters (ms)
struct TimingParams {
    static constexpr uint32_t WIFI_RETRY_MS = 5000;
    static constexpr uint32_t OTA_CHECK_MS = 60000;
    // add more timings as needed
};

// Aggregate configuration passed to drivers
struct Config {
    FirmwareInfo firmware;
    WiFiCredentials wifi;
    ServerConfig server;
    PinDefinitions pins;
    TimingParams timing;
};

#endif // CONFIG_H
