#include "wifi_manager.h"
#include "credential_storage.h"
#include "esp_config.h"
#include "secrets.h"

#include <cstring>

#define LOG LOG_WIFI

WiFiManager::WiFiManager()
    : _storage(nullptr),
      _state(WiFiState::TRY_USER_WIFI),
      _stateStartMs(0),
      _retryAttempt(0),
      _apInactivityStartMs(0),
      _softApActive(false),
      _softApLockedUntilReboot(false),
      _bootHoldStartMs(0),
      _bootHeldLogged(false) {}

WiFiManager::~WiFiManager() {}

bool WiFiManager::begin(CredentialStorage* storage, const WiFiConfig& cfg) {
    _storage = storage;
    _cfg = cfg;
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    if (_cfg.hostname) {
        WiFi.setHostname(_cfg.hostname);
    }
    pinMode(_cfg.triggerPin, INPUT_PULLUP);
    transition(WiFiState::TRY_USER_WIFI);
    return true;
}

void WiFiManager::loop() {
    checkBootHold();

    switch (_state) {
        case WiFiState::TRY_USER_WIFI: {
            char ssid[33] = {0};
            char pass[65] = {0};
            bool haveUserCreds = _storage &&
                                 _storage->getString(_cfg.nvsSsidKey, ssid, sizeof(ssid)) &&
                                 _storage->getString(_cfg.nvsPassKey, pass, sizeof(pass)) &&
                                 ssid[0] != '\0';
            if (haveUserCreds) {
                LOG("Connecting to user SSID: %s", ssid);
                WiFi.begin(ssid, pass);
                transition(WiFiState::WAIT_USER_WIFI);
            } else {
                LOG("No user Wi-Fi credentials in NVS, trying fallback");
                transition(WiFiState::TRY_FALLBACK_WIFI);
            }
            break;
        }
        case WiFiState::WAIT_USER_WIFI:
            if (WiFi.status() == WL_CONNECTED && checkInternet()) {
                LOG("User Wi-Fi connected with internet");
                transition(WiFiState::ONLINE);
                if (_onlineCb) _onlineCb();
            } else if (millis() - _stateStartMs > 15000) {
                LOG("User Wi-Fi timeout, trying fallback");
                transition(WiFiState::TRY_FALLBACK_WIFI);
            }
            break;
        case WiFiState::TRY_FALLBACK_WIFI:
            if (_cfg.fallbackSsid && _cfg.fallbackSsid[0] != '\0') {
                LOG("Connecting to fallback SSID: %s", _cfg.fallbackSsid);
                WiFi.begin(_cfg.fallbackSsid, _cfg.fallbackPass ? _cfg.fallbackPass : "");
                transition(WiFiState::WAIT_FALLBACK_WIFI);
            } else {
                LOG("No fallback SSID configured, waiting to retry");
                transition(WiFiState::RETRY_WAIT);
            }
            break;
        case WiFiState::WAIT_FALLBACK_WIFI:
            if (WiFi.status() == WL_CONNECTED && checkInternet()) {
                LOG("Fallback Wi-Fi connected with internet");
                transition(WiFiState::ONLINE);
                if (_onlineCb) _onlineCb();
            } else if (millis() - _stateStartMs > 15000) {
                LOG("Fallback Wi-Fi timeout, retrying cycle");
                transition(WiFiState::RETRY_WAIT);
            }
            break;
        case WiFiState::RETRY_WAIT: {
            uint32_t backoff = 5000;
            if (_retryAttempt == 1) backoff = 10000;
            else if (_retryAttempt == 2) backoff = 20000;
            else if (_retryAttempt >= 3) backoff = 60000;
            if (millis() - _stateStartMs > backoff) {
                LOG("Retrying Wi-Fi connection cycle");
                _retryAttempt++;
                if (_retryAttempt > 3) _retryAttempt = 3;
                transition(WiFiState::TRY_USER_WIFI);
            }
            break;
        }
        case WiFiState::ONLINE:
            _retryAttempt = 0;
            if (WiFi.status() != WL_CONNECTED || !checkInternet()) {
                LOG("Connection lost, resuming search");
                WiFi.disconnect(true);
                transition(WiFiState::TRY_USER_WIFI);
            }
            break;
    }

    // SoftAP 10-minute inactivity auto-shutdown
    if (_softApActive && WiFi.softAPgetStationNum() == 0) {
        if (_apInactivityStartMs == 0) {
            _apInactivityStartMs = millis();
        } else if (millis() - _apInactivityStartMs > 600000) {
            LOG("SoftAP inactivity timeout, returning to STA mode");
            WiFi.softAPdisconnect(true);
            _softApActive = false;
            _apInactivityStartMs = 0;
            WiFi.mode(WIFI_STA);
        }
    } else {
        _apInactivityStartMs = 0;
    }
}

void WiFiManager::transition(WiFiState next) {
    _state = next;
    _stateStartMs = millis();
}

bool WiFiManager::checkInternet() {
    // Best-effort internet check: WiFi.status() connected + local IP assigned.
    // A real HTTP probe would block; keep it non-blocking per architecture rules.
    return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

void WiFiManager::startSoftAp() {
    if (_softApActive) return;
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(_cfg.apSsid ? _cfg.apSsid : "ESP32_AP",
                _cfg.apPass ? _cfg.apPass : "12345678");
    _softApActive = true;
    LOG("SoftAP enabled (SSID=%s)", _cfg.apSsid ? _cfg.apSsid : "ESP32_AP");
}

void WiFiManager::checkBootHold() {
    if (_softApLockedUntilReboot) return;

    bool held = digitalRead(_cfg.triggerPin) == LOW;
    if (held) {
        if (_bootHoldStartMs == 0) {
            _bootHoldStartMs = millis();
            _bootHeldLogged = false;
        } else if (!_bootHeldLogged && millis() - _bootHoldStartMs >= _cfg.holdMs / 2) {
            LOG("BOOT held %ums (%.0fs to trigger)",
                (unsigned int)(millis() - _bootHoldStartMs),
                _cfg.holdMs / 1000.0);
            _bootHeldLogged = true;
        }
        if (millis() - _bootHoldStartMs >= _cfg.holdMs) {
            startSoftAp();
            _softApLockedUntilReboot = true;
            LOG("BOOT held %lums -> SoftAP enabled until reboot", _cfg.holdMs);
        }
    } else {
        _bootHoldStartMs = 0;
        _bootHeldLogged = false;
    }
}


bool WiFiManager::begin(CredentialStorage* storage) {
    WiFiConfig cfg;
    cfg.triggerPin = BOOT_TRIGGER_PIN;
    cfg.holdMs = AP_HOLD_TRIGGER_MS;
    cfg.apSsid = AP_SSID;
    cfg.apPass = AP_PASSWORD;
    cfg.nvsSsidKey = NVS_SSID_KEY;
    cfg.nvsPassKey = NVS_PASS_KEY;
    cfg.fallbackSsid = FALLBACK_WIFI_SSID;
    cfg.fallbackPass = FALLBACK_WIFI_PASS;
    cfg.hostname = DEVICE_HOSTNAME;
    return begin(storage, cfg);
}
