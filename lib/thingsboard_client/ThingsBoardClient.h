#pragma once

#include <PubSubClient.h>
#include <WiFiClient.h>
#include <functional>

// Logging tag
namespace tb_ns { static constexpr const char* TAG = "tb"; }
#define LOG_TB(fmt, ...) do { Serial.printf("[%s] " fmt "\n", tb_ns::TAG, ##__VA_ARGS__); } while(0)

class ThingsBoardClient {
public:
    ThingsBoardClient();
    ~ThingsBoardClient();

    // Begin with server host and token
    bool begin(const char* host, const char* token, uint16_t port = 1883);
    void loop();

    // Telemetry publish helper
    bool publishTelemetry(const char* key, const char* value);
    bool publishTelemetry(const char* key, float value);

    // OTA attributes callback
    using OtaCallback = std::function<void(const char* title, const char* version, const char* url)>;
    void setOtaCallback(OtaCallback cb) { _otaCb = std::move(cb); }

private:
    WiFiClient _wifiClient;
    PubSubClient _mqtt;
    const char* _host;
    const char* _token;
    uint16_t _port;
    OtaCallback _otaCb;
    unsigned long _lastReconnectMs;

    void reconnect();
    void onMqttMessage(char* topic, uint8_t* payload, unsigned int length);
};
