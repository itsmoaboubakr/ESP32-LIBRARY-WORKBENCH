#include "thingsboard_client.h"
#include <ArduinoJson.h>
#include <cstdio>
#include <cstdint>

#define LOG LOG_TB

ThingsBoardClient::ThingsBoardClient() : _mqtt(_wifiClient), _host(nullptr), _token(nullptr),
                                         _fwTitle(nullptr), _fwVersion(nullptr),
                                         _port(1883), _https(false), _rpcCb(nullptr), _lastReconnectMs(0) {}

ThingsBoardClient::~ThingsBoardClient() {}

bool ThingsBoardClient::begin(const char* host, const char* token, uint16_t port, bool useHttps, const char* fwTitle, const char* fwVersion) {
    _host = host;
    _token = token;
    _port = port;
    _https = useHttps;
    _fwTitle = fwTitle;
    _fwVersion = fwVersion;
    _mqtt.setServer(_host, _port);
    _mqtt.setBufferSize(1024);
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

bool ThingsBoardClient::publishTelemetryJson(const char* jsonPayload) {
    if (!_mqtt.connected() || !jsonPayload) return false;
    return _mqtt.publish("v1/devices/me/telemetry", jsonPayload);
}

bool ThingsBoardClient::publishClientAttribute(const char* key, const char* value) {
    char buff[128];
    snprintf(buff, sizeof(buff), "{\"%s\":\"%s\"}", key, value);
    return _mqtt.publish("v1/devices/me/attributes", buff);
}

bool ThingsBoardClient::publishClientAttributesJson(const char* jsonPayload) {
    if (!_mqtt.connected() || !jsonPayload) return false;
    return _mqtt.publish("v1/devices/me/attributes", jsonPayload);
}

bool ThingsBoardClient::sendRpcResponse(const char* requestId, const char* jsonResponse) {
    if (!requestId || !jsonResponse) return false;
    char topic[64];
    snprintf(topic, sizeof(topic), "v1/devices/me/rpc/response/%s", requestId);
    return _mqtt.publish(topic, jsonResponse);
}

bool ThingsBoardClient::sendOtaState(const char* state) {
    char buff[128];
    snprintf(buff, sizeof(buff), "{\"fw_state\":\"%s\"}", state);
    return _mqtt.publish("v1/devices/me/telemetry", buff);
}

bool ThingsBoardClient::sendOtaProgress(uint8_t percent, const char* state) {
    char buff[128];
    snprintf(buff, sizeof(buff), "{\"fw_progress\":%u,\"fw_state\":\"%s\"}", percent, state);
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
                _mqtt.subscribe("v1/devices/me/attributes/response/+");
                _mqtt.subscribe("v1/devices/me/rpc/request/+");
                _mqtt.publish("v1/devices/me/attributes/request/1", "{\"sharedKeys\":\"fw_title,fw_version,fw_size,fw_checksum,fw_checksum_algorithm,fw_url\"}");
                LOG("Requested shared OTA attributes on connect");
                if (_fwTitle) publishTelemetry("current_fw_title", _fwTitle);
                if (_fwVersion) publishTelemetry("current_fw_version", _fwVersion);
            } else {
                LOG("Connect failed, state=%d", _mqtt.state());
            }
        }
    }
}

void ThingsBoardClient::onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
    char buf[512];
    size_t copyLen = length < sizeof(buf) - 1 ? length : sizeof(buf) - 1;
    memcpy(buf, payload, copyLen);
    buf[copyLen] = '\0';
    LOG("Message arrived [%s]: %s", topic, buf);

    // Route attributes topics to handleAttributes
    if (strncmp(topic, "v1/devices/me/attributes", 24) == 0) {
        LOG("Routing topic '%s' (len=%u) to handleAttributes", topic, length);
        handleAttributes(topic, payload, length);
    }
    // Route RPC requests
    if (strncmp(topic, "v1/devices/me/rpc/request/", 26) == 0 && _rpcCb) {
        const char* requestId = topic + 26;
        char buf[512];
        size_t copyLen = length < sizeof(buf) - 1 ? length : sizeof(buf) - 1;
        memcpy(buf, payload, copyLen);
        buf[copyLen] = '\0';
        // parse method and params
        JsonDocument doc;
        if (!deserializeJson(doc, buf)) {
            const char* method = doc["method"] | "";
            String paramsStr;
            if (doc["params"].is<JsonObject>()) {
                serializeJson(doc["params"], paramsStr);
            }
            _rpcCb(requestId, method, paramsStr.c_str());
        }
    }
}

