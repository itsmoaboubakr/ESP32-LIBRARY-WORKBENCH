#pragma once

#include <Preferences.h>

// Logging tag for this driver
namespace nvs_ns { static constexpr const char* TAG = "nvs"; }
#define LOG_NVS(fmt, ...) do { Serial.printf("[%s] " fmt "\n", nvs_ns::TAG, ##__VA_ARGS__); } while(0)

class CredentialStorage {
public:
    CredentialStorage();
    ~CredentialStorage();

    // Get a string from NVS (max_len includes null terminator)
    bool getString(const char* key, char* out, size_t max_len);
    // Set a string in NVS
    bool setString(const char* key, const char* value);
    // Typed helpers
    int32_t getInt32(const char* key, int32_t defaultVal = 0);
    bool setInt32(const char* key, int32_t value);
    float getFloat(const char* key, float defaultVal = 0.0f);
    bool setFloat(const char* key, float value);
    bool getBool(const char* key, bool defaultVal = false);
    bool setBool(const char* key, bool value);
    // Clear all stored keys
    void clearAll();

private:
    Preferences _prefs;
};
