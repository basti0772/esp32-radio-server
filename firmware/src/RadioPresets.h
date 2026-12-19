#pragma once
#include "RadioBrowserMenu.h"
#include <cstring>

namespace presets {
inline char keyOf(const std::string& value, bool recall) {
    if (recall && (value.size()!=15 || value.compare(0,7,"preset_") ||
                   value.compare(8,7,".single"))) return 0;
    if (!recall && value.size()!=1) return 0;
    const char key=value[recall ? 7 : 0];
    return key>='1' && key<='6' ? key : 0;
}

// NVS v1: local ID only, or an independent snapshot of a playable stream.
struct Slot {
    char id[32];
    char name[96];
    char url[320];
    char format;

    bool online(const char* title, const char* address, char fmt) {
        if (!*title || !*address || std::strlen(title)>=sizeof(name) ||
            std::strlen(address)>=sizeof(url) || (fmt!='a' && fmt!='m')) return false;
        std::strcpy(name,title);
        std::strcpy(url,address);
        format=fmt;
        return true;
    }
    bool restore(rb::Station& row) const {
        if (*id || !*name || name[sizeof(name)-1] || url[sizeof(url)-1] ||
            (format!='a' && format!='m')) return false;
        row={};
        std::strcpy(row.name,name);
        std::strcpy(row.url,url);
        std::strcpy(row.codec,format=='a' ? "AAC" : "MP3");
        return rb::formatOf(row)==format;
    }
};

inline void appendStatus(std::string& data, unsigned mask) {
    data.pop_back();
    data += ",\"preset_loop\":[";
    for (unsigned i=0;i<10;++i) {
        if (i) data+=',';
        data += (i<6 && (mask & (1u<<i))) ? '1' : '0';
    }
    data += "]}";
}
}
