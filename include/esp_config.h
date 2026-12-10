#pragma once

#include <Arduino.h>

// Non-secret firmware metadata
static constexpr const char* FW_TITLE = "ESP32-Library-Workbench";
static constexpr const char* FW_VERSION = "1.0.0";
static constexpr const char* PORTAL_TITLE = "ESP32 | Portal";
static constexpr const char* DEVICE_HOSTNAME = "IIOT";

// Pin definitions
static constexpr uint8_t BOOT_TRIGGER_PIN = 0;

// NVS key names (<= 15 chars)
static constexpr const char* NVS_SSID_KEY = "wifi_ssid";
static constexpr const char* NVS_PASS_KEY = "wifi_pass";
static constexpr const char* NVS_HOST_KEY = "srv_host";
static constexpr const char* NVS_USER_KEY = "srv_user";
static constexpr const char* NVS_PASS2_KEY = "srv_pass";
static constexpr const char* NVS_TOKEN_KEY = "tb_token";
static constexpr const char* NVS_DEV_ID_KEY = "tb_dev_id";
static constexpr const char* NVS_IOT_ENABLED_KEY = "iot_en";
static constexpr const char* NVS_IOT_INTERVAL_KEY = "iot_int";

// Timing / network parameters (ms unless noted)
static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;
static constexpr uint32_t INTERNET_CHECK_INTERVAL_MS = 60000;
static constexpr uint32_t AP_HOLD_TRIGGER_MS = 500;
static constexpr uint16_t MQTT_PORT = 1883;
