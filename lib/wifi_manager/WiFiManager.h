#pragma once

#include <WiFi.h>

// Logging tag
namespace wifi_ns { static constexpr const char* TAG = "wifi"; }
#define LOG_WIFI(fmt, ...) do { Serial.printf("[%s] " fmt "\n", wifi_ns::TAG, ##__VA_ARGS__); } while(0)

enum class WiFiState {
    TRY_USER_WIFI,
    WAIT_CONNECT,
    TRY_FALLBACK,
    RETRY_WAIT,
    ONLINE,
    PORTAL_ACTIVE
};

class WiFiManager {
public:
    WiFiManager();
    ~WiFiManager();
    // Begin with credentials (ssid/pass) and fallback AP SSID/password
    bool begin(const char* ssid, const char* pass,
               const char* ap_ssid = "ESP32_AP", const char* ap_pass = "12345678");
    void loop();
    // Callback when Wi‑Fi becomes online
    void setOnlineCallback(std::function<void()> cb) { _onlineCb = std::move(cb); }
private:
    WiFiState _state;
    unsigned long _stateStartMs;
    const char* _ssid;
    const char* _pass;
    const char* _ap_ssid;
    const char* _ap_pass;
    std::function<void()> _onlineCb;
    void transition(WiFiState next);
};
