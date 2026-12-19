#pragma once

// Kleiner HTTP-Server auf Port 9000 (Etappen 3a/3b):
//  - GET  /            -> Diagnose-/Steuerungsseite (WebPage, Etappe 3b):
//                         Status + Sender/URL setzen, Play/Stop/Restart,
//                         Lautstaerke (GET-Parameter action=/vol=)
//  - POST /cometd      -> Bayeux-Handshake/Connect/Subscribe + Slim-Stubs
//  - POST /jsonrpc.js  -> nur serverstatus (sonst leeres Ergebnis)
// Alles andere: 404 mit Log. Menues sind spaetere Etappen.
//
// Zwei Client-Slots wie bei LMS (Versuch 3, docs/PROTOCOL.md §10):
//  - Anfrage-Slot: Handshake, slim/subscribe, JSON-RPC (kurzlebig).
//  - Streaming-Slot: Die /meta/connect-Antwort (streaming) bleibt als
//    chunked HTTP-Verbindung dauerhaft offen; abonnierte Daten
//    (serverstatus/firmwarestatus) werden darueber gepusht, serverstatus
//    zusaetzlich alle 60 s (subscribe:60) und bei Player-Statuswechsel.
//    Schliessen des Streaming-Slots verwirft SqueezePlay die Sitzung
//    (Hardwaretest 3a: UI-Fehler + SlimProto-Reconnect-Zyklen).
#include <Arduino.h>
#include <WiFi.h>

#include <string>
#include <vector>

#include "PlayerSession.h"
#include "SlimProtoServer.h"
#include "WebPage.h"  // WebStatus + PageSink fuer respondWebPage

class HttpServer {
   public:
    void begin(uint16_t port);
    void poll();
    void setSession(const PlayerSession* session) { session_ = session; }
    // Wiedergabe-Steuerung fuer die Weboberflaeche (Etappe 3b).
    void setSlimProto(SlimProtoServer* slim) { slim_ = slim; }
    void setBrowser(rb::RadioBrowserClient* browser) { browser_ = browser; }
    void setStationSaver(bool (*save)()) { saveStations_=save; }
    uint32_t requestCount() const { return requestCount_; }

   private:
    struct CometdOutcome {
        std::string body;  // JSON-Array fuer die normale Antwort
        bool streamingConnect = false;  // /meta/connect (streaming) enthalten
    };

    void closeClient(const char* reason);
    void closeStreamClient(const char* reason, bool discardPending = true);
    void clearSubscriptions();
    bool requestComplete(size_t& headerEndOut, size_t& contentLengthOut);
    void processRequest();
    // Eigentliche Verarbeitung hinter der bad_alloc-Schranke in
    // processRequest() (D-054): String-Aufbauten der CometD-/
    // JSON-RPC-Pfade duerfen bei fragmentiertem Heap nicht zum
    // abort() fuehren, sondern degradieren zu Verbindungsabbruch.
    void processRequestImpl();
    void respond(int code, const char* contentType, const std::string& body);
    void respondSimple(int code, const char* text);
    // Statusseite (GET /) als chunked HTTP-Antwort in kleinen
    // Fragmenten direkt ins Socket schreiben (WebPage-PageSink):
    // kein grosser Seiten-String, kein behaltener 16-KB-Puffer im
    // Heap - beides stoerte/abortierte im Hardwaretest H11
    // (D-049/D-050). Damit bleibt die Seite auch waehrend einer
    // ProxySession verfuegbar, ohne den TLS-Handshake-Block zu
    // zerschneiden.
    void respondWebPage(const WebStatus& status);
    // Einen nicht-leeren Datenblock als einen HTTP-Chunk schreiben
    // (Groessenzeile + Daten + CRLF), ohne Allokation.
    void writeChunkData(WiFiClient& client, const char* data, size_t len);
    CometdOutcome handleCometd(const std::string& body);
    std::string handleJsonRpc(const std::string& body);
    // Verarbeitet eine /slim/*-Nachricht vollstaendig (Etappe 3c):
    // parst Tokens/Parameter aus dem Element und liefert Ergebnisdaten
    // (inkl. Seiteneffekte Play/Stop/Lautstaerke/Senderauswahl).
    std::string dataForSlimCommand(const std::string& elementBody, bool defer=false);
    void pollBrowser();
    std::string browseChannel_, browseId_;
    long browseOffset_=0, browseCount_=0;
    uint32_t browseRevision_=0;
    // Playerstatus in LMS-Form aus aktuellem Zustand (3c). forcePlaying
    // meldet eine gerade abgesetzte Play-Aktion als "play", bevor RESP/
    // cont den Erfolg bestaetigen (wie LMSs synchrone Playlist-Aktion).
    std::string currentPlayerStatusData(bool forcePlaying);
    // Anzeige-Titel wie im Playerstatus: META-Titel, sonst Sendername.
    std::string currentPlayerTitle();
    std::string serverStatusData();
    std::string playerEntryJson();
    std::string generateClientId();
    void pollRequestClient();
    void pollStreamClient();
    void pollPushes();
    void writeChunk(WiFiClient& client, const std::string& payload);
    // Event als Chunk "[<event>]" schreiben, ohne eine neue
    // std::string-Kopie zu bauen: Die fruehere Form `"[" + event + "]"`
    // loeste bei fragmentiertem Heap per bad_alloc -> abort() die
    // Firmware aus (Hardwarebefund H11, 2026-12-15; Backtrace
    // HttpServer::processRequest/flushPendingStreamEvents).
    void writeEventChunk(WiFiClient& client, const std::string& event);
    size_t flushPendingStreamEvents();
    void pushServerStatusNow(uint32_t nowMs);

