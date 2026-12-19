#pragma once
#include <cstddef>
#include <cstring>

namespace wificonfig {
// Feste, versionierte NVS-Daten ohne Zeiger. Keine Log- oder Abfragefelder.
struct Profile {
    char ssid[33]{};
    char password[65]{};
};

inline void wipe(void* data, size_t length) {
    volatile unsigned char* p=static_cast<volatile unsigned char*>(data);
    while(length--) *p++=0;
}

inline bool valid(const Profile& v) {
    if (!v.ssid[0] || v.ssid[32] || v.password[64]) return false;
    const size_t n=std::strlen(v.password);
    if (n<8 || n>63) return false;
    for(const char* p=v.ssid; *p; ++p)
        if (static_cast<unsigned char>(*p)<32 || *p==127) return false;
    for(const char* p=v.password; *p; ++p)
        if (static_cast<unsigned char>(*p)<32 || *p==127) return false;
    return true;
}

inline void space(const char*& p) { while(*p==' ' || *p=='\t') ++p; }

// SCPI: zwei Anfuehrungszeichen innerhalb des Felds stehen fuer eines.
inline bool field(const char*& p, char* out, size_t capacity) {
    space(p);
    if (*p!='"') return false;
    ++p;
    while (*p) {
        char c=*p++;
        if (c=='"') {
            if (*p!='"') { *out=0; space(p); return true; }
            ++p;
        }
        if (capacity<=1) return false;
        *out++=c;
        --capacity;
    }
    return false;
}

inline bool parse(const char* p, Profile& v) {
    v=Profile{};
    if (p && field(p,v.ssid,sizeof(v.ssid)) && *p==',' &&
        (++p,field(p,v.password,sizeof(v.password))) && !*p && valid(v)) return true;
    wipe(&v,sizeof(v));
    return false;
}
} // namespace wificonfig
