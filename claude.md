# Benchwork Project — ESP32 Agent Rules

## 0. Config & Secrets Protection Policy
- **Never modify, overwrite, reformat, or delete existing definitions** in `include/esp_config.h` or `include/secrets.h` (especially `FW_VERSION`, existing GPIO pins, timeouts, or user credentials) unless the user explicitly instructs you to change that specific setting.
- **Adding new entries is allowed when requested:** When adding a new peripheral, pin, or feature that requires a new constant, append only the new `constexpr` entry to `include/esp_config.h` (and add any new secret key to `include/secrets.example.h` first, then `include/secrets.h` with a safe placeholder) without altering existing lines.
- Always run `git diff include/esp_config.h` after any edit to verify zero existing lines were modified.

## 1. Session & Context Hygiene (Mandatory)
- **Self-Learning (`lessons.md`):** On session start, check if `lessons.md` exists in the project root; if not, create it. Whenever a build error, watchdog reset, stack panic, or hardware quirk is resolved, append a 1–3 line entry to `lessons.md`.
- **Context Reset (`/clear` & `handoff.md`):** When the conversation grows long or before switching tasks, generate/update `handoff.md` with current status, working features, and the immediate next task, then instruct the user to run `/clear` to reset context cleanly.
- **One Task Per Edit:** Never refactor unrelated drivers. Only touch files explicitly required by the current task, and run `pio run` before finishing.

## 2. Architecture & Driver Isolation ("Ponytail Minimalism")
- **Naming:** `snake_case` filenames, `PascalCase` classes/structs/enums, and NVS keys $\le 15$ characters (`wifi_ssid`, `wifi_pass`, `srv_host`, `srv_user`, `srv_pass`, `tb_token`, `tb_dev_id`).
- **Configuration:** Central config split into `include/esp_config.h` (committed, non-secret), `include/secrets.h` (git-ignored, sensitive), and `include/secrets.example.h` (committed template). Only `src/main.cpp` includes both `esp_config.h` and `secrets.h`; libraries receive values via `begin(...)` arguments.
- **Strict Boundaries:**
  - `WiFiManager` (`lib/wifi_manager/wifi_manager.h`): Manages `WIFI_AP_STA`, SoftAP, STA FSM, and internet checks. Never include `"thingsboard_client.h"`, `<Preferences.h>`, or `"esp_config.h"` / `"secrets.h"`.
  - `WebPortal` (`lib/web_portal/web_portal.h`): Serves HTML pages and REST endpoints. Never include `<WiFi.h>`, `<Preferences.h>`, `<Update.h>`, or `"esp_config.h"` / `"secrets.h"`.
  - `ThingsBoardClient` (`lib/thingsboard_client/thingsboard_client.h`): Manages MQTT (`PubSubClient`), telemetry, RPC, and OTA shared attributes. Never include `<Update.h>`, `<HTTPClient.h>`, `"ota_updater.h"`, or `"esp_config.h"` / `"secrets.h"`.
  - `OTAUpdater` (`lib/ota_updater/ota_updater.h`): Manages `<Update.h>` flash writes. Never include `<PubSubClient.h>` or `"thingsboard_client.h"`.
  - `src/main.cpp`: Sole composition root wiring callbacks between drivers and owning `<esp_task_wdt.h>`.

## 3. ESP32 Hardware & Stability Rules
- **Zero Blocking Delays:** Never use `delay()` in `loop()`, HTTP handlers, or MQTT callbacks. Use non-blocking `millis()` timers/FSMs.
- **Stack & Heap Safety:** `loopTask` stack is limited (`CONFIG_ARDUINO_LOOP_STACK_SIZE=16384`). Always heap-allocate buffers $> 512$ bytes and `WiFiClientSecure` instances (`std::unique_ptr`), never on the stack.
- **Watchdog Safety:** Keep `<esp_task_wdt.h>` exclusively in `src/main.cpp` guarded by `esp_task_wdt_status(NULL) == ESP_OK` (injected via `onFeedWatchdog` callbacks). Never call `esp_task_wdt_init()` twice, and bound blocking socket timeouts (`setTimeout(3000)`).
- **Dynamic Server Config:** Never hardcode domains (e.g., `demo.thingsboard.io`). Always use dynamic `srv_host` and `tb_token` from NVS.