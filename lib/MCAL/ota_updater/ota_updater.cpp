#include "ota_updater.h"
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>
#include <mbedtls/sha256.h>

#define LOG LOG_OTA

OTAUpdater::OTAUpdater() : _state(OtaState::IDLE), _totalBytes(0), _writtenBytes(0), _lastDataMs(0) {
    _url[0] = '\0';
    _checksum[0] = '\0';
    _checksumAlgo[0] = '\0';
    mbedtls_sha256_init(&_sha256Ctx);
}

OTAUpdater::~OTAUpdater() {}

bool OTAUpdater::beginWebUpdate(size_t contentLength) {
    if (contentLength == 0) {
        LOG("Error: missing firmware size");
        return false;
    }
    _totalBytes = contentLength;
    _writtenBytes = 0;
    _lastDataMs = millis();
    if (!Update.begin(contentLength, U_FLASH)) {
        LOG("Update.begin failed: %s", Update.errorString());
        return false;
    }
    mbedtls_sha256_starts(&_sha256Ctx, 0);
    LOG("Beginning Web OTA update, size=%u", (unsigned int)contentLength);
    return true;
}

bool OTAUpdater::writeWebUpdateChunk(uint8_t* data, size_t len) {
    if (Update.write(data, len) != len) {
        LOG("Update.write failed");
        return false;
    }
    _writtenBytes = Update.progress();
    _lastDataMs = millis();
    mbedtls_sha256_update(&_sha256Ctx, data, len);
    printSerialProgress(_writtenBytes, _totalBytes);
    if (_progressCb && _totalBytes > 0) {
        _progressCb(_writtenBytes, _totalBytes, false, true);
    }
    return true;
}

bool OTAUpdater::endWebUpdate(bool success) {
    bool complete = (_writtenBytes == _totalBytes);

    if (success && complete && _checksum[0] != '\0' && strcasecmp(_checksumAlgo, "SHA256") == 0) {
        unsigned char hash[32];
        mbedtls_sha256_finish(&_sha256Ctx, hash);
        char hex[65];
        for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", hash[i]);
        hex[64] = '\0';
        if (strcasecmp(hex, _checksum) != 0) {
            LOG("SHA256 mismatch! expected=%s actual=%s", _checksum, hex);
            Update.abort();
            _state = OtaState::FAILED;
            return false;
        }
        LOG("SHA256 verified");
    }

    if (Update.end(success && complete)) {
        LOG("Update finished successfully");
        if (success && complete && _rebootCb) {
            _rebootCb();
        }
        if (_progressCb) {
            _progressCb(Update.size(), Update.size(), true, success && complete);
        }
        return true;
    } else {
        LOG("Update failed: %s", Update.errorString());
        if (_progressCb) {
            _progressCb(Update.progress(), Update.size(), true, false);
        }
        return false;
    }
}

bool OTAUpdater::queueHttpUpdate(const char* url, const char* checksum, const char* checksumAlgo) {
    if (!url || strlen(url) >= sizeof(_url)) return false;
    strncpy(_url, url, sizeof(_url) - 1);
    _url[sizeof(_url) - 1] = '\0';
    if (checksum) {
        strncpy(_checksum, checksum, sizeof(_checksum) - 1);
        _checksum[sizeof(_checksum) - 1] = '\0';
    } else {
        _checksum[0] = '\0';
    }
    if (checksumAlgo) {
        strncpy(_checksumAlgo, checksumAlgo, sizeof(_checksumAlgo) - 1);
        _checksumAlgo[sizeof(_checksumAlgo) - 1] = '\0';
    } else {
        _checksumAlgo[0] = '\0';
    }
    _state = OtaState::DOWNLOADING;
    LOG("Queued HTTP update from %s", _url);
    return true;
}

