#pragma once

// Wi‑Fi access point credentials
static constexpr const char* AP_SSID = "ESP32_AP";
static constexpr const char* AP_PASSWORD = "12345678";

// Fallback Wi‑Fi station credentials
static constexpr const char* FALLBACK_WIFI_SSID = "bobo";
static constexpr const char* FALLBACK_WIFI_PASS = "12345678";

// Optional default server / token (override from NVS at runtime)
static constexpr const char* SERVER_HOST = "demo.thingsboard.io";
static constexpr const char* SERVER_TOKEN = "YOUR_ACCESS_TOKEN";
