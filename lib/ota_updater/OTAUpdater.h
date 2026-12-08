#pragma once

#include <Update.h>
#include <HTTPClient.h>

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
    bool queueHttpUpdate(const char* url);

    void loop();

private:
    OtaState _state;
    char _url[256];
};
