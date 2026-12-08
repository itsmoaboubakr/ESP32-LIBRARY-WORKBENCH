#ifndef CONFIG_EXAMPLE_H
#define CONFIG_EXAMPLE_H

// This file mirrors config.h and serves as a template for version control.
// Edit config.h with your actual values; keep this example unchanged.

#include <Arduino.h>

struct FirmwareInfo {
    static constexpr const char* VERSION = "0.1.0";
    static constexpr const char* BUILD_DATE = __DATE__;
};

struct WiFiCredentials {
    static constexpr const char* SSID_KEY = "wifi_ssid";
    static constexpr const char* PASS_KEY = "wifi_pass";
    char ssid[33] = {0};
    char pass[65] = {0};
};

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

struct PinDefinitions {
    static constexpr uint8_t LED_PIN = 2;
};

struct TimingParams {
    static constexpr uint32_t WIFI_RETRY_MS = 5000;
    static constexpr uint32_t OTA_CHECK_MS = 60000;
};

struct Config {
    FirmwareInfo firmware;
    WiFiCredentials wifi;
    ServerConfig server;
    PinDefinitions pins;
    TimingParams timing;
};

#endif // CONFIG_EXAMPLE_H
