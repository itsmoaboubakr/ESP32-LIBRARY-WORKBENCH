#include "web_portal.h"
#include "esp_config.h"
#include "secrets.h"
#include "brand_logo.h"

#include <cstdio>
#include <cstring>

#define LOG LOG_PORTAL

WebPortal::WebPortal() : _server(80), _portalActive(false), _updateOk(false) {
    _updateError[0] = '\0';
}

WebPortal::~WebPortal() {}

void WebPortal::begin(const WebPortalConfig& cfg) {
    _portalTitle = cfg.portalTitle ? cfg.portalTitle : "ESP32 Setup";
    _fwTitle = cfg.fwTitle ? cfg.fwTitle : "ESP32 Setup";
    _fwVersion = cfg.fwVersion ? cfg.fwVersion : "1.0.0";
    _server.on("/", HTTP_GET, std::bind(&WebPortal::handleRoot, this));
    _server.on("/wifi", HTTP_GET, std::bind(&WebPortal::handleWifi, this));
    _server.on("/server", HTTP_GET, std::bind(&WebPortal::handleServer, this));
    _server.on("/device", HTTP_GET, std::bind(&WebPortal::handleDevice, this));
    _server.on("/update", HTTP_GET, std::bind(&WebPortal::handleUpdatePage, this));
    _server.on("/logo.png", HTTP_GET, std::bind(&WebPortal::handleLogo, this));
    if (!_customIotRoute) {
        _server.on("/iot", HTTP_GET, std::bind(&WebPortal::handleIotDefault, this));
    }
    // POST /update registered BEFORE onNotFound so .bin uploads are never swallowed by captive portal.
    _server.on("/update", HTTP_POST,
               std::bind(&WebPortal::handleUpdateComplete, this),
               std::bind(&WebPortal::handleUpdateUpload, this));
    _server.on("/api/wifi", HTTP_POST, std::bind(&WebPortal::handleApiWifi, this));
    _server.on("/api/server", HTTP_POST, std::bind(&WebPortal::handleApiServer, this));
    _server.on("/api/device", HTTP_POST, std::bind(&WebPortal::handleApiDevice, this));
    _server.on("/api/reboot", HTTP_POST, std::bind(&WebPortal::handleApiReboot, this));
    _server.on("/api/factory-reset", HTTP_POST, std::bind(&WebPortal::handleApiFactoryReset, this));
    _server.on("/api/status", HTTP_GET, std::bind(&WebPortal::handleApiStatus, this));
    _server.onNotFound(std::bind(&WebPortal::handleNotFound, this));
    _server.begin();
    LOG("Web Portal started on port %d", cfg.port);
}

void WebPortal::loop() {
    _dns.processNextRequest();
    _server.handleClient();
}

void WebPortal::startCaptivePortal() {
    _dns.start(53, "*", IPAddress(192, 168, 4, 1));
    _portalActive = true;
    LOG("Captive portal started");
}

void WebPortal::stopCaptivePortal() {
    _dns.stop();
    _portalActive = false;
    LOG("Captive portal stopped");
}

WebServer& WebPortal::getServer() { return _server; }

String WebPortal::escapeHtmlAttr(const String& s) {
    String out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        switch (c) {
            case '&': out += F("&amp;"); break;
            case '"': out += F("&quot;"); break;
            case '<': out += F("&lt;"); break;
            case '>': out += F("&gt;"); break;
            default: out += c;
        }
    }
    return out;
}

