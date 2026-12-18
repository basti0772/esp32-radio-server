#include "DiscoveryServer.h"

#include <cstring>

#include "Logger.h"

void DiscoveryServer::begin(uint16_t port, const char* serverName,
                            const char* jsonPort, const char* version,
                            const char* serverUuid) {
    port_ = port;
    std::strncpy(serverName_, serverName != nullptr ? serverName : "",
                 sizeof(serverName_) - 1);
    std::strncpy(jsonPort_, jsonPort != nullptr ? jsonPort : "",
                 sizeof(jsonPort_) - 1);
    std::strncpy(version_, version != nullptr ? version : "",
                 sizeof(version_) - 1);
    std::strncpy(serverUuid_, serverUuid != nullptr ? serverUuid : "",
                 sizeof(serverUuid_) - 1);
    udp_.begin(port_);
    LOGI("UDP", "Discovery server started (UDP %u)", port_);
}

void DiscoveryServer::poll() {
    int packetSize = udp_.parsePacket();
    if (packetSize <= 0) return;

    lastRemoteIp_ = udp_.remoteIP();
    lastRemotePort_ = udp_.remotePort();
    const size_t toRead =
        static_cast<size_t>(packetSize) < sizeof(reqBuf_)
            ? static_cast<size_t>(packetSize)
            : sizeof(reqBuf_);
    const int got = udp_.read(reqBuf_, toRead);
    if (got <= 0) return;
    const size_t len = static_cast<size_t>(got);
    // Weitere Pakete bleiben im Socket und werden im naechsten poll()
    // als eigene Discovery-Anfragen behandelt (Radio sendet alle ~10 s).

    LOGI("UDP", "Discovery request received from %s:%u (%d bytes)",
         lastRemoteIp_.toString().c_str(), lastRemotePort_, got);
    Logger::hexDump(LogLevel::kDebug, "UDP_RX", reqBuf_, len);

    if (!discovery::parseDiscoveryRequest(reqBuf_, len, requestInfo_)) {
        LOGW("UDP", "Discovery packet ignored (kein 'e'-Prefix)");
        return;
    }
    if (requestInfo_.malformed) {
        LOGW("UDP", "Discovery request malformed (truncated TLV ignored)");
    }

    const size_t respLen = discovery::buildDiscoveryResponse(
        requestInfo_, serverName_, jsonPort_, version_, serverUuid_, respBuf_,
        sizeof(respBuf_));
    if (respLen == 0) {
        LOGW("UDP", "Discovery-Antwort konnte nicht gebaut werden");
        return;
    }
    udp_.beginPacket(lastRemoteIp_, lastRemotePort_);
    udp_.write(respBuf_, respLen);
    udp_.endPacket();

    ++requestCount_;
    lastRequestMs_ = millis();
    LOGI("UDP", "Discovery response sent (%u bytes) to %s:%u",
         static_cast<unsigned>(respLen), lastRemoteIp_.toString().c_str(),
         lastRemotePort_);
    Logger::hexDump(LogLevel::kDebug, "UDP_TX", respBuf_, respLen);
}
