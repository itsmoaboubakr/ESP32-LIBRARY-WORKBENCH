#include "WebPortal.h"

#define LOG LOG_PORTAL

WebPortal::WebPortal() : _server(80) {}

WebPortal::~WebPortal() {}

bool WebPortal::begin(uint16_t port, uint32_t ap_ip) {
    IPAddress dnsIp;
    if (ap_ip) dnsIp = IPAddress(ap_ip);
    else dnsIp.fromString("192.168.4.1");
    _dns.start(53, "*", dnsIp);
    setupHandlers();
    _server.begin();
    LOG("Web Portal started on port %d", port);
    return true;
}

void WebPortal::loop() {
    _dns.processNextRequest();
    _server.handleClient();
}

void WebPortal::setupHandlers() {
    _server.on("/", HTTP_GET, [this]() {
        _server.send(200, "text/html", "<h1>Welcome to ESP32</h1><a href='/wifi'>Configure WiFi</a>");
    });

    _server.on("/wifi", HTTP_GET, [this]() {
        _server.send(200, "text/html", "<form action='/wifi' method='POST'><input name='ssid'><input name='pass'><button>Save</button></form>");
    });

    _server.on("/wifi", HTTP_POST, [this]() {
        if (_server.hasArg("ssid") && _server.hasArg("pass") && _saveCb) {
            _saveCb(_server.arg("ssid").c_str(), _server.arg("pass").c_str());
            _server.send(200, "text/plain", "Credentials saved");
        } else {
            _server.send(400, "text/plain", "Missing args");
        }
    });

    _server.on("/reboot", HTTP_POST, [this]() {
        _server.send(200, "text/plain", "Rebooting...");
        if (_rebootCb) _rebootCb();
    });
}