static const char BRAND_CSS[] PROGMEM =
    "<style>"
    ":root{--navy:#1e2c4f;--navy-deep:#071f43;--teal:#33b9bf;--bg:#f3f7fb;--text:#102b4b}"
    "*{box-sizing:border-box}"
    "body{margin:0;font-family:system-ui,-apple-system,\"Segoe UI\",Arial,sans-serif;color:var(--text);background:var(--bg);font-size:14px}"
    "button,input,select{font:inherit}button{cursor:pointer}"
    ".top{background:linear-gradient(120deg,#071f43,#0a3863);color:#fff;padding:16px max(20px,calc((100vw-1080px)/2)) 26px;min-height:auto;overflow:visible;padding-bottom:20px;height:auto}"
    ".head{display:flex;justify-content:space-between;align-items:center;gap:18px;padding:16px 20px 10px 20px}"
    ".brand{background:#fff;border-radius:12px;padding:10px 14px;padding-top:5px;display:flex;align-items:center;margin-top:0}"
    ".brand img{width:min(200px,42vw);height:auto;padding-top:0;margin-top:0;display:block}"
    ".pill{background:#ffffff18;border:1px solid #ffffff45;padding:8px 11px;border-radius:99px;font-size:15px;white-space:nowrap;margin-left:auto;align-self:center}"
    ".hero{margin:0px;width:100%;text-align:center;justify-content:center}"
    ".hero h1{font-size:clamp(23px,4vw,32px);margin:0 0 6px;letter-spacing:-.6px;width:100%;text-align:center;justify-content:center}"
    ".hero p{margin:0 auto;max-width:640px;color:#c7d9ea;line-height:1.6;text-align:center}"
    ".shell{max-width:1100px;margin:-10px auto 38px;padding:0 18px}"
    ".card{background:#fff;border:1px solid #e1e9f1;border-radius:18px;box-shadow:0 8px 30px rgba(11,43,74,0.05);padding:15px;margin-bottom:18px}"
    ".card-title{font-size:16px;font-weight:700;margin-bottom:16px;display:flex;align-items:center;justify-content:space-between;color:#0b2b4a}"
    ".card h2{font-size:15px;margin:0 0 12px}"
    ".status-grid{display:grid;grid-template-columns:1fr 1fr;gap:12px}"
    ".status-pill{background:#f8fafc;padding:12px;border-radius:12px;border:1px solid #e1e9f1;display:flex;flex-direction:column;gap:6px}"
    ".status-name{font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.5px;color:#64748b}"
    ".badge{display:inline-block;padding:3px 10px;border-radius:12px;font-size:12px;font-weight:700;width:fit-content}"
    ".badge.ok{background:#ecfdf5;color:#059669}"
    ".badge.bad{background:#fef2f2;color:#dc2626}"    "button{width:100%;padding:12px;margin:6px 0;font-size:16px;border:none;border-radius:6px}"
    ".btn-nav{background:#0f4c81;color:#fff;border:1px solid #0a3a63;box-shadow:0 2px 6px rgba(11,43,74,0.15)}"
    ".btn-nav:hover,.btn-nav:active{background:#0a3a63}"
    ".btn-action{background:#dc2626;color:#fff;border:1px solid #991b1b;box-shadow:0 2px 6px rgba(153,27,27,0.2)}"
    ".btn-action:hover,.btn-action:active{background:#b91c1c}"
    ".btn-back{background:#475569;color:#fff;border:1px solid #334155;box-shadow:0 2px 6px rgba(15,23,42,0.15)}"
    ".btn-back:hover,.btn-back:active{background:#334155}"
    "input{width:100%;padding:10px;margin:6px 0;font-size:16px;border:1px solid #cad8e6;border-radius:10px;box-sizing:border-box}"
    "input:focus{border-color:var(--teal);outline:none}"
    "#status,#banner{margin-top:8px;font-size:14px;min-height:20px}"
    "#progWrap{width:100%;background:#eee;border-radius:4px;height:20px;display:none;margin-top:8px}"
    "#progBar{height:100%;background:var(--teal);width:0%;border-radius:4px}"
    "#progText{font-size:12px;text-align:right;margin-top:4px}"
    "</style>";

String WebPortal::loadPage(PGM_P tmpl) {
    String out;
    uint8_t c;
    while ((c = pgm_read_byte(tmpl++)) != 0) {
        out += (char)c;
    }
    return out;
}

String WebPortal::loadStyledPage(PGM_P tmpl) {
    String html = loadPage(tmpl);
    html.replace(F("{{__BRAND_CSS__}}"), loadPage((PGM_P)BRAND_CSS));
    html = subst(html, "portal_title", _portalTitle.c_str());
    html = subst(html, "fw_title", _fwTitle.c_str());
    html = subst(html, "fw_version", _fwVersion.c_str());
    return html;
}

String WebPortal::subst(String html, const char* key, const char* val) {
    String placeholder = String(F("{{")) + key + String(F("}}"));
    String escaped = escapeHtmlAttr(val);
    html.replace(placeholder, escaped);
    return html;
}

void WebPortal::sendJson(int code, const String& body) {
    _server.send(code, F("application/json"), body);
}

