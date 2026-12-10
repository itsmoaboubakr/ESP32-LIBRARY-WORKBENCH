#include <Arduino.h>
#include "esp_config.h"
#include "secrets.h"
#include "credential_storage.h"
#include "wifi_manager.h"
#include "web_portal.h"
#include "web_portal_iot.h"
#include "ota_updater.h"
#include "thingsboard_client.h"
#include "sys_ctrl.h"

CredentialStorage nvs;
WiFiManager wifi;
WebPortal portal;
WebPortalIot iotPortal(portal);
OTAUpdater ota;
ThingsBoardClient mqtt;

void setup() {
    Serial.begin(115200);
    delay(1000);

    SysCtrl::initWdt(30000);
    SysCtrl::bind(&nvs, &wifi, &portal, &ota, &mqtt);

    iotPortal.begin();
}

void loop() {
    SysCtrl::feedWatchdog();
    wifi.loop();
    portal.loop();
    ota.loop();
    mqtt.loop();
    SysCtrl::loop();
}
