# WebPortal Driver

Captive portal + multi-page setup UI driver for the ESP32 Library Workbench.

## Isolation Boundaries

`web_portal.h` / `web_portal.cpp` only include:
- `<Arduino.h>`
- `<WebServer.h>`
- `<DNSServer.h>`
- `<functional>`

They NEVER include `<Preferences.h>`, `<WiFi.h>`, `<Update.h>`, `"esp_config.h"`, or `"secrets.h"`.

All credential storage, Wi-Fi management, flash writes, and reboots are performed solely through callbacks wired in `src/main.cpp`.

## Public API

```cpp
struct WebPortalConfig {
    const char* apSsid;
    const char* apPassword;
    uint16_t port = 80;
};

void begin(const WebPortalConfig& cfg);
void loop();
void startCaptivePortal();
void stopCaptivePortal();
WebServer& getServer();
```

### Callback setters

| Setter | Signature | Purpose |
|---|---|---|
| `onCredentialSave` | `std::function<void(const char* key, const char* val)>` | Persist a key/value pair (NVS) |
| `onCredentialGet` | `std::function<String(const char* key)>` | Read a stored value back |
| `onRebootRequest` | `std::function<void()>` | Reboot the device |
| `onFactoryResetRequest` | `std::function<void()>` | Wipe NVS and reboot |
| `onUpdateBegin` | `std::function<bool(size_t)>` | Start OTA update with content length |
| `onUpdateWrite` | `std::function<bool(uint8_t*, size_t)>` | Write an OTA chunk |
| `onUpdateEnd` | `std::function<bool(bool)>` | Finalize OTA update |

## Routes

| Route | Method | Description |
|---|---|---|
| `/` | GET | Dashboard with 5 nav buttons + system actions |
| `/wifi` | GET | Wi‑Fi setup page (credential form) |
| `/server` | GET | Server settings page (`srv_host`, `srv_user`, `srv_pass`) |
| `/device` | GET | Device settings page (`tb_token`, `tb_dev_id`) |
| `/update` | GET | Firmware update page (`.bin` picker + progress) |
| `/logo.png` | GET | Embedded brand logo (`Cache-Control: public, max-age=86400`) |
| `/iot` | GET | IOT Setup page (conditional; default placeholder shown) |
| `/update` | POST | Multipart `.bin` upload handler |
| `/api/wifi` | POST | Save `wifi_ssid` / `wifi_pass` |
| `/api/server` | POST | Save `srv_host` / `srv_user` / `srv_pass` |
| `/api/device` | POST | Save `tb_token` / `tb_dev_id` |
| `/api/reboot` | POST | Reboot (flushes response first) |
| `/api/factory-reset` | POST | Clear NVS + reboot (flushes response first) |

## Branding

All pages embed the brand logo at `GET /logo.png` (`Cache-Control: public, max-age=86400`) and use brand colors: navy `#1e2c4f` for primary text / nav buttons, teal `#33b9bf` for accents and page titles. No QR codes, no Wi‑Fi scanning.

## NVS Keys (all ≤ 15 characters)

- `wifi_ssid` — station SSID
- `wifi_pass` — station password
- `srv_host` — server host
- `srv_user` — server username
- `srv_pass` — server password
- `tb_token` — ThingsBoard access token
- `tb_dev_id` — ThingsBoard device ID

## Captive Portal

`startCaptivePortal()` starts `DNSServer` on port 53 redirecting `*` to `192.168.4.1`. Unknown routes return a `302` redirect to `http://192.168.4.1/` while the portal is active.

## OTA Upload Handling

`POST /update` handles `.bin` uploads via `handleUpdateUpload()` / `handleUpdateComplete()`. It tracks `UPLOAD_FILE_START`, `WRITE`, `END`, and `ABORTED` states. If `Update.begin`/`Update.write` fail (or zero bytes uploaded), it returns `400 {"ok":false,"error":"..."}` — the UI never fakes a successful update.

## Zero Blocking Delays

No `delay()` calls anywhere. Reboots are deferred via a non-blocking `millis()` scheduler in `main.cpp` (`scheduleReboot(500)`). NVS saves, factory wipes, and flash writes all run inside callbacks so the HTTP response is flushed before the device restarts.