    WiFiServer server_{9000};
    rb::RadioBrowserClient* browser_ = nullptr;
    WiFiClient client_;         // Anfrage-Slot (Handshake/Subscribe/JSON-RPC)
    bool hasClient_ = false;
    WiFiClient streamClient_;   // Streaming-Slot (/meta/connect, chunked)
    bool hasStream_ = false;
    const PlayerSession* session_ = nullptr;
    SlimProtoServer* slim_ = nullptr;  // Playback-Steuerung (3b-Web-UI)

    static constexpr size_t kRequestCap = 4096;
    char reqBuf_[kRequestCap];
    size_t reqLen_ = 0;
    uint32_t clientSinceMs_ = 0;
    uint32_t lastActivityMs_ = 0;
    uint32_t requestCount_ = 0;
    uint32_t handshakeCounter_ = 0;
    std::string clientId_;  // zuletzt vergebene CometD-Client-ID (8 hex)
    IPAddress remoteIp_;

    // Slim-Abonnements ueber die Streaming-Verbindung (Etappe 3a: nur
    // serverstatus periodisch; firmwarestatus nur initial beim Subscribe).
    bool subServerStatus_ = false;
    bool subFirmwareStatus_ = false;
    // Etappe 3c: playerstatus-Abo (Push bei Play-/Volumenwechsel).
    std::string subPlayerChannel_;
    std::string subPlayerIdRaw_;
    bool lastPlaying_ = false;
    uint8_t lastPushedVolume_ = 0;
    bool playerPushKnown_ = false;
    bool resumePlayer_ = false;
    uint8_t presetMask_ = 0;
    bool (*saveStations_)() = nullptr;
    std::string displayChannel_, displayId_;
    bool lastPushedWaiting_ = false;
    std::string lastPushedStation_;
    // Power-Zustand des Radios (['power','0'/'1'] vom Radio, 3c/D-034);
    // power aus stoppt die Wiedergabe wie LMS.
    bool playerPower_ = true;
    bool lastPushedPower_ = true;
    // Pause-Zustand des Radios (['pause','1'] / ['mode','stop']): Stream
    // gestoppt, Playlist-Eintrag bleibt (Playerstatus mode "pause"),
    // Play setzt ohne Neuwahl fort (3c-Hardwaretest: "Nichts"-Bug).
    bool playerPaused_ = false;
    bool lastPushedPaused_ = false;
    std::string lastPushedTitle_;  // META-/Sendertitel des letzten Pushes
    // playlist_timestamp fuer den Playerstatus (LMS-Form): muss sich bei
    // Sender-/Playwechsel aendern, sonst loest Player.lua kein
    // playerPlaylistChange aus und das Now-Playing-Fenster oeffnet nicht
    // (Hardwaretest 3c). Nur wachsend, aus millis() abgeleitet.
    double playlistTs_ = 0.0;
    std::string tsStationName_;
    std::string tsTitle_;
    bool tsPlaying_ = false;
    double nextPlaylistTimestamp();
    std::string subStatusChannel_;   // z. B. "/<cid>/slim/serverstatus"
    std::string subStatusIdRaw_;     // id des Subscribe-Elements (roh)
    uint32_t lastStatusPushMs_ = 0;
    bool lastPlayerConnected_ = false;
    bool playerConnKnown_ = false;
    std::vector<std::string> pendingStreamEvents_;
};
