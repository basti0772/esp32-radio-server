#include "SlimProtoParser.h"

#include <cctype>
#include <cmath>
#include <cstring>

namespace slimproto {
namespace {

inline uint32_t readU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

inline void writeU16BE(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

inline void writeU32BE(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v >> 24);
    p[1] = static_cast<uint8_t>(v >> 16);
    p[2] = static_cast<uint8_t>(v >> 8);
    p[3] = static_cast<uint8_t>(v & 0xFF);
}

}  // namespace

void Parser::reset() {
    head_ = tail_ = 0;
    error_ = overflow_ = false;
}

bool Parser::feed(const uint8_t* data, size_t len) {
    if (error_) return false;
    if (len == 0 || data == nullptr) return true;

    // Kompaktieren, wenn vorn Platz durch konsumierte Frames frei ist.
    if (head_ > 0) {
        const size_t availBytes = tail_ - head_;
        if (availBytes > 0) {
            std::memmove(buf_, buf_ + head_, availBytes);
        }
        tail_ = availBytes;
        head_ = 0;
    }

    if (len > kBufferSize - tail_) {
        overflow_ = true;
        error_ = true;
        head_ = tail_ = 0;
        return false;
    }
    std::memcpy(buf_ + tail_, data, len);
    tail_ += len;

    // Fruehpruefung der Laenge, sobald ein Header vollstaendig ist.
    if (buffered() >= 8) {
        const uint32_t declared = readU32BE(buf_ + head_ + 4);
        if (declared > kMaxPayload) {
            error_ = true;
            return false;
        }
    }
    return true;
}

bool Parser::next(Frame& out) {
    out = Frame{};
    if (error_) return false;
    if (buffered() < 8) return false;

    const uint32_t declared = readU32BE(buf_ + head_ + 4);
    if (declared > kMaxPayload) {
        error_ = true;
        return false;
    }
    if (buffered() < 8u + declared) return false;  // noch unvollstaendig

    std::memcpy(out.opcode, buf_ + head_, 4);
    out.opcode[4] = '\0';
    out.payload = buf_ + head_ + 8;
    out.payloadLen = declared;

    head_ += 8u + declared;
    if (head_ == tail_) {
        head_ = tail_ = 0;
    }
    return true;
}

bool buildServerFrame(const char opcode[4], const uint8_t* payload,
                      size_t payloadLen, uint8_t* out, size_t outCap,
                      size_t& outLen) {
    outLen = 0;
    if (opcode == nullptr || out == nullptr) return false;
    if (payloadLen > 65531u) return false;  // u16 muss Len+4 fassen
    if (payloadLen > 0 && payload == nullptr) return false;
    const size_t total = 2 + 4 + payloadLen;
    if (total > outCap) return false;

    writeU16BE(out, static_cast<uint16_t>(payloadLen + 4));
    std::memcpy(out + 2, opcode, 4);
    if (payloadLen > 0) {
        std::memcpy(out + 6, payload, payloadLen);
    }
    outLen = total;
    return true;
}

void buildStrm24(uint8_t out[24], char command, char autostart, char format,
                 char pcmSampleSize, char pcmSampleRate, char pcmChannels,
                 char pcmEndianness, uint8_t threshold,
                 uint8_t transitionPeriod, char transitionType,
                 uint8_t flags, uint8_t outputThreshold, uint32_t replayGain,
                 uint16_t serverPort, const uint8_t serverIp[4]) {
    std::memset(out, 0, 24);
    out[0] = static_cast<uint8_t>(command);
    out[1] = static_cast<uint8_t>(autostart);
    out[2] = static_cast<uint8_t>(format);
    out[3] = static_cast<uint8_t>(pcmSampleSize);
    out[4] = static_cast<uint8_t>(pcmSampleRate);
    out[5] = static_cast<uint8_t>(pcmChannels);
    out[6] = static_cast<uint8_t>(pcmEndianness);
    out[7] = threshold;
    out[8] = 0;  // spdif_enable
    out[9] = transitionPeriod;
    out[10] = static_cast<uint8_t>(transitionType);
    out[11] = flags;
    out[12] = outputThreshold;
    out[13] = 0;  // slaves
    writeU32BE(out + 14, replayGain);
    writeU16BE(out + 18, serverPort);
    if (serverIp != nullptr) {
        std::memcpy(out + 20, serverIp, 4);
    }
}

namespace {
void buildStrmIdle24(uint8_t out[24], char command) {
    static const uint8_t kZeroIp[4] = {0, 0, 0, 0};
    buildStrm24(out, command, '0', 'm', '?', '?', '?', '?', 0, 0, '0', 0, 0, 0,
                0, kZeroIp);
}
}  // namespace

void buildStrmKeepalive24(uint8_t out[24]) { buildStrmIdle24(out, 't'); }
void buildStrmStop24(uint8_t out[24]) { buildStrmIdle24(out, 'q'); }

bool buildAude(bool enabled, uint8_t out[2]) {
    if (out == nullptr) return false;
    out[0] = enabled ? 1 : 0;
    out[1] = out[0];
    return true;
}

bool buildAudg(uint32_t oldGain, uint32_t newGain,
               uint8_t digitalVolumeControl, uint8_t preamp,
               uint8_t out[18]) {
    if (out == nullptr) return false;
    writeU32BE(out + 0, oldGain);
    writeU32BE(out + 4, oldGain);
    out[8] = digitalVolumeControl;
    out[9] = preamp;
    writeU32BE(out + 10, newGain);
    writeU32BE(out + 14, newGain);
    return true;
}

bool buildSetdPlayernameRequest(uint8_t out[1]) {
    if (out == nullptr) return false;
    out[0] = 0;  // firmwareid 0 = playername
    return true;
}

bool buildCont(uint32_t metaint, uint16_t loopCount, uint8_t guidCount,
               uint8_t out[7]) {
    if (out == nullptr) return false;
    writeU32BE(out + 0, metaint);
    writeU16BE(out + 4, loopCount);
    out[6] = guidCount;
    return true;
}

uint16_t parseHttpStatusCode(const uint8_t* data, size_t len) {
    if (data == nullptr || len < 12) return 0;
    // Erwartet: "HTTP/" ... SP <code> ...
    size_t i = 0;
    while (i < len && data[i] != ' ') {
        if (data[i] == '\r' || data[i] == '\n') return 0;
        ++i;
    }
    if (i == 0 || i + 1 >= len) return 0;
    if (i < 5 || std::memcmp(data, "HTTP/", 5) != 0) return 0;
    ++i;  // hinter dem Leerzeichen
    uint32_t code = 0;
    size_t digits = 0;
    while (i < len && data[i] >= '0' && data[i] <= '9' && digits < 3) {
        code = code * 10 + static_cast<uint32_t>(data[i] - '0');
        ++i;
        ++digits;
    }
    if (digits == 0 || code == 0 || code > 999) return 0;
    return static_cast<uint16_t>(code);
}

namespace {

bool headerNameEquals(const char* name, size_t nameLen, const char* expected) {
    const size_t expLen = std::strlen(expected);
    if (nameLen != expLen) return false;
    for (size_t i = 0; i < nameLen; ++i) {
        if (std::tolower(static_cast<unsigned char>(name[i])) != expected[i]) {
            return false;
        }
    }
    return true;
}

void copyTrimmed(char* dst, size_t cap, const char* src, size_t len) {
    while (len > 0 && (src[0] == ' ' || src[0] == '\t')) {
        ++src;
        --len;
    }
    while (len > 0 && (src[len - 1] == ' ' || src[len - 1] == '\t' ||
                       src[len - 1] == '\r')) {
        --len;
    }
    if (cap == 0) return;
    const size_t copy = len < cap - 1 ? len : cap - 1;
    std::memcpy(dst, src, copy);
    dst[copy] = '\0';
}

}  // namespace

bool parseRespHeaders(const uint8_t* data, size_t len, RespInfo& out) {
    out = RespInfo{};
    out.status = parseHttpStatusCode(data, len);
    if (data == nullptr || out.status == 0) return false;

    // Zeilenweise ueber den Kopf (LF-getrennt, CR wird getrimmt).
    size_t lineStart = 0;
    bool firstLine = true;
    while (lineStart < len) {
        size_t lineEnd = lineStart;
        while (lineEnd < len && data[lineEnd] != '\n') ++lineEnd;
        const char* line = reinterpret_cast<const char*>(data + lineStart);
        const size_t lineLen = lineEnd - lineStart;
        if (!firstLine && lineLen > 0) {
            const char* colon = nullptr;
            for (size_t i = 0; i < lineLen; ++i) {
                if (line[i] == ':') {
                    colon = line + i;
                    break;
                }
            }
            if (colon != nullptr) {
                const size_t nameLen =
                    static_cast<size_t>(colon - line);
                const char* value = colon + 1;
                const size_t valueLen = lineLen - nameLen - 1;
                if (headerNameEquals(line, nameLen, "icy-metaint")) {
                    uint32_t v = 0;
                    bool any = false;
                    bool bad = false;
                    const char* p = value;
                    size_t remain = valueLen;
                    while (remain > 0 && (*p == ' ' || *p == '\t')) {
                        ++p;
                        --remain;
                    }
                    while (remain > 0 && (p[remain - 1] == ' ' ||
                                          p[remain - 1] == '\t' ||
                                          p[remain - 1] == '\r')) {
                        --remain;
                    }
                    for (size_t i = 0; i < remain; ++i) {
                        if (p[i] < '0' || p[i] > '9') {
                            bad = true;
                            break;
                        }
                        any = true;
                        v = v * 10 + static_cast<uint32_t>(p[i] - '0');
                        if (v > 4000000000u) {
                            bad = true;
                            break;
                        }
                    }
                    out.icyMetaint = bad ? 0 : v;
                    out.hasMetaint = any && !bad;
                } else if (headerNameEquals(line, nameLen, "content-type")) {
                    copyTrimmed(out.contentType, sizeof(out.contentType),
                                value, valueLen);
                } else if (headerNameEquals(line, nameLen, "location")) {
                    copyTrimmed(out.location, sizeof(out.location), value,
                                valueLen);
                    out.hasLocation = out.location[0] != '\0';
                } else if (headerNameEquals(line, nameLen, "icy-name")) {
                    copyTrimmed(out.icyName, sizeof(out.icyName), value,
                                valueLen);
                } else if (headerNameEquals(line, nameLen, "icy-br")) {
                    copyTrimmed(out.icyBr, sizeof(out.icyBr), value, valueLen);
                }
            }
        }
        firstLine = false;
        if (lineEnd >= len) break;
        lineStart = lineEnd + 1;
        // Leere Zeile = Kopfende.
        if (lineLen == 0 || (lineLen == 1 && line[0] == '\r')) break;
    }
    return true;
}

bool parseIcyStreamTitle(const uint8_t* data, size_t len, char* out,
                         size_t outCap) {
    if (out != nullptr && outCap > 0) out[0] = '\0';
    if (data == nullptr || out == nullptr || outCap == 0) return false;
    static const char kMarker[] = "StreamTitle='";
    const size_t markerLen = sizeof(kMarker) - 1;
    if (len < markerLen) return false;
    for (size_t i = 0; i + markerLen <= len; ++i) {
        if (std::memcmp(data + i, kMarker, markerLen) != 0) continue;
        const size_t start = i + markerLen;
        size_t end = start;
        while (end < len && data[end] != '\'' && data[end] != '\0') ++end;
        if (end >= len) return false;  // nicht abgeschlossen
        const size_t copy = end - start < outCap - 1 ? end - start : outCap - 1;
        std::memcpy(out, data + start, copy);
        out[copy] = '\0';
        return true;
    }
    return false;
}

bool buildStreamStartCommand(char format, const uint8_t serverIp[4],
                             uint16_t serverPort, const char* request,
                             uint8_t* out, size_t outCap, size_t& outLen) {
    outLen = 0;
    if (out == nullptr || serverIp == nullptr || request == nullptr) {
        return false;
    }
    char pcmSize = '?';
    uint8_t threshold = 48;
    uint8_t outputThreshold = 1;
    if (format == 'm') {
        // MP3: Messwerte Versuch 5.
    } else if (format == 'a') {
        pcmSize = '2';  // AAC-ADTS
        threshold = 20;
        outputThreshold = 0;
    } else {
        return false;  // nur MP3/AAC in Etappe 3b
    }
    const size_t reqLen = std::strlen(request);
    if (24 + reqLen > outCap) return false;
    buildStrm24(out, 's', '3', format, pcmSize, '?', '?', '?', threshold, 10,
                '0', 0, outputThreshold, 0, serverPort, serverIp);
    std::memcpy(out + 24, request, reqLen);
    outLen = 24 + reqLen;
    return true;
}

uint32_t volumeToGain1616(uint8_t volume) {
    if (volume == 0) return 0;  // LMS: Stufe <= 0 = Mute
    const uint32_t v = volume > 100 ? 100 : volume;
    // LMS getVolume(): linear -50 dB (Stufe 0) .. 0 dB (Stufe 100),
    // Steigung 50/101 dB je Stufe (stepPoint -1).
    const double db = (50.0 / 101.0) * (static_cast<double>(v) - 100.0);
    const double mult = std::pow(10.0, db / 20.0);
    uint32_t gain = 0;
    if (db >= -30.0) {
        gain = static_cast<uint32_t>(mult * 256.0 + 0.5) * 256u;
    } else {
        gain = static_cast<uint32_t>(mult * 65536.0 + 0.5);
    }
    return gain > 0x00010000u ? 0x00010000u : gain;
}

}  // namespace slimproto
