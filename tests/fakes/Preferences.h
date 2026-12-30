// Zastępstwo pamięci ustawień na czas testów.
#pragma once
#include "Arduino.h"
inline std::vector<uint8_t> nvs;
struct Preferences {
    bool begin(const char*,bool) { return true; }
    size_t getBytesLength(const char*) { return nvs.size(); }
    size_t getBytes(const char*,void* p,size_t n) { memcpy(p,nvs.data(),n); return n; }
    size_t putBytes(const char*,const void* p,size_t n) {
        auto b=static_cast<const uint8_t*>(p);
        nvs.assign(b,b+n);
        return n;
    }
    void remove(const char*) { nvs.clear(); }
};
