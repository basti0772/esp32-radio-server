#pragma once

// UDP-Discovery auf Port 3483: 'e'-Anfrage -> 'E'-Antwort mit TLVs
// (siehe DiscoveryProtocol fuer das reine Protokoll).
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "DiscoveryProtocol.h"

class DiscoveryServer {
   public:
    void begin(uint16_t port, const char* serverName, const char* jsonPort,
               const char* version, const char* serverUuid);
    void poll();

    uint32_t requestCount() const { return requestCount_; }
    uint32_t lastRequestMs() const { return lastRequestMs_; }
    bool hasRequest() const { return requestCount_ > 0; }
    IPAddress lastRemoteIp() const { return lastRemoteIp_; }

   private:
    WiFiUDP udp_;
    uint16_t port_ = 3483;
    char serverName_[32] = {0};
    char jsonPort_[8] = {0};
    char version_[16] = {0};
    char serverUuid_[37] = {0};
    discovery::RequestInfo requestInfo_;
    uint8_t reqBuf_[512];
    uint8_t respBuf_[256];
    IPAddress lastRemoteIp_;
    uint16_t lastRemotePort_ = 0;
    uint32_t requestCount_ = 0;
    uint32_t lastRequestMs_ = 0;
};
