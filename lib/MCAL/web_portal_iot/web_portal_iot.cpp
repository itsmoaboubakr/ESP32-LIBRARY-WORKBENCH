#include "web_portal_iot.h"

WebPortalIot::WebPortalIot(WebPortal& portal) : _portal(portal) {}

void WebPortalIot::begin() {
    _portal.setCustomIotRoute(true);
    auto& server = _portal.getServer();
    server.on("/iot", HTTP_GET, std::bind(&WebPortalIot::handleIotPage, this));
    server.on("/api/iot", HTTP_GET, std::bind(&WebPortalIot::handleApiGetIot, this));
    server.on("/api/iot", HTTP_POST, std::bind(&WebPortalIot::handleApiPostIot, this));
}

void WebPortalIot::handleIotPage() {
    String body = F("<div class=\"card-title\">IOT Configuration</div>");
    body += F("<form id=\"iotForm\">");
    body += F("<div style=\"margin-bottom:15px\"><label><input type=\"checkbox\" id=\"iot_en\" name=\"iot_en\" style=\"width:auto\"> Enable ThingsBoard Connection</label></div>");
    body += F("<input id=\"iot_int\" name=\"iot_int\" placeholder=\"Publish Interval (ms)\" type=\"number\" required>");
    body += F("<button class=\"btn-nav\" type=\"submit\">Save Settings</button>");
    body += F("<button class=\"btn-back\" type=\"button\" onclick=\"location.href='/'\">Back to Home</button>");
    body += F("</form><div id=\"status\" style=\"margin-top:10px\"></div>");

    body += F("<script>function load(){fetch('/api/iot').then(r=>r.json()).then(j=>{");
    body += F("document.getElementById('iot_en').checked=j.iot_en;");
    body += F("document.getElementById('iot_int').value=j.iot_int;");
    body += F("});} load();");
    body += F("document.getElementById('iotForm').onsubmit=function(e){e.preventDefault();");
    body += F("var fd=new FormData(this); var s=document.getElementById('status'); s.textContent='Saving...';");
    body += F("fetch('/api/iot',{method:'POST',body:fd}).then(r=>r.json()).then(j=>{");
    body += F("s.textContent=j.ok?'Saved successfully!':'Error saving'; if(j.ok)setTimeout(load,1000);");
    body += F("}).catch(e=>{s.textContent='Error: '+e;});};</script>");

    _portal.sendHtmlPage("IOT Setup", body);
}

void WebPortalIot::handleApiGetIot() {
    String en = _portal.getCredential("iot_en");
    String interval = _portal.getCredential("iot_int");
    if (interval == "") interval = "60000"; // default 60s

    String body = F("{\"iot_en\":");
    body += (en == "1" || en == "true" ? "true" : "false");
    body += F(",\"iot_int\":");
    body += interval;
    body += F("}");
    _portal.sendJson(200, body);
}

void WebPortalIot::handleApiPostIot() {
    auto& server = _portal.getServer();
    String en = server.hasArg("iot_en") ? "1" : "0";
    String interval = server.arg("iot_int");

    _portal.saveCredential("iot_en", en.c_str());
    _portal.saveCredential("iot_int", interval.c_str());

    _portal.sendJson(200, F("{\"ok\":true}"));
}
