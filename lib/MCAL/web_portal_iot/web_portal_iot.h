#pragma once

#include <Arduino.h>
#include "web_portal.h"

class WebPortalIot {
public:
    WebPortalIot(WebPortal& portal);
    void begin();

private:
    WebPortal& _portal;
    void handleIotPage();
    void handleApiGetIot();
    void handleApiPostIot();
};
