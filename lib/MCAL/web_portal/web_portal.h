#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <functional>

// Logging tag
static constexpr const char* LOG_TAG = "portal";
#define LOG_PORTAL(fmt, ...) do { Serial.printf("[%s] " fmt "\n", LOG_TAG, ##__VA_ARGS__); } while(0)

struct WebPortalConfig {
    const char* apSsid = nullptr;
    const char* apPassword = nullptr;
    uint16_t port = 80;
    const char* portalTitle = nullptr;
    const char* fwTitle = nullptr;
    const char* fwVersion = nullptr;
};

class WebPortal {
public:
    WebPortal();
    ~WebPortal();

    void begin(const WebPortalConfig& cfg);
    void begin();
    void loop();
    void startCaptivePortal();
    void stopCaptivePortal();
    WebServer& getServer();

    void setCustomIotRoute(bool enabled) { _customIotRoute = enabled; }
    void sendHtmlPage(const String& title, const String& bodyHtml);
    void sendJson(int code, const String& body);
    String escapeHtmlAttr(const String& s);
    String subst(String html, const char* key, const char* val);

    // Branding
    String pageHeader(const String& title);
    String pageFooter();

    // Logo route
    void handleLogo();

    // Credentials
    void onCredentialSave(std::function<void(const char* key, const char* val)> cb) { _credSaveCb = std::move(cb); }
    void onCredentialGet(std::function<String(const char* key)> cb) { _credGetCb = std::move(cb); }
    String getCredential(const char* key) { return _credGetCb ? _credGetCb(key) : ""; }
    void saveCredential(const char* key, const char* val) { if (_credSaveCb) _credSaveCb(key, val); }

    // Actions
    void onRebootRequest(std::function<void()> cb) { _rebootCb = std::move(cb); }
    void onFactoryResetRequest(std::function<void()> cb) { _factoryResetCb = std::move(cb); }

    // OTA
    void onUpdateBegin(std::function<bool(size_t contentLength)> cb) { _updateBeginCb = std::move(cb); }
    void onUpdateWrite(std::function<bool(uint8_t* data, size_t len)> cb) { _updateWriteCb = std::move(cb); }
    void onUpdateEnd(std::function<bool(bool isSuccess)> cb) { _updateEndCb = std::move(cb); }

    // Status
    using StatusJsonCallback = std::function<String()>;
    void onStatusJson(StatusJsonCallback cb) { _statusJsonCb = std::move(cb); }

private:
    WebServer _server;
    DNSServer _dns;
    bool _portalActive;
    bool _updateOk;
    char _updateError[96];
    bool _customIotRoute = false;
    String _fwTitle;
    String _fwVersion;
    String _portalTitle;

    std::function<void(const char* key, const char* val)> _credSaveCb;
    std::function<String(const char* key)> _credGetCb;
    std::function<void()> _rebootCb;
    std::function<void()> _factoryResetCb;
    std::function<bool(size_t)> _updateBeginCb;
    std::function<bool(uint8_t*, size_t)> _updateWriteCb;
    std::function<bool(bool)> _updateEndCb;
    StatusJsonCallback _statusJsonCb;

    void setupHandlers();
    void handleRoot();
    void handleWifi();
    void handleServer();
    void handleDevice();
    void handleUpdatePage();
    void handleIotDefault();
    void handleApiWifi();
    void handleApiServer();
    void handleApiDevice();
    void handleApiReboot();
    void handleApiFactoryReset();
    void handleApiStatus();
    void handleUpdateComplete();
    void handleUpdateUpload();
    void handleNotFound();
    String loadPage(PGM_P tmpl);
    String loadStyledPage(PGM_P tmpl);
};
