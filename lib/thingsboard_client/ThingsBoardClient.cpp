#include "ThingsBoardClient.h"
#include <cstdio>
#include <cstdint>

#define LOG LOG_TB

ThingsBoardClient::ThingsBoardClient() : _mqtt(_wifiClient), _host(nullptr), _token(nullptr),
                                         _port(1883), _lastReconnectMs(0) {}

ThingsBoardClient::~ThingsBoardClient() {}

bool ThingsBoardClient::begin(const char* host, const char* token, uint16_t port) {
    _host = host;
    _token = token;
    _port = port;
    _mqtt.setServer(_host, _port);
    _mqtt.setCallback([this](char* topic, uint8_t* payload, unsigned int length) {
        this->onMqttMessage(topic, payload, length);
    });
    return true;
}

void ThingsBoardClient::loop() {
    if (!_mqtt.connected()) {
        reconnect();
    }
    _mqtt.loop();
}

bool ThingsBoardClient::publishTelemetry(const char* key, const char* value) {
    char buff[128];
    snprintf(buff, sizeof(buff), "{\"%s\":\"%s\"}", key, value);
    return _mqtt.publish("v1/devices/me/telemetry", buff);
}

bool ThingsBoardClient::publishTelemetry(const char* key, float value) {
    char buff[128];
    snprintf(buff, sizeof(buff), "{\"%s\":%.2f}", key, value);
    return _mqtt.publish("v1/devices/me/telemetry", buff);
}

void ThingsBoardClient::reconnect() {
    if (millis() - _lastReconnectMs > 5000) {
        _lastReconnectMs = millis();
        if (_host && _token) {
            LOG("Attempting MQTT connection to %s", _host);
            if (_mqtt.connect("ESP32_Client", _token, nullptr)) {
                LOG("Connected to ThingsBoard");
                _mqtt.subscribe("v1/devices/me/attributes");
                publishTelemetry("fw_version", "0.1.0");
            } else {
                LOG("Connect failed, state=%d", _mqtt.state());
            }
        }
    }
}

void ThingsBoardClient::onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
    LOG("Message arrived [%s]", topic);
    // Simple mock parser for OTA attributes
    // In production, use ArduinoJson
}
