#include "StreamResolver.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace streamresolver {
namespace {

char lowerChar(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

std::string lowerCopy(const char* s, size_t len) {
    std::string out;
    out.reserve(len);
    for (size_t i = 0; i < len; ++i) out += lowerChar(s[i]);
    return out;
}

std::string lowerCopy(const char* s) {
    return lowerCopy(s, std::strlen(s));
}

bool startsWith(const std::string& s, const char* prefix) {
    const size_t n = std::strlen(prefix);
    return s.size() >= n && s.compare(0, n, prefix) == 0;
}

bool endsWith(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

std::string trimCopy(const std::string& s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

// Basistyp eines Content-Type: ohne Parameter, klein, getrimmt.
std::string baseContentType(const char* contentType) {
    if (contentType == nullptr) return "";
    std::string ct(contentType);
    const size_t semi = ct.find(';');
    if (semi != std::string::npos) ct = ct.substr(0, semi);
    return lowerCopy(trimCopy(ct).c_str());
}

std::string pathWithoutQuery(const char* path) {
    if (path == nullptr) return "";
    std::string p(path);
    const size_t q = p.find('?');
    if (q != std::string::npos) p = p.substr(0, q);
    return p;
}

// Kanonischer Vergleichsschluessel: Schema+Host klein, Port nur wenn
// nicht Standard, Pfad wie angegeben (inkl. Query, ohne Userinfo).
std::string canonicalKey(const streamurl::ParsedUrl& url) {
    std::string key = url.https ? "https://" : "http://";
    key.reserve(8 + std::strlen(url.host) + std::strlen(url.path) + 6);
    key += lowerCopy(url.host);
    const uint16_t defPort = url.https ? 443 : 80;
    if (url.port != defPort) {
        key += ":";
        key += std::to_string(url.port);
    }
    key += url.path;
    return key;
}

void copyText(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr) src = "";
    std::strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

bool fillEntryUrl(const char* urlText, const streamurl::ParsedUrl& base,
                  PlaylistEntry& out) {
    streamurl::ParsedUrl parsed;
    if (!streamurl::resolveLocation(base, urlText, parsed)) return false;
    normalizePathDots(parsed);
    out.url = parsed;
    if (streamurl::formatStreamUrl(parsed, out.urlText, sizeof(out.urlText)) ==
        0) {
        return false;
    }
    return true;
}

}  // namespace

const char* kindName(StreamKind kind) {
    switch (kind) {
        case StreamKind::kDirectAudio:
            return "direct";
        case StreamKind::kM3uPlaylist:
            return "m3u";
        case StreamKind::kPlsPlaylist:
            return "pls";
        case StreamKind::kHls:
            return "hls";
        case StreamKind::kUnknown:
        default:
            return "unknown";
    }
}

const char* formatName(AudioFormat format) {
    switch (format) {
        case AudioFormat::kMp3:
            return "mp3";
        case AudioFormat::kAac:
            return "aac";
        case AudioFormat::kUnsupported:
            return "unsupported";
        case AudioFormat::kUnknown:
        default:
            return "unknown";
    }
}

const char* streamModeName(StreamMode mode) {
    switch (mode) {
        case StreamMode::kDirect:
            return "DIRECT";
        case StreamMode::kProxy:
            return "PROXY";
        case StreamMode::kAuto:
        default:
            return "AUTO";
    }
}

const char* effectiveStreamModeName(EffectiveStreamMode mode) {
    switch (mode) {
        case EffectiveStreamMode::kHttpProxy:
            return "HTTP_PROXY";
        case EffectiveStreamMode::kHttpsProxy:
            return "HTTPS_PROXY";
        case EffectiveStreamMode::kDirect:
        default:
            return "DIRECT";
    }
}

bool parseStreamMode(const char* text, StreamMode& out) {
    out = StreamMode::kAuto;
    if (text == nullptr) return false;
    const std::string value = lowerCopy(trimCopy(std::string(text)).c_str());
    if (value == "auto") {
        out = StreamMode::kAuto;
        return true;
    }
    if (value == "direct") {
        out = StreamMode::kDirect;
        return true;
    }
    if (value == "proxy") {
        out = StreamMode::kProxy;
        return true;
    }
    return false;
}

EffectiveStreamMode chooseEffectiveMode(StreamMode configured,
                                        const streamurl::ParsedUrl& finalUrl) {
    if (configured == StreamMode::kProxy) {
        return finalUrl.https ? EffectiveStreamMode::kHttpsProxy
                              : EffectiveStreamMode::kHttpProxy;
    }
    if (configured == StreamMode::kDirect) {
        return EffectiveStreamMode::kDirect;
    }
    // AUTO: Direkt bevorzugt; HTTPS muss ueber den Proxy (kein CanHTTPS).
    return finalUrl.https ? EffectiveStreamMode::kHttpsProxy
                          : EffectiveStreamMode::kDirect;
}

bool isRedirectStatus(int status) {
    return status == 301 || status == 302 || status == 303 || status == 307 ||
           status == 308;
}

void normalizePathDots(streamurl::ParsedUrl& url) {
    if (!url.valid) return;
    std::string path(url.path);
    std::string query;
    const size_t q = path.find('?');
    if (q != std::string::npos) {
        query = path.substr(q);
        path = path.substr(0, q);
    }
    const bool trailingSlash =
        !path.empty() && (path.back() == '/' || endsWith(path, "/.") ||
                          endsWith(path, "/.."));
    std::vector<std::string> parts;
    size_t i = 0;
    while (i <= path.size()) {
        const size_t slash = path.find('/', i);
        const std::string seg =
            path.substr(i, slash == std::string::npos ? std::string::npos
                                                      : slash - i);
        if (seg == "..") {
            if (!parts.empty()) parts.pop_back();
        } else if (!seg.empty() && seg != ".") {
            parts.push_back(seg);
        }
        if (slash == std::string::npos) break;
        i = slash + 1;
    }
    std::string out = "/";
    for (size_t k = 0; k < parts.size(); ++k) {
        if (k > 0) out += "/";
        out += parts[k];
    }
    if (trailingSlash && out.back() != '/') out += "/";
    out += query;
    if (out.size() + 1 <= sizeof(url.path)) {
        std::memcpy(url.path, out.c_str(), out.size() + 1);
    }
}

AudioFormat formatFromContentType(const char* contentType,
                                  bool* aacInOtherContainer) {
    if (aacInOtherContainer != nullptr) *aacInOtherContainer = false;
    const std::string ct = baseContentType(contentType);
    if (ct == "audio/mpeg" || ct == "audio/mp3" || ct == "audio/x-mp3") {
        return AudioFormat::kMp3;
    }
    if (ct == "audio/aac" || ct == "audio/aacp" || ct == "audio/x-aac" ||
        ct == "audio/aac-adts") {
        return AudioFormat::kAac;
    }
    if (ct == "audio/mp4" || ct == "audio/x-m4a" || ct == "audio/m4a") {
        if (aacInOtherContainer != nullptr) *aacInOtherContainer = true;
        return AudioFormat::kAac;
    }
    // codecs=-Parameter kann AAC in MP4 anzeigen: audio/mp4; codecs=mp4a...
    if (contentType != nullptr) {
        const std::string full = lowerCopy(contentType);
        if (full.find("mp4a") != std::string::npos ||
            full.find("aac") != std::string::npos) {
            if (startsWith(ct, "audio/")) {
                if (aacInOtherContainer != nullptr &&
                    ct != "audio/aac" && ct != "audio/aacp") {
                    *aacInOtherContainer = true;
                }
                return AudioFormat::kAac;
            }
        }
    }
    if (startsWith(ct, "audio/")) return AudioFormat::kUnsupported;
    return AudioFormat::kUnknown;
}

StreamKind kindFromContentTypeAndPath(const char* contentType, const char* path) {
    const std::string ct = baseContentType(contentType);
    const std::string p = lowerCopy(pathWithoutQuery(path).c_str());
    const bool hlsPath = endsWith(p, ".m3u8");
    if (ct == "application/vnd.apple.mpegurl" || ct == "application/x-mpegurl" ||
        ct == "application/x-mpegURL" || hlsPath) {
        return StreamKind::kHls;
    }
    if (startsWith(ct, "audio/") && ct.find("mpegurl") != std::string::npos) {
        return StreamKind::kM3uPlaylist;
    }
    if (ct == "audio/x-scpls" || ct == "application/x-scpls" ||
        ct == "audio/pls") {
        return StreamKind::kPlsPlaylist;
    }
    if (endsWith(p, ".pls")) return StreamKind::kPlsPlaylist;
    if (endsWith(p, ".m3u")) return StreamKind::kM3uPlaylist;
    const AudioFormat fmt = formatFromContentType(contentType);
    if (fmt == AudioFormat::kMp3 || fmt == AudioFormat::kAac) {
        return StreamKind::kDirectAudio;
    }
    if (endsWith(p, ".mp3") || endsWith(p, ".aac") || endsWith(p, ".adts")) {
        return StreamKind::kDirectAudio;
    }
    return StreamKind::kUnknown;
}

bool ResolverSession::fail(int code, const char* message) {
    result_.ok = false;
    result_.errorCode = code;
    copyText(result_.error, sizeof(result_.error), message);
    return false;
}

bool ResolverSession::rememberCurrent() {
    if (visitedCount_ >= kMaxVisited) return false;
    std::string key = canonicalKey(result_.finalUrl);
    for (size_t i = 0; i < visitedCount_; ++i) {
        if (key == visited_[i]) return false;  // Schleife
    }
    visited_[visitedCount_].swap(key);
    ++visitedCount_;
    return true;
}

bool ResolverSession::begin(const char* urlText) {
    result_ = ResolvedStream{};
    for (size_t i = 0; i < visitedCount_; ++i) {
        std::string{}.swap(visited_[i]);
    }
    visitedCount_ = 0;
    begun_ = false;
    streamurl::ParsedUrl parsed;
    if (!streamurl::parseStreamUrl(urlText, parsed)) {
        return fail(err::kInvalidUrl, "Ungueltige Stream-URL");
    }
    normalizePathDots(parsed);
    result_.finalUrl = parsed;
    result_.https = parsed.https;
    if (streamurl::formatStreamUrl(parsed, result_.finalUrlText,
                                     sizeof(result_.finalUrlText)) == 0) {
        return fail(err::kInvalidUrl, "Stream-URL zu lang");
    }
    if (!rememberCurrent()) {
        return fail(err::kInvalidUrl, "Stream-URL zu lang");
    }
    begun_ = true;
    return true;
}

bool ResolverSession::onRedirect(const char* location) {
    if (!begun_) return fail(err::kInvalidUrl, "Resolver nicht begonnen");
    if (location == nullptr || location[0] == '\0') {
        return fail(err::kMissingLocation, "Redirect ohne Location");
    }
    if (result_.redirects >= kMaxRedirects) {
        return fail(err::kTooManyRedirects, "Zu viele Redirects (max. 5)");
    }
    streamurl::ParsedUrl target;
    if (!streamurl::resolveLocation(result_.finalUrl, location, target)) {
        return fail(err::kInvalidUrl, "Ungueltiges Redirect-Ziel");
    }
    normalizePathDots(target);
    const std::string key = canonicalKey(target);
    for (size_t i = 0; i < visitedCount_; ++i) {
        if (key == visited_[i]) {
            return fail(err::kRedirectLoop, "Redirect-Schleife erkannt");
        }
    }
    result_.finalUrl = target;
    result_.https = target.https;
    ++result_.redirects;
    if (streamurl::formatStreamUrl(target, result_.finalUrlText,
                                     sizeof(result_.finalUrlText)) == 0) {
        return fail(err::kInvalidUrl, "Redirect-Ziel zu lang");
    }
    if (!rememberCurrent()) {
        return fail(err::kRedirectLoop, "Redirect-Schleife erkannt");
    }
    return true;
}

bool ResolverSession::finish(const char* contentType, uint32_t icyMetaint,
                             uint16_t icyBitrateKbps, const char* icyName) {
    if (!begun_) return fail(err::kInvalidUrl, "Resolver nicht begonnen");
    const std::string ct = baseContentType(contentType);
    copyText(result_.contentType, sizeof(result_.contentType), ct.c_str());
    result_.icyMetaint = icyMetaint;
    result_.icyBitrateKbps = icyBitrateKbps;
    copyText(result_.icyName, sizeof(result_.icyName), icyName);

    const StreamKind kind =
        kindFromContentTypeAndPath(contentType, result_.finalUrl.path);
    result_.kind = kind;

    if (kind == StreamKind::kHls) {
        result_.format = AudioFormat::kUnknown;
        return fail(err::kHlsUnsupported,
                    "HLS-Manifest wird nicht unterstuetzt");
    }
    if (kind == StreamKind::kM3uPlaylist || kind == StreamKind::kPlsPlaylist) {
        result_.format = AudioFormat::kUnknown;
        result_.ok = true;
        result_.errorCode = err::kOk;
        result_.error[0] = '\0';
        return true;
    }
    if (kind == StreamKind::kDirectAudio) {
        bool other = false;
        AudioFormat fmt = formatFromContentType(contentType, &other);
        if (fmt == AudioFormat::kUnknown) {
            // Fallback ueber die Endung der Ziel-URL.
            const std::string p =
                lowerCopy(pathWithoutQuery(result_.finalUrl.path).c_str());
            if (endsWith(p, ".aac") || endsWith(p, ".adts")) {
                fmt = AudioFormat::kAac;
            } else if (endsWith(p, ".mp3")) {
                fmt = AudioFormat::kMp3;
            } else {
                fmt = (streamurl::inferFormatFromUrl(result_.finalUrlText) ==
                               'a'
                           ? AudioFormat::kAac
                           : AudioFormat::kMp3);
            }
        }
        if (fmt == AudioFormat::kUnsupported) {
            result_.format = fmt;
            return fail(err::kUnsupported,
                        "Audioformat wird nicht unterstuetzt");
        }
        result_.format = fmt;
        result_.aacInOtherContainer = other;
        result_.ok = true;
        result_.errorCode = err::kOk;
        result_.error[0] = '\0';
        return true;
    }
    // Unbekannte Art: HTML-Fehlerseiten und generische Typen ablehnen.
    result_.format = formatFromContentType(contentType);
    if (ct == "text/html" || ct == "text/plain" || ct.empty() ||
        ct == "application/octet-stream") {
        return fail(err::kUnsupported,
                    "Kein Audiostream (Content-Type geprueft)");
    }
    return fail(err::kUnsupported, "Nicht unterstuetzer Streamtyp");
}

namespace {

std::vector<std::string> splitLines(const char* text, size_t len) {
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < len; ++i) {
        const char c = text[i];
        if (c == '\n') {
            lines.push_back(cur);
            cur.clear();
        } else if (c != '\r') {
            cur += c;
        }
    }
    if (!cur.empty() || len == 0) lines.push_back(cur);
    return lines;
}

}  // namespace

int parseM3uPlaylist(const char* text, size_t len,
                     const streamurl::ParsedUrl& base, PlaylistEntry& out) {
    out = PlaylistEntry{};
    if (text == nullptr) return err::kInvalidPlaylist;
    if (len > kMaxPlaylistBytes) return err::kPlaylistTooLarge;
    std::string pendingTitle;
    for (const std::string& raw : splitLines(text, len)) {
        const std::string line = trimCopy(raw);
        if (line.empty()) continue;
        if (startsWith(line, "#EXT-X-")) return err::kHlsUnsupported;
        if (startsWith(line, "#EXTINF:")) {
            const size_t comma = line.find(',');
            if (comma != std::string::npos) {
                pendingTitle = trimCopy(line.substr(comma + 1));
            }
            continue;
        }
        if (line[0] == '#') continue;  // #EXTM3U und andere Direktiven
        if (!fillEntryUrl(line.c_str(), base, out)) {
            return err::kInvalidPlaylist;
        }
        copyText(out.title, sizeof(out.title), pendingTitle.c_str());
        return err::kOk;
    }
    return err::kPlaylistEmpty;
}

int parsePlsPlaylist(const char* text, size_t len,
                     const streamurl::ParsedUrl& base, PlaylistEntry& out) {
    out = PlaylistEntry{};
    if (text == nullptr) return err::kInvalidPlaylist;
    if (len > kMaxPlaylistBytes) return err::kPlaylistTooLarge;
    constexpr int kMaxPlsEntries = 16;
    // Heap statt Stack: 16x512 B (+ Titel) sprengten im tiefen
    // HTTP-Aufrufpfad (Web action=play -> Playlists) den loopTask-
    // Stack (Canary-Panic 2026-12-13, H6/H5-Repro). Flache Puffer,
    // Slot i bei i*Zeilenlaenge, per () genullt wie die Stack-Arrays.
    std::unique_ptr<char[]> files(
        new (std::nothrow) char[kMaxPlsEntries * streamurl::kMaxUrl]());
    std::unique_ptr<char[]> titles(
        new (std::nothrow) char[kMaxPlsEntries * kMaxTitle]());
    if (files == nullptr || titles == nullptr) {
        return err::kInvalidPlaylist;
    }
    auto fileSlot = [&](int i) {
        return files.get() + static_cast<size_t>(i) * streamurl::kMaxUrl;
    };
    auto titleSlot = [&](int i) {
        return titles.get() + static_cast<size_t>(i) * kMaxTitle;
    };
    bool have[kMaxPlsEntries] = {false};
    for (const std::string& raw : splitLines(text, len)) {
        const std::string line = trimCopy(raw);
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = lowerCopy(trimCopy(line.substr(0, eq)).c_str());
        const std::string value = trimCopy(line.substr(eq + 1));
        int num = 0;
        bool isFile = false;
        bool isTitle = false;
        if (startsWith(key, "file")) {
            isFile = true;
            num = std::atoi(key.c_str() + 4);
        } else if (startsWith(key, "title")) {
            isTitle = true;
            num = std::atoi(key.c_str() + 5);
        } else {
            continue;
        }
        if (num < 1 || num > kMaxPlsEntries) continue;
        if (isFile) {
            copyText(fileSlot(num - 1), streamurl::kMaxUrl, value.c_str());
            have[num - 1] = true;
        } else if (isTitle) {
            copyText(titleSlot(num - 1), kMaxTitle, value.c_str());
        }
    }
    for (int i = 0; i < kMaxPlsEntries; ++i) {
        if (!have[i] || fileSlot(i)[0] == '\0') continue;
        if (!fillEntryUrl(fileSlot(i), base, out)) {
            return err::kInvalidPlaylist;
        }
        copyText(out.title, sizeof(out.title), titleSlot(i));
        return err::kOk;
    }
    return err::kPlaylistEmpty;
}

int parsePlaylistBody(const char* text, size_t len,
                      const streamurl::ParsedUrl& base, PlaylistEntry& out,
                      StreamKind* kindOut) {
    if (kindOut != nullptr) *kindOut = StreamKind::kUnknown;
    if (text == nullptr) return err::kInvalidPlaylist;
    if (len > kMaxPlaylistBytes) return err::kPlaylistTooLarge;
    const std::string body = lowerCopy(text, len);
    if (body.find("#ext-x-") != std::string::npos) {
        if (kindOut != nullptr) *kindOut = StreamKind::kHls;
        return err::kHlsUnsupported;
    }
    if (body.find("[playlist]") != std::string::npos &&
        body.find("file1=") != std::string::npos) {
        if (kindOut != nullptr) *kindOut = StreamKind::kPlsPlaylist;
        return parsePlsPlaylist(text, len, base, out);
    }
    if (kindOut != nullptr) *kindOut = StreamKind::kM3uPlaylist;
    return parseM3uPlaylist(text, len, base, out);
}

bool extractHeaderValue(const char* headers, size_t headersLen, const char* name,
                        char* out, size_t outCap) {
    if (out != nullptr && outCap > 0) out[0] = '\0';
    if (headers == nullptr || name == nullptr || out == nullptr || outCap == 0) {
        return false;
    }
    const std::string wanted = lowerCopy(name);
    size_t pos = 0;
    bool lineStart = true;
    while (pos < headersLen) {
        size_t eol = pos;
        while (eol < headersLen && headers[eol] != '\n') ++eol;
        if (lineStart) {
            const size_t colonLen = eol - pos;
            size_t colon = std::string::npos;
            for (size_t i = pos; i < pos + colonLen; ++i) {
                if (headers[i] == ':') {
                    colon = i;
                    break;
                }
            }
            if (colon != std::string::npos) {
                const std::string field =
                    lowerCopy(trimCopy(std::string(headers + pos, colon - pos))
                                  .c_str());
                if (field == wanted) {
                    const std::string value =
                        trimCopy(std::string(headers + colon + 1,
                                             (pos + colonLen) - (colon + 1)));
                    if (value.size() + 1 > outCap) return false;
                    std::memcpy(out, value.c_str(), value.size() + 1);
                    return true;
                }
            }
        }
        pos = eol + 1;
        lineStart = true;
    }
    return false;
}

bool parseUintField(const char* text, uint32_t& out) {
    out = 0;
    if (text == nullptr) return false;
    while (*text == ' ' || *text == '\t') ++text;
    if (*text == '\0') return false;
    uint64_t value = 0;
    bool anyDigit = false;
    for (const char* p = text; *p >= '0' && *p <= '9'; ++p) {
        anyDigit = true;
        value = value * 10 + static_cast<uint64_t>(*p - '0');
        if (value > 0xFFFFFFFFULL) return false;
    }
    if (!anyDigit) return false;
    out = static_cast<uint32_t>(value);
    return true;
}

bool parseUint64Field(const char* text, uint64_t& out) {
    out = 0;
    if (text == nullptr) return false;
    while (*text == ' ' || *text == '\t') ++text;
    if (*text == '\0') return false;
    uint64_t value = 0;
    bool anyDigit = false;
    for (const char* p = text; *p >= '0' && *p <= '9'; ++p) {
        anyDigit = true;
        const uint64_t digit = static_cast<uint64_t>(*p - '0');
        if (value > (UINT64_MAX - digit) / 10) return false;
        value = value * 10 + digit;
    }
    if (!anyDigit) return false;
    out = value;
    return true;
}

bool parseHttpStatusLine(const char* text, size_t len, int& statusOut) {
    statusOut = 0;
    if (text == nullptr || len < 5) return false;
    if (std::memcmp(text, "HTTP/", 5) != 0) return false;
    size_t i = 5;
    while (i < len && text[i] >= '0' && text[i] <= '9') ++i;
    if (i >= len || text[i] != '.') return false;
    ++i;
    while (i < len && text[i] >= '0' && text[i] <= '9') ++i;
    while (i < len && (text[i] == ' ' || text[i] == '\t')) ++i;
    if (i + 3 > len) return false;
    int status = 0;
    for (int k = 0; k < 3; ++k) {
        const char c = text[i + static_cast<size_t>(k)];
        if (c < '0' || c > '9') return false;
        status = status * 10 + (c - '0');
    }
    statusOut = status;
    return status >= 100 && status <= 599;
}

}  // namespace streamresolver