void WebPortal::handleApiStatus() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    String body = _statusJsonCb ? _statusJsonCb() : F("{\"internetConnected\":false,\"tbConnected\":false}");
    _server.send(200, F("application/json"), body);
}

// ---------------------------------------------------------------------------
// Pages
// ---------------------------------------------------------------------------

const char PAGE_ROOT[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1"><title>{{portal_title}}</title>
<style>{{__BRAND_CSS__}}</style></head><body>
<header class="top"><div class="head"><div class="brand"><img src="/logo.png" alt="Workbench"></div><div class="pill">v{{fw_version}}</div></div><div class="hero"><h1 style="width:100%;text-align:center;justify-content:center;">{{fw_title}}</h1><p>Connect your ESP32 gateway to site Wi-Fi and ThingsBoard in a few steps.</p></div></header>
<main class="shell"><section class="card" id="statusCard">
<div class="card-title">Live Status</div>
<div class="status-grid">
  <div class="status-pill"><span class="status-name">Internet</span><span class="badge bad" id="inetBadge">--</span></div>
  <div class="status-pill"><span class="status-name">ThingsBoard</span><span class="badge bad" id="tbBadge">--</span></div>
</div>
</section><section class="card">
<div class="card-title">Setup</div>
<button class="btn-nav" onclick="location.href='/wifi'">Wi-Fi Credentials</button>
<button class="btn-nav" onclick="location.href='/server'">Server Settings</button>
<button class="btn-nav" onclick="location.href='/device'">Device Settings</button>
<button class="btn-nav" onclick="location.href='/iot'">IOT Setup</button>
<button class="btn-nav" onclick="location.href='/update'">Firmware Update</button>
</section><section class="card">
<div class="card-title">System Actions</div>
<button type="button" class="btn-action" id="rebootBtn">Exit Setup & Reboot</button>
<button type="button" class="btn-action" id="factoryResetBtn">Factory Reset</button>
<div id="status"></div>
</section></main>

<script>
function showStatus(el, msg, isError){
  el.textContent=msg;
  el.style.color=isError?'#d32f2f':'#2e7d32';
}
function updateStatus(){
  fetch('/api/status').then(function(r){return r.json();}).then(function(j){
    var inetBadge=document.getElementById('inetBadge');
    var tbBadge=document.getElementById('tbBadge');
    if(j.internetConnected){inetBadge.className='badge ok';inetBadge.textContent=j.ipAddress||'Connected';}
    else{inetBadge.className='badge bad';inetBadge.textContent='Disconnected';}
    if(j.tbConnected){tbBadge.className='badge ok';tbBadge.textContent='Connected';}
    else{tbBadge.className='badge bad';tbBadge.textContent='Disconnected';}
  }).catch(function(){});
}
updateStatus();
setInterval(updateStatus,3000);
document.getElementById('rebootBtn').onclick=function(){
  var s=document.getElementById('status');
  if(!confirm('Exit setup and reboot ESP32 to apply settings?'))return;
  showStatus(s, 'Rebooting...');
  fetch('/api/reboot',{method:'POST'}).then(function(r){return r.json();}).then(function(j){
    if(!j.ok)showStatus(s, 'Error: '+(j.error||'failed'), true);
  }).catch(function(e){showStatus(s, 'Error: '+e, true);});
};
document.getElementById('factoryResetBtn').onclick=function(){
  var s=document.getElementById('status');
  if(!confirm('Factory Reset? This will erase all saved credentials and restart.'))return;
  showStatus(s, 'Erasing NVS & rebooting...');
  fetch('/api/factory-reset',{method:'POST'}).then(function(r){return r.json();}).then(function(j){
    if(!j.ok)showStatus(s, 'Error: '+(j.error||'failed'), true);
  }).catch(function(e){showStatus(s, 'Error: '+e, true);});
};
</script>
</body></html>
)rawliteral";

