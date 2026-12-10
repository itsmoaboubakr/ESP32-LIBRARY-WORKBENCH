#pragma once

#include <Update.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <functional>
#include <esp_task_wdt.h>
#include <mbedtls/sha256.h>

// Logging tag
namespace ota_ns { static constexpr const char* TAG = "ota"; }
#define LOG_OTA(fmt, ...) do { Serial.printf("[%s] " fmt "\n", ota_ns::TAG, ##__VA_ARGS__); } while(0)

enum class OtaState {
    IDLE,
    DOWNLOADING,
    FINISHED,
    FAILED
};

class OTAUpdater {
public:
    OTAUpdater();
    ~OTAUpdater();

    // Web OTA upload interface
    bool beginWebUpdate(size_t size);
    bool writeWebUpdateChunk(uint8_t* data, size_t len);
    bool endWebUpdate(bool success);

    // Queue HTTP/HTTPS download update
    bool queueHttpUpdate(const char* url, const char* checksum = nullptr, const char* checksumAlgo = nullptr);

    // Progress callback: written bytes, total bytes, finished flag, success flag
    using ProgressCallback = std::function<void(size_t written, size_t total, bool finished, bool success)>;
    void setProgressCallback(ProgressCallback cb) { _progressCb = std::move(cb); }

    void setRebootCallback(std::function<void()> cb) { _rebootCb = std::move(cb); }
    void setFeedWatchdogCallback(std::function<void()> cb) { _feedWatchdogCb = std::move(cb); }
    bool isUpdating() const { return _state == OtaState::DOWNLOADING; }
    void loop();

private:
    OtaState _state;
    char _url[256];
    char _checksum[65];
    char _checksumAlgo[24];
    std::function<void()> _rebootCb;
    std::function<void()> _feedWatchdogCb;
    ProgressCallback _progressCb;
    size_t _totalBytes;
    size_t _writtenBytes;
    mbedtls_sha256_context _sha256Ctx;
    unsigned long _lastDataMs;

    void printSerialProgress(size_t written, size_t total);
};