void OTAUpdater::loop() {
    // Wi-Fi modem sleep toggle during active updates
    static bool otaSleepDisabled = false;
    if (_state == OtaState::DOWNLOADING && !otaSleepDisabled) {
        WiFi.setSleep(false);
        otaSleepDisabled = true;
    } else if (_state != OtaState::DOWNLOADING && otaSleepDisabled) {
        WiFi.setSleep(true);
        otaSleepDisabled = false;
    }
    if (_state != OtaState::DOWNLOADING) return;

    LOG("Starting HTTP GET: %s", _url);

    char finalUrl[256];
    strlcpy(finalUrl, _url, sizeof(finalUrl));

    bool done = false;
    while (!done) {
        bool isHttps = (strncasecmp(finalUrl, "https://", 8) == 0);

        HTTPClient http;
        if (isHttps) {
            WiFiClientSecure secureClient;
            secureClient.setInsecure();
            secureClient.setTimeout(15000);
            secureClient.setNoDelay(true);
            http.setConnectTimeout(15000);
            http.setTimeout(15000);
            http.useHTTP10(true);
            LOG("Free heap before TLS: %u", (unsigned int)ESP.getFreeHeap());
            http.begin(secureClient, finalUrl);

            // Feed WDT and extend timeout for TLS handshake
            esp_task_wdt_reset();
            if (_feedWatchdogCb) _feedWatchdogCb();
            esp_task_wdt_config_t wdtCfg = { .timeout_ms = 30000, .idle_core_mask = 0, .trigger_panic = true };
            esp_task_wdt_reconfigure(&wdtCfg);

            int code = http.GET();

            // Restore normal watchdog timeout (original 30s)
            esp_task_wdt_config_t wdtCfgNormal = { .timeout_ms = 30000, .idle_core_mask = 0, .trigger_panic = true };
            esp_task_wdt_reconfigure(&wdtCfgNormal);

            int len = http.getSize();
            LOG("HTTP GET status=%d len=%d", code, len);

            if (code == HTTP_CODE_MOVED_PERMANENTLY || code == HTTP_CODE_FOUND) {
                String location = http.getLocation();
                LOG("Redirecting -> %s", location.c_str());
                strlcpy(finalUrl, location.c_str(), sizeof(finalUrl));
                http.end();
                secureClient.stop();
                continue;
            }

            if (code != HTTP_CODE_OK) {
                LOG("HTTP GET failed code %d", code);
                _state = OtaState::FAILED;
                http.end();
                secureClient.stop();
                done = true;
                break;
            }

            if (beginWebUpdate(len)) {
                WiFiClient* stream = http.getStreamPtr();
                uint8_t buff[4096];
                int remaining = len;
                while (http.connected() && (remaining > 0 || remaining == -1)) {
                    if (millis() - _lastDataMs > 10000) {
                        LOG("OTA download stall!");
                        _state = OtaState::FAILED;
                        http.end();
                        secureClient.stop();
                        done = true;
                        break;
                    }
                    esp_task_wdt_reset();
                    if (_feedWatchdogCb) _feedWatchdogCb();
                    size_t avail = (size_t)stream->available();
                    size_t toRead = avail > 0 ? (avail > sizeof(buff) ? sizeof(buff) : avail) : sizeof(buff);
                    size_t bytesRead = stream->readBytes(buff, toRead);
                    if (bytesRead > 0) {
                        _lastDataMs = millis();
                        writeWebUpdateChunk(buff, bytesRead);
                        if (remaining > 0) remaining -= (int)bytesRead;
                    }
                    yield();
                }
                if (_state != OtaState::FAILED) {
                    bool complete = (len > 0) ? (_writtenBytes == (size_t)len) : (_writtenBytes > 0);
                    endWebUpdate(complete);
                    _state = complete ? OtaState::FINISHED : OtaState::FAILED;
                }
            } else {
                _state = OtaState::FAILED;
            }

            http.end();
            secureClient.stop();
            done = true;
        } else {
            WiFiClient plainClient;
            plainClient.setNoDelay(true);
            http.begin(plainClient, finalUrl);

            esp_task_wdt_reset();
            if (_feedWatchdogCb) _feedWatchdogCb();

            int code = http.GET();
            int len = http.getSize();
            LOG("HTTP GET status=%d len=%d", code, len);

            if (code == HTTP_CODE_MOVED_PERMANENTLY || code == HTTP_CODE_FOUND) {
                String location = http.getLocation();
                LOG("Redirecting -> %s", location.c_str());
                strlcpy(finalUrl, location.c_str(), sizeof(finalUrl));
                http.end();
                plainClient.stop();
                continue;
            }

            if (code != HTTP_CODE_OK) {
                LOG("HTTP GET failed code %d", code);
                _state = OtaState::FAILED;
                http.end();
                plainClient.stop();
                done = true;
                break;
            }

            if (beginWebUpdate(len)) {
                WiFiClient* stream = http.getStreamPtr();
                uint8_t buff[4096];
                int remaining = len;
                while (http.connected() && (remaining > 0 || remaining == -1)) {
                    if (millis() - _lastDataMs > 10000) {
                        LOG("OTA download stall!");
                        _state = OtaState::FAILED;
                        http.end();
                        plainClient.stop();
                        done = true;
                        break;
                    }
                    esp_task_wdt_reset();
                    if (_feedWatchdogCb) _feedWatchdogCb();
                    size_t avail = (size_t)stream->available();
                    size_t toRead = avail > 0 ? (avail > sizeof(buff) ? sizeof(buff) : avail) : sizeof(buff);
                    size_t bytesRead = stream->readBytes(buff, toRead);
                    if (bytesRead > 0) {
                        _lastDataMs = millis();
                        writeWebUpdateChunk(buff, bytesRead);
                        if (remaining > 0) remaining -= (int)bytesRead;
                    }
                    yield();
                }
                if (_state != OtaState::FAILED) {
                    bool complete = (len > 0) ? (_writtenBytes == (size_t)len) : (_writtenBytes > 0);
                    endWebUpdate(complete);
                    _state = complete ? OtaState::FINISHED : OtaState::FAILED;
                }
            } else {
                _state = OtaState::FAILED;
            }

            http.end();
            plainClient.stop();
            done = true;
        }
    }
}

void OTAUpdater::printSerialProgress(size_t written, size_t total) {
    static unsigned long lastPrint = 0;
    static int lastPercent = -1;
    unsigned long now = millis();
    int percent = (int)((written * 100) / total);
    if (percent < 100 && percent - lastPercent < 5 && now - lastPrint < 300) return;
    if (percent == lastPercent && now - lastPrint < 300) return;
    lastPrint = now;
    lastPercent = percent;
    const int barWidth = 20;
    int filled = (percent * barWidth) / 100;
    char bar[barWidth + 1];
    for (int i = 0; i < barWidth; i++) {
        bar[i] = (i < filled) ? '=' : ' ';
    }
    bar[barWidth] = '\0';
    Serial.printf("\r[%s] %3d%% (%u/%u bytes)", bar, percent, (unsigned int)written, (unsigned int)total);
    if (percent >= 100) {
        Serial.println();
    }
}