const char PAGE_WIFI[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1"><title>Wi-Fi</title>
<style>{{__BRAND_CSS__}}</style></head><body>
<header class="top"><div class="head"><div class="brand"><img src="/logo.png" alt="Workbench"></div><div class="pill">v{{fw_version}}</div></div><div class="hero"><h1 style="width:100%;text-align:center;justify-content:center;">Wi-Fi Credentials</h1><p>Enter the 2.4 GHz Wi-Fi network your gateway should join.</p></div></header>
<main class="shell"><section class="card">
<h2>Save Wi-Fi</h2>
<form id="wifiForm">
<input id="ssid" name="ssid" placeholder="SSID" required>
<input id="pass" name="pass" placeholder="Password" type="password">
<button class="btn-nav" type="submit">Save</button>
<button class="btn-back" onclick="location.href='/'">Back</button>
</form>
<div id="status"></div>
</section></main>
<script>
document.getElementById('wifiForm').onsubmit=function(e){
  e.preventDefault();
  var fd=new FormData(this);
  fetch('/api/wifi',{method:'POST',body:fd}).then(function(r){return r.json();}).then(function(j){
    var s=document.getElementById('status');
    if(j.ok){s.textContent='Saved! Returning to Home...';setTimeout(function(){location.href='/';},500);}
    else{s.textContent='Error: '+(j.error||'failed');}
  });
};
</script>
</body></html>
)rawliteral";

const char PAGE_SERVER[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1"><title>Server</title>
<style>{{__BRAND_CSS__}}</style></head><body>
<header class="top"><div class="head"><div class="brand"><img src="/logo.png" alt="Workbench"></div><div class="pill">v{{fw_version}}</div></div><div class="hero"><h1 style="width:100%;text-align:center;justify-content:center;">Server Settings</h1><p>Configure the ThingsBoard server your gateway connects to.</p></div></header>
<main class="shell"><section class="card">
<h2>Server</h2>
<form id="serverForm">
<input id="srv_host" name="srv_host" placeholder="Server host" value="{{srv_host}}" required>
<input id="srv_user" name="srv_user" placeholder="Username" value="{{srv_user}}">
<input id="srv_pass" name="srv_pass" placeholder="Password" type="password" value="{{srv_pass}}">
<button class="btn-nav" type="submit">Save</button>
<button class="btn-back" onclick="location.href='/'">Back</button>
</form>
<div id="status"></div>
</section></main>
<script>
document.getElementById('serverForm').onsubmit=function(e){
  e.preventDefault();
  var fd=new FormData(this);
  fetch('/api/server',{method:'POST',body:fd}).then(function(r){return r.json();}).then(function(j){
    var s=document.getElementById('status');
    if(j.ok){s.textContent='Saved! Returning to Home...';setTimeout(function(){location.href='/';},500);}
    else{s.textContent='Error: '+(j.error||'failed');}
  });
};
</script>
</body></html>
)rawliteral";

const char PAGE_DEVICE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1"><title>Device</title>
<style>{{__BRAND_CSS__}}</style></head><body>
<header class="top"><div class="head"><div class="brand"><img src="/logo.png" alt="Workbench"></div><div class="pill">v{{fw_version}}</div></div><div class="hero"><h1 style="width:100%;text-align:center;justify-content:center;">Device Settings</h1><p>Configure your gateway's ThingsBoard device identity.</p></div></header>
<main class="shell"><section class="card">
<h2>Device</h2>
<form id="deviceForm">
<input id="tb_token" name="tb_token" placeholder="Access Token" value="{{tb_token}}" required>
<input id="tb_dev_id" name="tb_dev_id" placeholder="Device ID" value="{{tb_dev_id}}">
<button class="btn-nav" type="submit">Save</button>
<button class="btn-back" onclick="location.href='/'">Back</button>
</form>
<div id="status"></div>
</section></main>
<script>
document.getElementById('deviceForm').onsubmit=function(e){
  e.preventDefault();
  var fd=new FormData(this);
  fetch('/api/device',{method:'POST',body:fd}).then(function(r){return r.json();}).then(function(j){
    var s=document.getElementById('status');
    if(j.ok){s.textContent='Saved! Returning to Home...';setTimeout(function(){location.href='/';},500);}
    else{s.textContent='Error: '+(j.error||'failed');}
  });
};
</script>
</body></html>
)rawliteral";

