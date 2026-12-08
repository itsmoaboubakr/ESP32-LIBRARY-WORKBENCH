#include <Arduino.h>
#include <esp_task_wdt.h>
#include "config.h"
#include "CredentialStorage.h"
#include "WiFiManager.h"
#include "WebPortal.h"
#include "OTAUpdater.h"
#include "ThingsBoardClient.h"

// Drivers
CredentialStorage nvs;
WiFiManager wifi;
WebPortal portal;
OTAUpdater ota;
ThingsBoardClient tb;

Config appConfig;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n[main] ESP32 Library Workbench Starting...");

    // Initialize WDT
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = 30000,
        .idle_core_mask = 0,
        .trigger_panic = true
    };
    esp_task_wdt_reconfigure(&wdt_config);
    esp_task_wdt_add(NULL);

    // Load credentials from NVS
    nvs.getString(appConfig.wifi.SSID_KEY, appConfig.wifi.ssid, sizeof(appConfig.wifi.ssid));
    nvs.getString(appConfig.wifi.PASS_KEY, appConfig.wifi.pass, sizeof(appConfig.wifi.pass));
    nvs.getString(appConfig.server.HOST_KEY, appConfig.server.host, sizeof(appConfig.server.host));
    nvs.getString(appConfig.server.TOKEN_KEY, appConfig.server.token, sizeof(appConfig.server.token));

    // Wire callbacks
    wifi.setOnlineCallback([]() {
        Serial.println("[main] WiFi Online Hook");
        tb.begin(appConfig.server.host, appConfig.server.token);
    });

    portal.setSaveCredentialsCallback([](const char* ssid, const char* pass) {
        nvs.setString(appConfig.wifi.SSID_KEY, ssid);
        nvs.setString(appConfig.wifi.PASS_KEY, pass);
    });

    portal.setRebootCallback([]() {
        ESP.restart();
    });

    // Begin drivers
    wifi.begin(appConfig.wifi.ssid, appConfig.wifi.pass);
    portal.begin(80, WiFi.softAPIP());

    Serial.printf("[main] Free Heap: %lu B\n", ESP.getFreeHeap());
}

void loop() {
    esp_task_wdt_reset();
    wifi.loop();
    portal.loop();
    ota.loop();
    tb.loop();
}
