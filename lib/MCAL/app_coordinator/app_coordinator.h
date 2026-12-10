#pragma once

#include <Arduino.h>
#include <functional>

class CredentialStorage;
class WiFiManager;
class WebPortal;
class OTAUpdater;
class ThingsBoardClient;

class AppCoordinator {
public:
    AppCoordinator();
    void begin(CredentialStorage* nvs, WiFiManager* wifi, WebPortal* portal,
               OTAUpdater* ota, ThingsBoardClient* tb);
    void loop();
    void scheduleReboot(unsigned long delayMs);
    void setOnlineCallback(std::function<void()> cb);
    void setOtaAttributesCallback(std::function<void(const char*,const char*,const char*,const char*,const char*)> cb);
private:
    CredentialStorage* _nvs;
    WiFiManager* _wifi;
    WebPortal* _portal;
    OTAUpdater* _ota;
    ThingsBoardClient* _tb;
    String _tbHost;
    String _tbToken;
    void reloadTbCredentials();
    void tryStartMqtt();
    void onCredentialSave(const char* key, const char* val);
    void onCredentialGet(const char* key, char* out, size_t max);
    void onRebootRequest();
    void onFactoryResetRequest();
    bool onUpdateBegin(size_t contentLength);
    bool onUpdateWrite(uint8_t* data, size_t len);
    bool onUpdateEnd(bool isSuccess);
    void onWifiOnline();
    void onOtaProgress(size_t written, size_t total, bool finished, bool success);
    void onOtaAttributes(const char* title, const char* version, const char* url,
                         const char* checksum, const char* checksumAlgo);
    String onStatusJson();
    static uint8_t _lastProgress;
};