const char PAGE_UPDATE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1"><title>Update</title>
<style>{{__BRAND_CSS__}}</style></head><body>
<header class="top"><div class="head"><div class="brand"><img src="/logo.png" alt="Workbench"></div><div class="pill">v{{fw_version}}</div></div><div class="hero"><h1 style="width:100%;text-align:center;justify-content:center;">Firmware Update</h1><p>Upload a signed .bin image to update the gateway firmware.</p></div></header>
<main class="shell"><section class="card">
<h2>Update</h2>
<input type="file" id="fileInput" accept=".bin">
<button class="btn-nav" id="upBtn" onclick="uploadFile()">Update Firmware</button>
<button class="btn-back" onclick="location.href='/'">Back</button>
<div id="progWrap"><div id="progBar"></div></div><div id="progText">0%</div>
<div id="banner"></div>
</section></main>
<script>
function uploadFile(){
  var file=document.getElementById('fileInput').files[0];
  if(!file){document.getElementById('banner').textContent='Select a .bin file';return;}
  var btn=document.getElementById('upBtn');var wrap=document.getElementById('progWrap');
  var bar=document.getElementById('progBar');var progText=document.getElementById('progText');
  var banner=document.getElementById('banner');
  btn.disabled=true;wrap.style.display='block';progText.textContent='0%';banner.textContent='Uploading...';
  var xhr=new XMLHttpRequest();
  xhr.upload.onprogress=function(e){if(e.lengthComputable){var p=Math.round(100*e.loaded/e.total);bar.style.width=p+'%';progText.textContent=p+'%';}};
  xhr.onload=function(){
    if(xhr.status===200){try{var j=JSON.parse(xhr.responseText);if(j.ok){banner.textContent='Update complete! Rebooting ESP32...';progText.textContent='100%';}else{banner.textContent='Error: '+(j.error||'failed');btn.disabled=false;wrap.style.display='none';progText.textContent='';}}catch(e){banner.textContent='Invalid response';btn.disabled=false;wrap.style.display='none';progText.textContent='';}}
    else{banner.textContent='Error: HTTP '+xhr.status;btn.disabled=false;wrap.style.display='none';progText.textContent='';}
  };
  xhr.onerror=function(){banner.textContent='Upload failed';btn.disabled=false;wrap.style.display='none';progText.textContent='';};
  var fd=new FormData();fd.append('update',file);
  xhr.open('POST','/update?size='+encodeURIComponent(file.size),true);
  xhr.send(fd);
}
</script>
</body></html>
)rawliteral";

void WebPortal::handleLogo() {
    _server.sendHeader(F("Cache-Control"), F("public, max-age=86400"));
    _server.send_P(200, "image/png", (PGM_P)BRAND_LOGO_DATA, BRAND_LOGO_LEN);
}

void WebPortal::handleRoot() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    _server.send(200, F("text/html"), loadStyledPage(PAGE_ROOT));
}

void WebPortal::handleWifi() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    String html = loadStyledPage(PAGE_WIFI);
    _server.send(200, F("text/html"), html);
}

void WebPortal::handleServer() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    String html = loadStyledPage(PAGE_SERVER);
    html = subst(html, "srv_host", _credGetCb ? _credGetCb("srv_host").c_str() : "");
    html = subst(html, "srv_user", _credGetCb ? _credGetCb("srv_user").c_str() : "");
    html = subst(html, "srv_pass", _credGetCb ? _credGetCb("srv_pass").c_str() : "");
    _server.send(200, F("text/html"), html);
}

void WebPortal::handleDevice() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    String html = loadStyledPage(PAGE_DEVICE);
    html = subst(html, "tb_token", _credGetCb ? _credGetCb("tb_token").c_str() : "");
    html = subst(html, "tb_dev_id", _credGetCb ? _credGetCb("tb_dev_id").c_str() : "");
    _server.send(200, F("text/html"), html);
}

void WebPortal::handleUpdatePage() {
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    _server.send(200, F("text/html"), loadStyledPage(PAGE_UPDATE));
}

void WebPortal::handleIotDefault() {
    String body = F("<h2>IOT Setup</h2><p>No device module attached.</p><button class=\"btn-nav\" onclick=\"location.href='/'\">Back</button>");
    sendHtmlPage("IOT Setup", body);
}

