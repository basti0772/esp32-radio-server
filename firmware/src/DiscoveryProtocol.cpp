#include "DiscoveryProtocol.h"

#include <cstring>

namespace discovery {
namespace {

bool tagEquals(const char tag[5], const char* wanted) {
    return std::memcmp(tag, wanted, 4) == 0;
}

// Einen TLV ans Pufferende haengen, falls er komplett hineinpasst.
bool appendTlv(uint8_t* out, size_t outCap, size_t& len, const char* tag,
               const char* value) {
    if (value == nullptr) return false;
    size_t vlen = std::strlen(value);
    if (vlen > 255) vlen = 255;
    if (len + 5 + vlen > outCap || len + 5 + vlen > kMaxResponse) return false;
    std::memcpy(out + len, tag, 4);
    len += 4;
    out[len++] = static_cast<uint8_t>(vlen);
    std::memcpy(out + len, value, vlen);
    len += vlen;
    return true;
}

const char* valueForTag(const char tag[5], const char* serverName,
                        const char* jsonPort, const char* version,
                        const char* serverUuid) {
    if (tagEquals(tag, "NAME")) return serverName;
    if (tagEquals(tag, "JSON")) return jsonPort;
    if (tagEquals(tag, "VERS")) return version;
    if (tagEquals(tag, "UUID")) return serverUuid;
    return nullptr;  // IPAD, JVID und Unbekannte: wie LMS ueberspringen
}

}  // namespace

bool parseDiscoveryRequest(const uint8_t* data, size_t len,
                           RequestInfo& out) {
    out = RequestInfo{};
    if (data == nullptr || len == 0 || data[0] != 'e') {
        return false;
    }
    out.valid = true;

    size_t pos = 1;
    while (pos < len) {
        if (len - pos < 5) {
            out.malformed = true;
            break;
        }
        const uint8_t tlen = data[pos + 4];
        if (static_cast<size_t>(tlen) > len - pos - 5) {
            out.malformed = true;
            break;
        }
        if (out.tagCount < kMaxTags) {
            std::memcpy(out.tags[out.tagCount], data + pos, 4);
            out.tags[out.tagCount][4] = '\0';
            ++out.tagCount;
        }
        pos += 5u + tlen;
    }
    return true;
}

size_t buildDiscoveryResponse(const RequestInfo& request,
                              const char* serverName, const char* jsonPort,
                              const char* version, const char* serverUuid,
                              uint8_t* out, size_t outCap) {
    if (out == nullptr || outCap < 1) return 0;
    if (serverName == nullptr || jsonPort == nullptr || version == nullptr ||
        serverUuid == nullptr) {
        return 0;
    }

    size_t len = 0;
    out[len++] = 'E';

    size_t appended = 0;
    if (request.valid) {
        for (size_t i = 0; i < request.tagCount; ++i) {
            const char* value = valueForTag(request.tags[i], serverName,
                                            jsonPort, version, serverUuid);
            if (value == nullptr) continue;
            if (appendTlv(out, outCap, len, request.tags[i], value)) {
                ++appended;
            }
        }
    }
    if (appended == 0) {
        // Standardsatz wie LMS, falls nichts Brauchbares angefragt wurde.
        static const char* kDefaultTags[4] = {"NAME", "JSON", "VERS", "UUID"};
        for (size_t i = 0; i < 4; ++i) {
            char tag[5];
            std::memcpy(tag, kDefaultTags[i], 5);
            const char* value =
                valueForTag(tag, serverName, jsonPort, version, serverUuid);
            if (appendTlv(out, outCap, len, tag, value)) {
                ++appended;
            }
        }
        if (appended == 0) return 0;  // Puffer zu klein: nichts senden
    }
    return len;
}

void formatServerUuid(const uint8_t mac[6], char out[37]) {
    if (out == nullptr) return;
    static const char* kHex = "0123456789abcdef";
    if (mac == nullptr) {
        out[0] = '\0';
        return;
    }
    // Aus MAC + festem Salt 16 hexziffern ableiten (einfacher Mix, keine
    // Kryptografie – nur stabile, eindeutige Anzeige-Kennung).
    uint8_t digest[16];
    for (size_t i = 0; i < 16; ++i) {
        const uint8_t a = mac[i % 6];
        const uint8_t b = mac[(i + 3) % 6];
        digest[i] = static_cast<uint8_t>((a ^ (b << 1) ^ (0xA5u + i * 37u)) & 0xFF);
    }
    size_t o = 0;
    for (size_t i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out[o++] = '-';
        }
        out[o++] = kHex[(digest[i] >> 4) & 0xF];
        out[o++] = kHex[digest[i] & 0xF];
    }
    out[o] = '\0';  // 32 hex + 4 Bindestriche + NUL = 37
}

}  // namespace discovery
