#pragma once

#include <PubSubClient.h>
#include <WiFiClient.h>
#include <functional>
#include "credential_storage.h"

// Logging tag
namespace tb_ns { static constexpr const char* TAG = "mqtt"; }
#define LOG_TB(fmt, ...) do { Serial.printf("[%s] " fmt "\n", tb_ns::TAG, ##__VA_ARGS__); } while(0)

class ThingsBoardClient {
public:
    ThingsBoardClient();
    ~ThingsBoardClient();

    // Begin with server host and token
    bool begin(const char* host, const char* token, uint16_t port = 1883, bool useHttps = false, const char* fwTitle = nullptr, const char* fwVersion = nullptr);
    bool begin(CredentialStorage* storage);
    void loop();

    // Connection state
    bool isConnected() { return _mqtt.connected(); }

    // Telemetry publish helper
    bool publishTelemetry(const char* key, const char* value);
    bool publishTelemetry(const char* key, float value);
    bool publishTelemetryJson(const char* jsonPayload);

    // Client attributes
    bool publishClientAttribute(const char* key, const char* value);
    bool publishClientAttributesJson(const char* jsonPayload);

    // OTA state reporting
    bool sendOtaState(const char* state);
    bool sendOtaProgress(uint8_t percent, const char* state);

    // RPC
    using RpcCallback = std::function<void(const char* requestId, const char* method, const char* paramsJson)>;
    void onRpcRequest(RpcCallback cb) { _rpcCb = std::move(cb); }
    bool sendRpcResponse(const char* requestId, const char* jsonResponse);

    // OTA attributes callback
    using OtaAttributesCallback = std::function<void(const char* title, const char* version, const char* url, const char* checksum, const char* checksumAlgo)>;
    void onOtaAttributes(OtaAttributesCallback cb) { _otaAttrCb = std::move(cb); }

private:
    WiFiClient _wifiClient;
    PubSubClient _mqtt;
    const char* _host;
    const char* _token;
    const char* _fwTitle;
    const char* _fwVersion;
    uint16_t _port;
    bool _https;
    OtaAttributesCallback _otaAttrCb;
    RpcCallback _rpcCb;
    unsigned long _lastReconnectMs;

    void reconnect();
    void onMqttMessage(char* topic, uint8_t* payload, unsigned int length);
    void handleAttributes(char* topic, uint8_t* payload, unsigned int length);
    void parseOtaAttributes(uint8_t* payload, unsigned int length);
    String buildFirmwareUrl(const char* title, const char* version);
};
