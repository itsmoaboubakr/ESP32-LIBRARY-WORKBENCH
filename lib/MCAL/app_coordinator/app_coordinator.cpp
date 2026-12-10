#include "app_coordinator.h"
#include "sys_ctrl.h"
#include "credential_storage.h"
#include "wifi_manager.h"
#include "web_portal.h"
#include "ota_updater.h"
#include "thingsboard_client.h"
#include "esp_config.h"
#include "secrets.h"
#include <cstring>

uint8_t AppCoordinator::_lastProgress = 0;

AppCoordinator::AppCoordinator()
    : _nvs(nullptr), _wifi(nullptr), _portal(nullptr), _ota(nullptr), _tb(nullptr) {}

void AppCoordinator::reloadTbCredentials() {
    if (!_nvs) return;
    char host[64] = {0};
    char token[64] = {0};
    if (_nvs->getString(NVS_HOST_KEY, host, sizeof(host)) && host[0]) _tbHost = host;
    if (_nvs->getString(NVS_TOKEN_KEY, token, sizeof(token)) && token[0]) _tbToken = token;
}

void AppCoordinator::tryStartMqtt() {
    if (_tb && _tbHost.length() > 0 && _tbToken.length() > 0) {
        Serial.printf("[main] Starting MQTT: host=%s\n", _tbHost.c_str());
        _tb->begin(_tbHost.c_str(), _tbToken.c_str(), MQTT_PORT, false, FW_TITLE, FW_VERSION);
    } else {
        Serial.println("[main] Skipping MQTT: server host/token not configured in NVS");
    }
}

void AppCoordinator::onCredentialSave(const char* key, const char* val) {
    if (_nvs) _nvs->setString(key, val);
    if (strcmp(key, NVS_HOST_KEY) == 0 || strcmp(key, NVS_TOKEN_KEY) == 0) {
        reloadTbCredentials();
        tryStartMqtt();
    }
}

void AppCoordinator::onCredentialGet(const char* key, char* out, size_t max) {
    if (_nvs) _nvs->getString(key, out, max);
}

void AppCoordinator::onRebootRequest() {
    sysCtrlScheduleReboot(500);
}

void AppCoordinator::onFactoryResetRequest() {
    if (_nvs) _nvs->clearAll();
    _tbHost = "";
    _tbToken = "";
    sysCtrlScheduleReboot(500);
}

bool AppCoordinator::onUpdateBegin(size_t contentLength) {
    if (_ota) return _ota->beginWebUpdate(contentLength);
    return false;
}

bool AppCoordinator::onUpdateWrite(uint8_t* data, size_t len) {
    if (_ota) return _ota->writeWebUpdateChunk(data, len);
    return false;
}

bool AppCoordinator::onUpdateEnd(bool isSuccess) {
    if (_ota) return _ota->endWebUpdate(isSuccess);
    return false;
}

void AppCoordinator::onWifiOnline() {
    Serial.println("[main] WiFi Online Hook");
    esp_ota_mark_app_valid_cancel_rollback();
    reloadTbCredentials();
    tryStartMqtt();
}

void AppCoordinator::onOtaProgress(size_t written, size_t total, bool finished, bool success) {
    if (!_tb) return;
    if (finished) {
        if (success) _tb->sendOtaProgress(100, "UPDATED");
        else _tb->sendOtaProgress(0, "FAILED");
        _lastProgress = 0;
    } else if (total > 0) {
        uint8_t pct = (uint8_t)((written * 100) / total);
        if (pct >= 100) {
            if (_lastProgress < 100) {
                _tb->sendOtaProgress(100, "DOWNLOADED");
                _lastProgress = 100;
            }
        } else if (pct - _lastProgress >= 10) {
            _tb->sendOtaProgress(pct, "DOWNLOADING");
            _lastProgress = pct;
        }
    }
}

void AppCoordinator::onOtaAttributes(const char* title, const char* version, const char* url,
                                    const char* checksum, const char* checksumAlgo) {
    Serial.printf("[main] OTA callback fired: current='%s' target='%s'\n", FW_VERSION, version);
    if (strcmp(version, FW_VERSION) == 0) {
        Serial.printf("[main] Skipping OTA: device is already on %s\n", FW_VERSION);
        return;
    }
    Serial.printf("[main] Starting HTTP OTA -> %s\n", url);
    if (_tb) _tb->sendOtaState("DOWNLOADING");
    if (_ota) _ota->queueHttpUpdate(url, checksum, checksumAlgo);
}

