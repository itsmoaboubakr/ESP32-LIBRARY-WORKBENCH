#include "OTAUpdater.h"
#include <WiFiClient.h>

#define LOG LOG_OTA

OTAUpdater::OTAUpdater() : _state(OtaState::IDLE) {
    _url[0] = '\0';
}

OTAUpdater::~OTAUpdater() {}

bool OTAUpdater::beginWebUpdate(size_t size) {
    LOG("Beginning Web OTA update, size %u", (unsigned int)size);
    if (!Update.begin(size)) {
        LOG("Update.begin failed: %s", Update.errorString());
        return false;
    }
    return true;
}

bool OTAUpdater::writeWebUpdateChunk(uint8_t* data, size_t len) {
    if (Update.write(data, len) != len) {
        LOG("Update.write failed");
        return false;
    }
    return true;
}

bool OTAUpdater::endWebUpdate(bool success) {
    if (Update.end(success)) {
        LOG("Update finished successfully");
        return true;
    } else {
        LOG("Update failed: %s", Update.errorString());
        return false;
    }
}

bool OTAUpdater::queueHttpUpdate(const char* url) {
    if (!url || strlen(url) >= sizeof(_url)) return false;
    strncpy(_url, url, sizeof(_url) - 1);
    _url[sizeof(_url) - 1] = '\0';
    _state = OtaState::DOWNLOADING;
    LOG("Queued HTTP update from %s", _url);
    return true;
}

void OTAUpdater::loop() {
    if (_state == OtaState::DOWNLOADING) {
        LOG("Starting HTTP OTA download from %s", _url);
        HTTPClient http;
        http.begin(_url);
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
            int len = http.getSize();
            if (beginWebUpdate(len)) {
                WiFiClient* stream = http.getStreamPtr();
                uint8_t buff[512];
                int written = 0;
                while (http.connected() && (len > 0 || len == -1)) {
                    size_t size = stream->available();
                    if (size) {
                        int c = stream->readBytes(buff, ((size > sizeof(buff)) ? sizeof(buff) : size));
                        writeWebUpdateChunk(buff, c);
                        written += c;
                        if (len > 0) len -= c;
                    }
                    yield();
                }
                endWebUpdate(true);
                _state = OtaState::FINISHED;
            } else {
                _state = OtaState::FAILED;
            }
        } else {
            LOG("HTTP GET failed code %d", code);
            _state = OtaState::FAILED;
        }
        http.end();
    }
}