void WebPortal::sendHtmlPage(const String& title, const String& bodyHtml) {
    String html;
    html.reserve(bodyHtml.length() + 1200);
    html += F("<!DOCTYPE html><html><head><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
    html += _portalTitle;
    html += F("</title>");
    html += loadPage((PGM_P)BRAND_CSS);
    html += F("</head><body><header class=\"top\"><div class=\"head\"><div class=\"brand\"><img src=\"/logo.png\" alt=\"Workbench\"></div><div class=\"pill\">v");
    html += _fwVersion;
    html += F("</div></div><div class=\"hero\"><h1 style=\"width:100%;text-align:center;justify-content:center;\">");
    html += _fwTitle;
    html += F("</h1></div></header><main class=\"shell\"><section class=\"card\">");
    html += bodyHtml;
    html += F("</section></main></body></html>");
    _server.sendHeader(F("Cache-Control"), F("no-store, no-cache, must-revalidate"));
    _server.send(200, F("text/html"), html);
}

// ---------------------------------------------------------------------------
// JSON API
// ---------------------------------------------------------------------------

void WebPortal::handleApiWifi() {
    if (!_server.hasArg("ssid") || _server.arg("ssid").isEmpty()) {
        sendJson(400, F("{\"ok\":false,\"error\":\"SSID missing\"}"));
        return;
    }
    if (_credSaveCb) {
        _credSaveCb("wifi_ssid", _server.arg("ssid").c_str());
        _credSaveCb("wifi_pass", _server.arg("pass").c_str());
    }
    sendJson(200, F("{\"ok\":true}"));
}

void WebPortal::handleApiServer() {
    if (_credSaveCb) {
        _credSaveCb("srv_host", _server.arg("srv_host").c_str());
        _credSaveCb("srv_user", _server.arg("srv_user").c_str());
        _credSaveCb("srv_pass", _server.arg("srv_pass").c_str());
    }
    sendJson(200, F("{\"ok\":true}"));
}

void WebPortal::handleApiDevice() {
    if (_credSaveCb) {
        _credSaveCb("tb_token", _server.arg("tb_token").c_str());
        _credSaveCb("tb_dev_id", _server.arg("tb_dev_id").c_str());
    }
    sendJson(200, F("{\"ok\":true}"));
}

void WebPortal::handleApiReboot() {
    LOG("Reboot button pressed");
    _server.send(200, F("application/json"), F("{\"ok\":true}"));
    if (_rebootCb) _rebootCb();
}

void WebPortal::handleApiFactoryReset() {
    LOG("Factory reset button pressed");
    _server.send(200, F("application/json"), F("{\"ok\":true}"));
    if (_factoryResetCb) _factoryResetCb();
}

// ---------------------------------------------------------------------------
// OTA upload
// ---------------------------------------------------------------------------

void WebPortal::handleUpdateUpload() {
    HTTPUpload& upload = _server.upload();
    switch (upload.status) {
        case UPLOAD_FILE_START:
            _updateOk = false;
            _updateError[0] = '\0';
            if (_updateBeginCb) {
                size_t totalSize = _server.hasArg("size") ? (size_t)strtoul(_server.arg("size").c_str(), nullptr, 10) : 0;
                if (!_updateBeginCb(totalSize)) {
                    snprintf(_updateError, sizeof(_updateError), "begin failed");
                }
            }
            break;
        case UPLOAD_FILE_WRITE:
            if (_updateError[0] != '\0') break; // already failed
            if (_updateWriteCb) {
                if (!_updateWriteCb(upload.buf, upload.currentSize)) {
                    snprintf(_updateError, sizeof(_updateError), "write failed");
                } else {
                    _updateOk = true;
                }
            }
            break;
        case UPLOAD_FILE_END:
            if (_updateEndCb) {
                _updateOk = _updateEndCb(true);
            }
            break;
        case UPLOAD_FILE_ABORTED:
            _updateOk = false;
            snprintf(_updateError, sizeof(_updateError), "aborted");
            break;
    }
}

void WebPortal::handleUpdateComplete() {
    if (!_updateOk) {
        String body = F("{\"ok\":false,\"error\":\"");
        body += _updateError[0] ? _updateError : "no data";
        body += F("\"}");
        sendJson(400, body);
        return;
    }
    sendJson(200, F("{\"ok\":true}"));
}

void WebPortal::handleNotFound() {
    if (_portalActive) {
        _server.sendHeader(F("Location"), F("http://192.168.4.1/"));
        _server.send(302, F("text/plain"), F(""));
    } else {
        _server.send(404, F("text/plain"), F("Not found"));
    }
}

void WebPortal::begin() {
    WebPortalConfig cfg;
    cfg.apSsid = AP_SSID;
    cfg.apPassword = AP_PASSWORD;
    cfg.port = 80;
    cfg.portalTitle = PORTAL_TITLE;
    cfg.fwTitle = FW_TITLE;
    cfg.fwVersion = FW_VERSION;
    begin(cfg);
}
