#pragma once

// TCP-SlimProto-Server auf Port 3483 (ein Radio). Verbindungsaufbau,
// HELO/Init, periodischer strm-t-Keepalive (5 s, wie LMS), SETD-Name.
// Etappe 3b: Direkt-Streaming-Steuerung (strm s Autostart '3' nach
// SLIMPROTO_PLAYBACK_SEQUENCE Vers. 5, RESP/cont, Redirect-Folge,
// DSCO/META-Auswertung, audg-Lautstaerke). Der ESP32 empfängt keine
// Audiodaten: Das Radio verbindet sich selbst zur Station (IP via DNS
// hier aufgeloest). Siehe docs/STREAMING_ARCHITECTURE.md.
#include <Arduino.h>
#include <WiFi.h>

#include "PlaybackController.h"
#include "RadioBrowserMenu.h"
#include "PlayerSession.h"
#include "RadioTransport.h"
#include "StationStore.h"
#include "SlimProtoParser.h"
#include "StreamProxy.h"
#include "StreamUrl.h"

class SlimProtoServer {
   public:
    void begin(uint16_t port);
    void poll();

    const PlayerSession& session() const { return session_; }
    bool clientConnected() const { return hasClient_; }
    uint32_t disconnectCount() const { return session_.disconnects(); }

    // --- Etappe 3b: Wiedergabe-Steuerung (Web-UI/SCPI) ---
    const PlaybackController& playback() const { return playback_; }
    // Etappe 3c: Senderdatenbank (vor begin() setzen). Einziger
    // Auswahlpfad fuer Radio-Menue, Web-UI und SCPI: selectStation().
    void setStationStore(stationstore::StationStore* store) { store_ = store; }
    stationstore::StationStore* stationStore() const { return store_; }
    // Sender per ID auswaehlen (persistiert "aktuell"), konfigurieren und
    // spielen; bei erfolgreichem Start in die MRU-Liste aufnehmen.
    bool selectStation(const char* stationId);
    bool radioPeer(const IPAddress& ip) const {
        return hasClient_ && session_.initialized() && remoteIp_ == ip;
    }
    bool browserStation() const { return browserStation_; }
    const std::string& directoryInfo() const { return directoryInfo_; }
    uint16_t directoryRate() const { return directoryRate_; }
    bool playBrowserStation(const rb::Station& row);
    // Sender konfigurieren (nullptr = Wert behalten, format 0 = ableiten).
    // false = URL ungueltig ( playback_.lastError gesetzt).
    bool configureStation(const char* name, const char* url, char format,
                          uint8_t bitrateKbps);
    bool play();
    bool stopPlayback();
    bool restartPlayback();  // wie play(): q + s gegen Erstkonfiguration
    bool setVolume(uint8_t volume0to100);
    // Etappe 3d.2: Streamingmodus der aktuellen Konfiguration setzen
    // (wirkt ab naechstem Start; persistiert bei bekanntem Sender).
    bool setStreamMode(streamresolver::StreamMode mode);
    const StreamProxy* streamProxy() const { return proxy_; }
    // Nur aus dem loopTask vor einem synchronen TLS-Handshake.
    void releaseTlsBuffers();

   private:
    void handleFrame(const slimproto::Frame& frame);
    bool sendFrame(const char opcode[4], const uint8_t* payload,
                   size_t payloadLen);
    bool sendStrmKeepalive();
    void pollKeepalive();
    void pollPlayback();
    bool sendInitialisation();
    void closeClient(const char* reason);

    // 3b-Aktionen
    bool sendStrmStop();
    bool resolveTargetIp(const streamurl::ParsedUrl& target,
                         uint8_t ipOut[4]);
    // DNS + 'strm q' + 'strm s' fuer ein Ziel; setzt bei Erfolg den
    // Start-Zeitstempel im Controller. Fehlschlag -> Controller FAILED.
    bool dispatchStart(const streamurl::ParsedUrl& target, char format);
    bool handleRespFrame(const uint8_t* payload, size_t len);
    // Etappe 3d.2: interner Start (preserve = Reconnect-Zaehler behalten).
    // forceResolve: Neustart nach HTTP->HTTPS-Redirect des Radios
    // (H4-Hardwarebefund 2026-12-15): Ohne erzwungene Aufloesung
    // wuerde der AUTO-HTTP-Start erneut direkt an das Radio gehen
    // und der 301er sich endlos wiederholen.
    bool playInternal(bool preserveReconnect, bool forceResolve = false);
    // Stream-Aufloesung auf dem Geraet (Redirects/Playlisten/Proxy-Ziel):
    // synchroner Fetch mit Timeout; false = Fehler im Controller gesetzt.
    bool resolveStationStream(streamresolver::ResolvedStream& out);
    // strm s an den eigenen Proxy (IP:9001 + Token-Pfad) senden.
    bool dispatchProxyStart(char format);
    // Nach Fehlschlag begrenzte Wiederverbindung planen (3d.4).
    void maybeScheduleReconnect(bool retryable);

    WiFiServer server_{3483};
    WiFiClient client_;
    bool hasClient_ = false;
    slimproto::Parser parser_;
    PlayerSession session_;
    uint8_t txBuf_[1024];  // groesstes Frame: strm-s (24 + Request < 768)
    IPAddress remoteIp_;
    uint16_t remotePort_ = 0;
    uint32_t lastKeepaliveMs_ = 0;
    bool keepaliveActive_ = false;
    radioio::Outbox<2048> output_;
    radioio::Resume resume_;
    uint32_t lastRx_=0;

    PlaybackController playback_;
    bool browserStation_ = false;
    std::string directoryInfo_;
    uint16_t directoryRate_ = 0;
    stationstore::StationStore* store_ = nullptr;  // Etappe 3c
    // buildStreamStartCommand copies the request before sendFrame uses txBuf_.
    char* requestBuffer() {
        static_assert(sizeof(txBuf_) >= streamurl::kMaxRequest, "Request capacity");
        return reinterpret_cast<char*>(txBuf_);
    }
    uint8_t startPayload_[24 + streamurl::kMaxRequest] = {0};
    // Etappe 3d.2: Proxy + Puffer liegen auf dem Heap (einmalig in
    // begin() alloziert), sonst ueberschreitet das statische DRAM
    // (interne SRAM, kein PSRAM) sein Segmentlimit.
    StreamProxy* proxy_ = nullptr;
    char* fetchHead_ = nullptr;             // Resolver-Kopfpuffer (2048)
    uint8_t* playlistBuf_ = nullptr;        // Playlist-Koerper (8192+1)
};
