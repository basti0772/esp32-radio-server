#include "PlayerSession.h"

#include <cstring>

namespace {

inline uint16_t readU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

inline uint32_t readU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

bool tokenEquals(const char* start, size_t len, const char* token) {
    const size_t tlen = std::strlen(token);
    return len == tlen && std::memcmp(start, token, len) == 0;
}

}  // namespace

void formatMac(const uint8_t mac[6], char out[18]) {
    if (mac == nullptr || out == nullptr) return;
    static const char* kHex = "0123456789abcdef";
    size_t o = 0;
    for (size_t i = 0; i < 6; ++i) {
        if (i > 0) out[o++] = ':';
        out[o++] = kHex[(mac[i] >> 4) & 0xF];
        out[o++] = kHex[mac[i] & 0xF];
    }
    out[o] = '\0';
}

bool capabilitiesHasToken(const char* caps, size_t capsLen,
                          const char* token) {
    if (caps == nullptr || token == nullptr) return false;
    size_t start = 0;
    while (start <= capsLen) {
        size_t end = start;
        while (end < capsLen && caps[end] != ',') ++end;
        if (tokenEquals(caps + start, end - start, token)) return true;
        if (end >= capsLen) break;
        start = end + 1;
    }
    return false;
}

bool capabilitiesValue(const char* caps, size_t capsLen, const char* key,
                       char* valueOut, size_t valueCap) {
    if (caps == nullptr || key == nullptr || valueOut == nullptr ||
        valueCap == 0) {
        return false;
    }
    const size_t klen = std::strlen(key);
    size_t start = 0;
    while (start <= capsLen) {
        size_t end = start;
        while (end < capsLen && caps[end] != ',') ++end;
        const size_t tlen = end - start;
        if (tlen > klen && caps[start + klen] == '=' &&
            std::memcmp(caps + start, key, klen) == 0) {
            const size_t vlen = tlen - klen - 1;
            const size_t copy = vlen < valueCap - 1 ? vlen : valueCap - 1;
            std::memcpy(valueOut, caps + start + klen + 1, copy);
            valueOut[copy] = '\0';
            return true;
        }
        if (end >= capsLen) break;
        start = end + 1;
    }
    valueOut[0] = '\0';
    return false;
}

bool parseHelo(const uint8_t* payload, size_t payloadLen, HeloInfo& out) {
    out = HeloInfo{};
    if (payload == nullptr || payloadLen < 20) return false;

    out.deviceId = payload[0];
    out.revision = payload[1];
    std::memcpy(out.mac, payload + 2, 6);

    size_t offset = 8;
    if (payloadLen >= 36) {
        // Layout mit UUID (Radio 7.7.3 gemessen, Grundlaenge 36).
        out.hasUuid = true;
        std::memcpy(out.uuid, payload + 8, 16);
        offset = 24;
    }
    // Ab hier: wlan(2) bytesH(4) bytesL(4) lang(2)
    if (payloadLen < offset + 12) {
        out = HeloInfo{};
        return false;
    }
    out.wlanChannelList = readU16BE(payload + offset);
    out.bytesReceivedHigh = readU32BE(payload + offset + 2);
    out.bytesReceivedLow = readU32BE(payload + offset + 6);
    out.language[0] = static_cast<char>(payload[offset + 10]);
    out.language[1] = static_cast<char>(payload[offset + 11]);
    out.language[2] = '\0';

    const size_t capsOffset = offset + 12;
    if (payloadLen > capsOffset) {
        size_t copy = payloadLen - capsOffset;
        if (copy > HeloInfo::kCapabilitiesCap - 1) {
            copy = HeloInfo::kCapabilitiesCap - 1;
        }
        std::memcpy(out.capabilities, payload + capsOffset, copy);
        out.capabilities[copy] = '\0';
        out.capabilitiesLen = copy;
    }

    capabilitiesValue(out.capabilities, out.capabilitiesLen, "Model",
                      out.model, sizeof(out.model));
    capabilitiesValue(out.capabilities, out.capabilitiesLen, "Firmware",
                      out.firmware, sizeof(out.firmware));
    out.canHttps = capabilitiesHasToken(out.capabilities,
                                         out.capabilitiesLen, "CanHTTPS");
    out.hasMp3 = capabilitiesHasToken(out.capabilities, out.capabilitiesLen,
                                      "mp3");
    out.hasAac = capabilitiesHasToken(out.capabilities, out.capabilitiesLen,
                                      "aac");
    out.hasOgg = capabilitiesHasToken(out.capabilities, out.capabilitiesLen,
                                      "ogg");
    out.hasFlac = capabilitiesHasToken(out.capabilities, out.capabilitiesLen,
                                       "flc");
    out.hasWma = capabilitiesHasToken(out.capabilities, out.capabilitiesLen,
                                      "wma");
    out.parsed = true;
    return true;
}

bool parseStat(const uint8_t* payload, size_t payloadLen, StatInfo& out) {
    out = StatInfo{};
    if (payload == nullptr || payloadLen < 4) return false;
    std::memcpy(out.eventCode, payload, 4);
    out.eventCode[4] = '\0';
    out.parsed = true;

    if (payloadLen >= 51) {
        out.fullLayout = true;
        out.bytesReceivedHigh = readU32BE(payload + 15);
        out.bytesReceivedLow = readU32BE(payload + 19);
        out.signalStrength = readU16BE(payload + 23);
        out.elapsedMilliseconds = readU32BE(payload + 43);
        out.serverTimestamp = readU32BE(payload + 47);
    }
    return true;
}

void PlayerSession::resetConnection() {
    state_ = PlayerState::kNone;
    helo_ = HeloInfo{};
    playerName_[0] = '\0';
}

void PlayerSession::onTcpConnected(uint32_t nowMs) {
    resetConnection();
    state_ = PlayerState::kTcpConnected;
    lastActivityMs_ = nowMs;
}

void PlayerSession::onHelo(const HeloInfo& info, uint32_t nowMs) {
    helo_ = info;
    state_ = PlayerState::kHeloReceived;
    lastActivityMs_ = nowMs;
}

bool PlayerSession::onSetd(const uint8_t* payload, size_t payloadLen) {
    if (payload == nullptr || payloadLen < 1) return false;
    if (payload[0] != 0) return false;  // nur playername (id 0) ausgewertet
    size_t copy = payloadLen - 1;
    if (copy > kNameCap - 1) copy = kNameCap - 1;
    std::memcpy(playerName_, payload + 1, copy);
    playerName_[copy] = '\0';
    // SqueezePlay meldet "nil" (Lua-nil als String) fuer einen nicht
    // gesetzten Spielernamen (Hardwaretest 3a); als leer behandeln,
    // damit effectiveName auf den Standardnamen zurueckfaellt.
    if (std::strcmp(playerName_, "nil") == 0) playerName_[0] = '\0';
    if (state_ == PlayerState::kHeloReceived) {
        state_ = PlayerState::kInitialized;
    }
    return true;
}

void PlayerSession::onStat(const StatInfo& info, uint32_t nowMs) {
    lastActivityMs_ = nowMs;
    if (std::memcmp(info.eventCode, "STMt", 4) == 0) {
        ++stmTimerCount_;
    }
    // Erste STAT-Nachricht nach HELO bestaetigt die lebende Verbindung.
    if (state_ == PlayerState::kHeloReceived) {
        state_ = PlayerState::kInitialized;
    }
}

void PlayerSession::onDisconnect(uint32_t nowMs) {
    if (state_ != PlayerState::kNone) {
        ++disconnects_;
    }
    state_ = PlayerState::kDisconnected;
    lastActivityMs_ = nowMs;
}