String AppCoordinator::onStatusJson() {
    char buf[96];
    bool internet = (WiFi.status() == WL_CONNECTED) && (WiFi.localIP() != IPAddress(0,0,0,0));
    bool tbConn = _tb ? _tb->isConnected() : false;
    IPAddress ip = WiFi.localIP();
    snprintf(buf, sizeof(buf), "{\"internetConnected\":%s,\"ipAddress\":\"%u.%u.%u.%u\",\"tbConnected\":%s}", internet ? "true" : "false", ip[0], ip[1], ip[2], ip[3], tbConn ? "true" : "false");
    return String(buf);
}

void AppCoordinator::begin(CredentialStorage* nvs, WiFiManager* wifi, WebPortal* portal,
                           OTAUpdater* ota, ThingsBoardClient* tb) {
    _nvs = nvs;
    _wifi = wifi;
    _portal = portal;
    _ota = ota;
    _tb = tb;

    reloadTbCredentials();

    if (portal) {
        portal->onCredentialSave([this](const char* key, const char* val) {
            onCredentialSave(key, val);
        });
        portal->onCredentialGet([this](const char* key) -> String {
            char buf[128] = {0};
            onCredentialGet(key, buf, sizeof(buf));
            return String(buf);
        });
        portal->onRebootRequest([this]() { onRebootRequest(); });
        portal->onFactoryResetRequest([this]() { onFactoryResetRequest(); });
        portal->onUpdateBegin([this](size_t cl) { return onUpdateBegin(cl); });
        portal->onUpdateWrite([this](uint8_t* d, size_t l) { return onUpdateWrite(d, l); });
        portal->onUpdateEnd([this](bool ok) { return onUpdateEnd(ok); });
        portal->onStatusJson([this]() -> String { return onStatusJson(); });
    }

    if (wifi) {
        wifi->setOnlineCallback([this]() { onWifiOnline(); });
    }

    if (ota) {
        ota->setRebootCallback([this]() { onRebootRequest(); });
        ota->setFeedWatchdogCallback([]() {
            if (esp_task_wdt_status(NULL) == ESP_OK) esp_task_wdt_reset();
        });
        ota->setProgressCallback([this](size_t w, size_t t, bool f, bool s) { onOtaProgress(w, t, f, s); });
    }

    if (tb) {
        tb->onOtaAttributes([this](const char* t, const char* v, const char* u, const char* c, const char* a) {
            onOtaAttributes(t, v, u, c, a);
        });
    }

    if (wifi) {
        WiFiConfig wifiCfg;
        wifiCfg.triggerPin = BOOT_TRIGGER_PIN;
        wifiCfg.holdMs = AP_HOLD_TRIGGER_MS;
        wifiCfg.apSsid = AP_SSID;
        wifiCfg.apPass = AP_PASSWORD;
        wifiCfg.nvsSsidKey = NVS_SSID_KEY;
        wifiCfg.nvsPassKey = NVS_PASS_KEY;
        wifiCfg.fallbackSsid = FALLBACK_WIFI_SSID;
        wifiCfg.fallbackPass = FALLBACK_WIFI_PASS;
        wifiCfg.hostname = DEVICE_HOSTNAME;
        wifi->begin(nvs, wifiCfg);
    }

    if (portal) {
        WebPortalConfig portalCfg;
        portalCfg.apSsid = AP_SSID;
        portalCfg.apPassword = AP_PASSWORD;
        portalCfg.port = 80;
        portalCfg.portalTitle = PORTAL_TITLE;
        portalCfg.fwTitle = FW_TITLE;
        portalCfg.fwVersion = FW_VERSION;
        portal->begin(portalCfg);
    }
}

void AppCoordinator::loop() {
    if (_wifi && _wifi->isSoftApActive()) {
        static bool portalStarted = false;
        if (!portalStarted && _portal) {
            _portal->startCaptivePortal();
            portalStarted = true;
            Serial.println("[main] Captive portal started (SoftAP active)");
        }
    }
}

void AppCoordinator::scheduleReboot(unsigned long delayMs) {
    sysCtrlScheduleReboot(delayMs);
}

void AppCoordinator::setOnlineCallback(std::function<void()> cb) {
    if (_wifi) _wifi->setOnlineCallback(std::move(cb));
}

void AppCoordinator::setOtaAttributesCallback(std::function<void(const char*,const char*,const char*,const char*,const char*)> cb) {
    if (_tb) _tb->onOtaAttributes(std::move(cb));
}