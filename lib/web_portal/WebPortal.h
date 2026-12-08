#pragma once

#include <WebServer.h>
#include <DNSServer.h>
#include <functional>

// Logging tag
namespace portal_ns { static constexpr const char* TAG = "portal"; }
#define LOG_PORTAL(fmt, ...) do { Serial.printf("[%s] " fmt "\n", portal_ns::TAG, ##__VA_ARGS__); } while(0)

class WebPortal {
public:
    WebPortal();
    ~WebPortal();

    // Start with server port and soft AP IP
    bool begin(uint16_t port = 80, uint32_t ap_ip = 0);
    void loop();

    // Callback types
    using SaveCredentialsCb = std::function<void(const char* ssid, const char* pass)>;
    using UpdateChunkCb = std::function<void(uint8_t* data, size_t len, size_t index, size_t total, bool final)>;
    using ActionCb = std::function<void()>;

    void setSaveCredentialsCallback(SaveCredentialsCb cb) { _saveCb = std::move(cb); }
    void setUpdateChunkCallback(UpdateChunkCb cb) { _updateCb = std::move(cb); }
    void setRebootCallback(ActionCb cb) { _rebootCb = std::move(cb); }

private:
    WebServer _server;
    DNSServer _dns;
    SaveCredentialsCb _saveCb;
    UpdateChunkCb _updateCb;
    ActionCb _rebootCb;

    void setupHandlers();
};
