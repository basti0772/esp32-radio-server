#pragma once
#include "RadioBrowserClient.h"
#include "StreamUrl.h"
#include <cstring>

namespace display {
// SqueezePlay can forward artwork addresses to an external resizer.
// Only use public-looking, plain image paths from the directory.
inline bool usableIcon(const char* url) {
    streamurl::ParsedUrl parsed;
    if (!url || !*url || std::strpbrk(url,"?#@\\|%") ||
        !streamurl::parseStreamUrl(url,parsed) || parsed.hasUserinfo ||
        parsed.explicitPort) return false;
    const auto* dot=std::strrchr(parsed.host,'.');
    if (!dot || dot==parsed.host || !dot[1]) return false;
    std::string suffix;
    for (const char* p=dot+1;*p;++p) {
        if (*p>='a' && *p<='z') suffix+=*p;
        else if (*p>='A' && *p<='Z') suffix+=char(*p+32);
        else return false;
    }
    return suffix!="local" && suffix!="localhost" && suffix!="lan" &&
           suffix!="internal" && suffix!="arpa" && suffix!="home";
}

inline std::string directoryInfo(const rb::Station& row) {
    std::string info=row.country;
    if (*row.genre) {
        if (!info.empty()) info+=" · ";
        info+=row.genre;
    }
    return info;
}

inline std::string details(const std::string& title, const char* name,
                           const std::string& info, bool favorite,
                           char format, unsigned rate) {
    std::string line;
    auto add=[&](const std::string& field) {
        if (field.empty()) return;
        if (!line.empty()) line+=" · ";
        line+=field;
    };
    if (favorite) add("Favorit");
    if (name && title!=name) add(name);
    add(info);
    if (format=='m') add("MP3");
    if (format=='a') add("AAC");
    if (rate) add(std::to_string(rate)+" kbit/s");
    return line;
}
}