void ThingsBoardClient::handleAttributes(char* topic, uint8_t* payload, unsigned int length) {
    // Handle deleted attributes notification
    char buf[512];
    size_t copyLen = length < sizeof(buf) - 1 ? length : sizeof(buf) - 1;
    memcpy(buf, payload, copyLen);
    buf[copyLen] = '\0';
    if (strstr(buf, "\"deleted\"") != nullptr) {
        LOG("Shared attribute deleted");
        return;
    }
    parseOtaAttributes(payload, length);
}

void ThingsBoardClient::parseOtaAttributes(uint8_t* payload, unsigned int length) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, (const uint8_t*)payload, length);
    if (err) {
        LOG("JSON parse failed: %s (len=%u)", err.c_str(), length);
        return;
    }

    JsonObject attrs = doc["shared"].is<JsonObject>() ? doc["shared"].as<JsonObject>() : doc.as<JsonObject>();
    if (attrs.size() == 0) {
        LOG("No pending OTA attributes on server");
        return;
    }

    char fwTitle[64] = {0};
    char fwVersion[32] = {0};
    char fwUrl[256] = {0};
    char fwChecksum[128] = {0};
    char fwChecksumAlgo[32] = {0};

    if (attrs["fw_title"].is<const char*>()) {
        strlcpy(fwTitle, attrs["fw_title"], sizeof(fwTitle));
    } else if (attrs["fwTitle"].is<const char*>()) {
        strlcpy(fwTitle, attrs["fwTitle"], sizeof(fwTitle));
    }

    if (attrs["fw_version"].is<const char*>()) {
        strlcpy(fwVersion, attrs["fw_version"], sizeof(fwVersion));
    } else if (attrs["fwVersion"].is<const char*>()) {
        strlcpy(fwVersion, attrs["fwVersion"], sizeof(fwVersion));
    }

    if (attrs["fw_url"].is<const char*>()) {
        strlcpy(fwUrl, attrs["fw_url"], sizeof(fwUrl));
    } else if (attrs["fwUrl"].is<const char*>()) {
        strlcpy(fwUrl, attrs["fwUrl"], sizeof(fwUrl));
    }

    if (attrs["fw_checksum"].is<const char*>()) {
        strlcpy(fwChecksum, attrs["fw_checksum"], sizeof(fwChecksum));
    }

    if (attrs["fw_checksum_algorithm"].is<const char*>()) {
        strlcpy(fwChecksumAlgo, attrs["fw_checksum_algorithm"], sizeof(fwChecksumAlgo));
    }

    size_t fwSize = attrs["fw_size"].is<size_t>() ? attrs["fw_size"].as<size_t>() : (attrs["fwSize"].is<size_t>() ? attrs["fwSize"].as<size_t>() : 0);

    if (fwTitle[0] == '\0' || fwVersion[0] == '\0') {
        LOG("Missing fw_title ('%s') or fw_version ('%s') - skipping OTA", fwTitle, fwVersion);
        return;
    }

    // If no URL provided, build it dynamically
    String downloadUrl;
    if (fwUrl[0] == '\0') {
        downloadUrl = buildFirmwareUrl(fwTitle, fwVersion);
    } else {
        downloadUrl = fwUrl;
    }

    LOG("OTA ready: title='%s' ver='%s' size=%u url='%s'", fwTitle, fwVersion, (unsigned int)fwSize, downloadUrl.c_str());

    if (!_otaAttrCb) {
        LOG("ERROR: _otaAttributesCb is null!");
        return;
    }

    // Invoke callback
    _otaAttrCb(fwTitle, fwVersion, downloadUrl.c_str(), fwChecksum, fwChecksumAlgo);
}

String ThingsBoardClient::buildFirmwareUrl(const char* title, const char* version) {
    String url;
    url.reserve(256);
    url += _https ? "https://" : "http://";
    url += _host;
    url += "/api/v1/";
    url += _token;
    url += "/firmware?title=";
    url += title;
    url += "&version=";
    url += version;
    return url;
}
