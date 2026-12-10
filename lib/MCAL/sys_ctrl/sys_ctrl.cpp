#include "sys_ctrl.h"
#include <esp_task_wdt.h>
#include <esp_ota_ops.h>

static unsigned long _rebootStart = 0;
static unsigned long _rebootDelay = 0;
static bool _rebootPending = false;

void SysCtrl::initWdt(uint32_t timeoutMs) {
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = timeoutMs,
        .idle_core_mask = 0,
        .trigger_panic = true
    };
    esp_task_wdt_reconfigure(&wdt_config);
    esp_task_wdt_add(NULL);
}

void SysCtrl::feedWatchdog() {
    if (esp_task_wdt_status(NULL) == ESP_OK) {
        esp_task_wdt_reset();
    }
}

void SysCtrl::scheduleReboot(unsigned long delayMs) {
    _rebootStart = millis();
    _rebootDelay = delayMs;
    _rebootPending = true;
}

void SysCtrl::markAppValid() {
    esp_ota_mark_app_valid_cancel_rollback();
}

void SysCtrl::loop() {
    if (_rebootPending && millis() - _rebootStart >= _rebootDelay) {
        ESP.restart();
    }
}
