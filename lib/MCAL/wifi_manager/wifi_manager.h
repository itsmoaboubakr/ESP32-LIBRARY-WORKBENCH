#pragma once

#include <WiFi.h>
#include <functional>

class CredentialStorage;

// Logging tag
namespace wifi_ns { static constexpr const char* TAG = "wifi"; }
#define LOG_WIFI(fmt, ...) do { Serial.printf("[%s] " fmt "\n", wifi_ns::TAG, ##__VA_ARGS__); } while(0)

enum class WiFiState {
    TRY_USER_WIFI,
    WAIT_USER_WIFI,
    TRY_FALLBACK_WIFI,
    WAIT_FALLBACK_WIFI,
    RETRY_WAIT,
    ONLINE
};

struct WiFiConfig {
    uint8_t triggerPin = 0;          // GPIO to monitor for BOOT hold (INPUT_PULLUP)
    uint32_t holdMs = 3000;          // continuous hold ms to enable SoftAP
    const char* apSsid = nullptr;    // SoftAP SSID when enabled via BOOT hold
    const char* apPass = nullptr;    // SoftAP password when enabled via BOOT hold
    const char* nvsSsidKey = "wifi_ssid";
    const char* nvsPassKey = "wifi_pass";
    const char* fallbackSsid = nullptr;
    const char* fallbackPass = nullptr;
    const char* hostname = nullptr;
};

class WiFiManager {
public:
    WiFiManager();
    ~WiFiManager();

    // storage is used to read user Wi‑Fi credentials from NVS in TRY_USER_WIFI.
    bool begin(CredentialStorage* storage, const WiFiConfig& cfg);
    bool begin(CredentialStorage* storage);
    void loop();

    // Callback when Wi‑Fi becomes online (internet verified)
    void setOnlineCallback(std::function<void()> cb) { _onlineCb = std::move(cb); }

    // SoftAP state (for WebPortal / main.cpp)
    bool isSoftApActive() const { return _softApActive; }
    int8_t getRssi() const { return (_state == WiFiState::ONLINE) ? WiFi.RSSI() : 0; }

private:
    CredentialStorage* _storage;
    WiFiConfig _cfg;

    WiFiState _state;
    unsigned long _stateStartMs;
    std::function<void()> _onlineCb;
    uint8_t _retryAttempt;
    unsigned long _apInactivityStartMs;

    // SoftAP + BOOT hold
    bool _softApActive;
    bool _softApLockedUntilReboot;
    unsigned long _bootHoldStartMs;
    bool _bootHeldLogged;

    void transition(WiFiState next);
    bool checkInternet();
    void startSoftAp();
    void checkBootHold();
};
