#include "WiFiManager.h"

#define LOG LOG_WIFI

WiFiManager::WiFiManager() : _state(WiFiState::TRY_USER_WIFI), _stateStartMs(0),
                             _ssid(nullptr), _pass(nullptr), _ap_ssid(nullptr), _ap_pass(nullptr) {}

WiFiManager::~WiFiManager() {}

bool WiFiManager::begin(const char* ssid, const char* pass, const char* ap_ssid, const char* ap_pass) {
    _ssid = ssid;
    _pass = pass;
    _ap_ssid = ap_ssid;
    _ap_pass = ap_pass;
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    transition(WiFiState::TRY_USER_WIFI);
    return true;
}

void WiFiManager::loop() {
    switch (_state) {
        case WiFiState::TRY_USER_WIFI:
            if (_ssid && strlen(_ssid) > 0) {
                LOG("Connecting to SSID: %s", _ssid);
                WiFi.begin(_ssid, _pass);
                transition(WiFiState::WAIT_CONNECT);
            } else {
                transition(WiFiState::TRY_FALLBACK);
            }
            break;
        case WiFiState::WAIT_CONNECT:
            if (WiFi.status() == WL_CONNECTED) {
                LOG("Wi-Fi connected. IP: %s", WiFi.localIP().toString().c_str());
                transition(WiFiState::ONLINE);
                if (_onlineCb) _onlineCb();
            } else if (millis() - _stateStartMs > 10000) {
                LOG("Connect timeout");
                transition(WiFiState::TRY_FALLBACK);
            }
            break;
        case WiFiState::TRY_FALLBACK:
            LOG("Starting SoftAP: %s", _ap_ssid);
            WiFi.softAP(_ap_ssid, _ap_pass);
            transition(WiFiState::PORTAL_ACTIVE);
            break;
        case WiFiState::PORTAL_ACTIVE:
            // Check periodically if user Wi-Fi should be retried?
            // Simplified: portal stays active until reset or explicit retry triggered
            break;
        case WiFiState::ONLINE:
            if (WiFi.status() != WL_CONNECTED) {
                LOG("Lost Wi-Fi");
                transition(WiFiState::RETRY_WAIT);
            }
            break;
        case WiFiState::RETRY_WAIT:
            if (millis() - _stateStartMs > 5000) {
                transition(WiFiState::TRY_USER_WIFI);
            }
            break;
    }
}

void WiFiManager::transition(WiFiState next) {
    _state = next;
    _stateStartMs = millis();
}
