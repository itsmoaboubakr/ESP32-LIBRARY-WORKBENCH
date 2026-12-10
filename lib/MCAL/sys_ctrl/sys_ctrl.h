#pragma once

#include <Arduino.h>

namespace SysCtrl {
    void initWdt(uint32_t timeoutMs = 30000);
    void feedWatchdog();
    void scheduleReboot(unsigned long delayMs);
    void markAppValid();
    void loop();
}
