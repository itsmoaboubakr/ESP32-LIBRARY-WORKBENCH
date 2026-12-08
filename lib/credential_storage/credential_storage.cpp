#include "CredentialStorage.h"
#include <cstring>

#define LOG LOG_NVS

CredentialStorage::CredentialStorage() {
    // Preferences are opened in begin; nothing here
}

CredentialStorage::~CredentialStorage() {
    _prefs.end();
}

bool CredentialStorage::getString(const char* key, char* out, size_t max_len) {
    if (!_prefs.begin("esp_cfg", false)) {
        LOG("Failed to begin NVS for get");
        return false;
    }
    if (!_prefs.isKey(key)) {
        LOG("Key %s not found", key);
        _prefs.end();
        return false;
    }
    String val = _prefs.getString(key, "");
    _prefs.end();
    if (val.length() + 1 > max_len) {
        LOG("Buffer too small for key %s", key);
        return false;
    }
    strncpy(out, val.c_str(), max_len);
    out[max_len - 1] = '\0';
    return true;
}

bool CredentialStorage::setString(const char* key, const char* value) {
    if (!_prefs.begin("esp_cfg", false)) {
        LOG("Failed to begin NVS for set");
        return false;
    }
    bool ok = _prefs.putString(key, value);
    _prefs.end();
    LOG("Set %s = %s", key, ok ? "OK" : "FAIL");
    return ok;
}

void CredentialStorage::clearAll() {
    if (_prefs.begin("esp_cfg", false)) {
        _prefs.clear();
        _prefs.end();
        LOG("All NVS keys cleared");
    }
}
