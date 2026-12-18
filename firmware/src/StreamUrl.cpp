#include "StreamUrl.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace streamurl {
namespace {

bool copyBounded(char* dst, size_t cap, const char* src, size_t len) {
    if (len + 1 > cap) return false;
    std::memcpy(dst, src, len);
    dst[len] = '\0';
    return true;
}

char lower(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

bool startsWithIgnoreCase(const char* s, const char* prefix) {
    while (*prefix != '\0') {
        if (*s == '\0' || lower(*s) != lower(*prefix)) return false;
        ++s;
        ++prefix;
    }
    return true;
}

bool hasBadChars(const char* s, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c <= ' ' || c == 0x7f) return true;
    }
    return false;
}

int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

}  // namespace

bool parseStreamUrl(const char* url, ParsedUrl& out) {
    out = ParsedUrl{};
    if (url == nullptr) return false;
    while (*url == ' ' || *url == '\t') ++url;  // fuehrende Leerzeichen
    size_t urlLen = std::strlen(url);
    while (urlLen > 0 && (url[urlLen - 1] == ' ' || url[urlLen - 1] == '\t' ||
                          url[urlLen - 1] == '\r')) {
        --urlLen;
    }
    if (urlLen == 0 || hasBadChars(url, urlLen)) return false;

    const char* rest = nullptr;
    bool https = false;
    if (startsWithIgnoreCase(url, "http://")) {
        rest = url + 7;
    } else if (startsWithIgnoreCase(url, "https://")) {
        rest = url + 8;
        https = true;
    } else {
        return false;
    }
    out.https = https;
    out.port = https ? 443 : 80;

    // authority = bis '/', '?' oder '#'
    size_t authLen = 0;
    while (rest[authLen] != '\0' && rest[authLen] != '/' &&
           rest[authLen] != '?' && rest[authLen] != '#') {
        ++authLen;
    }
    if (authLen == 0) return false;

    const char* hostPort = rest;
    size_t hostPortLen = authLen;
    // userinfo: bis zum letzten '@' in der Authority
    const char* at = nullptr;
    for (size_t i = 0; i < authLen; ++i) {
        if (rest[i] == '@') at = rest + i;
    }
    if (at != nullptr) {
        const size_t uiLen = static_cast<size_t>(at - rest);
        if (uiLen == 0 || !copyBounded(out.userinfo, sizeof(out.userinfo),
                                       rest, uiLen)) {
            return false;
        }
        out.hasUserinfo = true;
        hostPort = at + 1;
        hostPortLen = authLen - uiLen - 1;
    }
    if (hostPortLen == 0 || hostPort[0] == '[') return false;  // kein IPv6

    // Port: letztes ':' in hostPort, danach nur Ziffern.
    size_t colonPos = hostPortLen;  // npos-Ersatz
    for (size_t i = 0; i < hostPortLen; ++i) {
        if (hostPort[i] == ':') colonPos = i;
    }
    size_t hostLen = hostPortLen;
    if (colonPos != hostPortLen) {
        if (colonPos + 1 >= hostPortLen) return false;  // ':' ohne Ziffern
        uint32_t port = 0;
        for (size_t i = colonPos + 1; i < hostPortLen; ++i) {
            const char c = hostPort[i];
            if (c < '0' || c > '9') return false;
            port = port * 10 + static_cast<uint32_t>(c - '0');
            if (port > 65535) return false;
        }
        if (port == 0) return false;
        out.port = static_cast<uint16_t>(port);
        out.explicitPort = true;
        hostLen = colonPos;
    }
    if (hostLen == 0 ||
        !copyBounded(out.host, sizeof(out.host), hostPort, hostLen)) {
        return false;
    }
    for (size_t i = 0; i < hostLen; ++i) {
        const char c = out.host[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '.' || c == '-' ||
                        c == '_';
        if (!ok) return false;
    }

    // Pfad: ab '/' (oder '?' -> "/" + Query), '#fragment' abschneiden.
    const char* pathSrc = rest + authLen;
    size_t pathLen = 0;
    while (pathSrc[pathLen] != '\0' && pathSrc[pathLen] != '#') ++pathLen;
    if (pathLen == 0) {
        out.path[0] = '/';
        out.path[1] = '\0';
    } else if (pathSrc[0] == '?') {
        if (pathLen + 2 > sizeof(out.path)) return false;
        out.path[0] = '/';
        std::memcpy(out.path + 1, pathSrc, pathLen);
        out.path[pathLen + 1] = '\0';
    } else {
        if (!copyBounded(out.path, sizeof(out.path), pathSrc, pathLen)) {
            return false;
        }
    }
    out.valid = true;
    return true;
}

size_t formatStreamUrl(const ParsedUrl& url, char* out, size_t outCap) {
    if (!url.valid || out == nullptr || outCap == 0) return 0;
    char authority[kMaxHost + kMaxUserinfo + 16];
    size_t aLen = 0;
    if (url.hasUserinfo) {
        std::memcpy(authority, url.userinfo, std::strlen(url.userinfo));
        aLen = std::strlen(url.userinfo);
        authority[aLen++] = '@';
    }
    std::memcpy(authority + aLen, url.host, std::strlen(url.host));
    aLen += std::strlen(url.host);
    const uint16_t defPort = url.https ? 443 : 80;
    if (url.port != defPort) {
        char portStr[8];
        size_t p = 0;
        uint16_t v = url.port;
        char rev[6];
        size_t r = 0;
        while (v > 0) {
            rev[r++] = static_cast<char>('0' + (v % 10));
            v /= 10;
        }
        while (r > 0) portStr[p++] = rev[--r];
        portStr[p] = '\0';
        authority[aLen++] = ':';
        std::memcpy(authority + aLen, portStr, p);
        aLen += p;
    }
    authority[aLen] = '\0';
    const char* scheme = url.https ? "https://" : "http://";
    size_t o = 0;
    for (const char* s = scheme; *s != '\0'; ++s) {
        if (o + 1 >= outCap) return 0;
        out[o++] = *s;
    }
    for (size_t i = 0; i < aLen; ++i) {
        if (o + 1 >= outCap) return 0;
        out[o++] = authority[i];
    }
    for (size_t i = 0; url.path[i] != '\0'; ++i) {
        if (o + 1 >= outCap) return 0;
        out[o++] = url.path[i];
    }
    out[o] = '\0';
    return o;
}

char inferFormatFromUrl(const char* url, char fallback) {
    if (url == nullptr || url[0] == '\0') return fallback;
    for (size_t i = 0; url[i] != '\0'; ++i) {
        if (lower(url[i]) == 'a' && lower(url[i + 1]) == 'a' &&
            lower(url[i + 2]) == 'c') {
            return 'a';
        }
    }
    return 'm';
}

bool parseIpv4Literal(const char* host, uint8_t ipOut[4]) {
    if (host == nullptr || ipOut == nullptr) return false;
    size_t part = 0;
    uint32_t value = 0;
    bool anyDigit = false;
    bool seenDot = false;
    for (size_t i = 0;; ++i) {
        const char c = host[i];
        if (c == '.' || c == '\0') {
            if (!anyDigit || part >= 4 || value > 255) return false;
            ipOut[part++] = static_cast<uint8_t>(value);
            value = 0;
            anyDigit = false;
            if (c == '\0') break;
            seenDot = true;
            continue;
        }
        if (c < '0' || c > '9') return false;
        anyDigit = true;
        value = value * 10 + static_cast<uint32_t>(c - '0');
        if (value > 255) return false;
    }
    return seenDot && part == 4;
}

bool base64Encode(const uint8_t* data, size_t len, char* out, size_t outCap) {
    if (data == nullptr || out == nullptr) return false;
    static const char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const size_t need = ((len + 2) / 3) * 4 + 1;
    if (need > outCap) return false;
    size_t o = 0;
    for (size_t i = 0; i < len; i += 3) {
        const size_t rem = len - i;
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (rem > 1) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        if (rem > 2) v |= data[i + 2];
        out[o++] = kAlphabet[(v >> 18) & 63];
        out[o++] = kAlphabet[(v >> 12) & 63];
        out[o++] = rem > 1 ? kAlphabet[(v >> 6) & 63] : '=';
        out[o++] = rem > 2 ? kAlphabet[v & 63] : '=';
    }
    out[o] = '\0';
    return true;
}

bool buildHttpRequest(const ParsedUrl& url, const char* userAgent, char* out,
                      size_t outCap, size_t& outLen) {
    outLen = 0;
    if (!url.valid || out == nullptr || userAgent == nullptr) return false;
    if (std::strlen(userAgent) == 0) return false;

    char authLine[128] = {0};
    if (url.hasUserinfo) {
        char b64[96];
        if (!base64Encode(reinterpret_cast<const uint8_t*>(url.userinfo),
                          std::strlen(url.userinfo), b64, sizeof(b64))) {
            return false;
        }
        std::snprintf(authLine, sizeof(authLine), "Authorization: Basic %s\r\n",
                      b64);
    }
    const uint16_t defPort = url.https ? 443 : 80;
    char hostHeader[kMaxHost + 8];
    if (url.port != defPort) {
        std::snprintf(hostHeader, sizeof(hostHeader), "%s:%u", url.host,
                      static_cast<unsigned>(url.port));
    } else {
        std::snprintf(hostHeader, sizeof(hostHeader), "%s", url.host);
    }

    // Messform (Sequenz-Spezifikation §3.2), Zeilen mit CRLF.
    const int n = std::snprintf(
        out, outCap,
        "GET %s HTTP/1.0\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: close\r\n"
        "Accept: */*\r\n"
        "Host: %s\r\n"
        "%s"
        "Range: bytes=0-\r\n"
        "User-Agent: %s\r\n"
        "Icy-MetaData: 1\r\n"
        "\r\n",
        url.path, hostHeader, authLine, userAgent);
    if (n < 0 || static_cast<size_t>(n) >= outCap) return false;
    outLen = static_cast<size_t>(n);
    return true;
}

bool resolveLocation(const ParsedUrl& base, const char* location,
                     ParsedUrl& out) {
    out = ParsedUrl{};
    if (!base.valid || location == nullptr) return false;
    while (*location == ' ' || *location == '\t') ++location;
    size_t locLen = std::strlen(location);
    while (locLen > 0 && (location[locLen - 1] == ' ' ||
                          location[locLen - 1] == '\t' ||
                          location[locLen - 1] == '\r' ||
                          location[locLen - 1] == '\n')) {
        --locLen;
    }
    if (locLen == 0 || locLen >= kMaxUrl) return false;
    char loc[kMaxUrl];
    std::memcpy(loc, location, locLen);
    loc[locLen] = '\0';
    if (hasBadChars(loc, locLen)) return false;

    // Absolut oder protokollrelativ: direkt parsen.
    if (startsWithIgnoreCase(loc, "http://") ||
        startsWithIgnoreCase(loc, "https://")) {
        return parseStreamUrl(loc, out);
    }
    if (loc[0] == '/' && loc[1] == '/') {
        char full[kMaxUrl];
        const char* scheme = base.https ? "https:" : "http:";
        if (std::strlen(scheme) + locLen + 1 > sizeof(full)) return false;
        std::strcpy(full, scheme);
        std::strcat(full, loc);
        return parseStreamUrl(full, out);
    }

    out = base;
    out.hasUserinfo = false;  // Redirects ohne Userinfo (Status-3b-Minimum)
    out.userinfo[0] = '\0';
    if (loc[0] == '/') {
        return copyBounded(out.path, sizeof(out.path), loc, locLen) &&
               (out.valid = true);
    }
    if (loc[0] == '?') {
        // Gleiche Basis-Pfad ohne alte Query, neue Query anhaengen.
        char basePath[kMaxPath];
        std::strncpy(basePath, base.path, sizeof(basePath) - 1);
        basePath[sizeof(basePath) - 1] = '\0';
        char* q = std::strchr(basePath, '?');
        if (q != nullptr) *q = '\0';
        const size_t bl = std::strlen(basePath);
        if (bl + locLen + 1 > sizeof(out.path)) return false;
        std::memcpy(out.path, basePath, bl);
        std::memcpy(out.path + bl, loc, locLen + 1);
        out.valid = true;
        return true;
    }
    // Relativ: gegen das Verzeichnis der Basis (bis letztes '/').
    const char* lastSlash = nullptr;
    // Query der Basis ignorieren; loc kann selbst Query enthalten.
    size_t basePathLen = 0;
    while (base.path[basePathLen] != '\0' && base.path[basePathLen] != '?') {
        if (base.path[basePathLen] == '/') lastSlash = base.path + basePathLen;
        ++basePathLen;
    }
    if (lastSlash == nullptr) return false;
    const size_t dirLen = static_cast<size_t>(lastSlash - base.path) + 1;
    if (dirLen + locLen + 1 > sizeof(out.path)) return false;
    std::memcpy(out.path, base.path, dirLen);
    std::memcpy(out.path + dirLen, loc, locLen + 1);
    out.valid = true;
    return true;
}

bool urlDecodeComponent(const char* in, size_t inLen, char* out, size_t outCap,
                        size_t& outLen) {
    outLen = 0;
    if (in == nullptr || out == nullptr || outCap == 0) return false;
    size_t o = 0;
    for (size_t i = 0; i < inLen; ++i) {
        char decoded = in[i];
        if (decoded == '+') {
            decoded = ' ';
        } else if (decoded == '%') {
            if (i + 2 >= inLen) return false;
            const int hi = hexVal(in[i + 1]);
            const int lo = hexVal(in[i + 2]);
            if (hi < 0 || lo < 0) return false;
            decoded = static_cast<char>((hi << 4) | lo);
            i += 2;
        }
        if (o + 1 >= outCap) return false;
        out[o++] = decoded;
    }
    out[o] = '\0';
    outLen = o;
    return true;
}

bool extractQueryParam(const char* query, const char* key, char* out,
                       size_t outCap) {
    if (out != nullptr && outCap > 0) out[0] = '\0';
    if (query == nullptr || key == nullptr || out == nullptr || outCap == 0) {
        return false;
    }
    const size_t keyLen = std::strlen(key);
    const char* p = query;
    while (*p != '\0') {
        const char* eq = std::strchr(p, '=');
        const char* amp = std::strchr(p, '&');
        if (eq == nullptr) return false;
        const size_t nameLen = static_cast<size_t>(eq - p);
        const char* valEnd = amp != nullptr ? amp : p + std::strlen(p);
        if (nameLen == keyLen && std::memcmp(p, key, keyLen) == 0) {
            size_t decodedLen = 0;
            return urlDecodeComponent(eq + 1,
                                      static_cast<size_t>(valEnd - (eq + 1)),
                                      out, outCap, decodedLen);
        }
        if (amp == nullptr) return false;
        p = amp + 1;
    }
    return false;
}

}  // namespace streamurl
