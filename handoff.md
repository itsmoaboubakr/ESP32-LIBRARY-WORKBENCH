# Handoff — Clean Baseline

## Status
Project builds cleanly with `pio run` (ESP32 Dev Module, Arduino framework). All 5 driver libraries compile and link with `src/main.cpp`. No errors or warnings from user code.

## Files Created/Modified
- `lessons.md` — new lessons log (header only)
- `include/config.h` — central config structs (FIRMWARE_INFO, WIFI_CREDENTIALS, SERVER_CONFIG, PIN_DEFINITIONS, TIMING_PARAMS, Config aggregate)
- `include/config.example.h` — identical template for version control
- `lib/credential_storage/CredentialStorage.{h,cpp}` — NVS wrapper (LOG_TAG=nvs via namespace)
- `lib/wifi_manager/WiFiManager.{h,cpp}` — non-blocking WIFI_AP_STA state machine (LOG_TAG=wifi)
- `lib/web_portal/WebPortal.{h,cpp}` — captive portal + REST endpoints (LOG_TAG=portal), no `<WiFi.h>` include
- `lib/ota_updater/OTAUpdater.{h,cpp}` — web + HTTP/HTTPS OTA (LOG_TAG=ota)
- `lib/thingsboard_client/ThingsBoardClient.{h,cpp}` — PubSubClient MQTT wrapper (LOG_TAG=tb)
- `platformio.ini` — esp32dev env, PubSubClient + ArduinoJson deps, build flags
- `src/main.cpp` — composition root, WDT, driver wiring, loop ticks

## Architecture Notes
- Each driver uses a namespace-scoped `TAG` constant and `LOG_*` macro instead of a shared `LOG_TAG` to avoid symbol redefinition across libraries.
- Libraries never include `config.h`; only `main.cpp` includes it and passes settings via `Config` structs.
- `WebPortal.begin(port, ap_ip)` takes the soft AP IP as a parameter instead of including `<WiFi.h>`.
- All loops are non-blocking (`millis()` FSMs).

## Next Steps
- Add ArduinoJson-based ThingsBoard attribute parsing in `ThingsBoardClient::onMqttMessage`.
- Fill in remaining WebPortal endpoints (`/server`, `/device`, `/update`, `/api/*`) with injected callbacks.
- Test on real hardware.
