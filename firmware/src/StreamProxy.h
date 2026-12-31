#pragma once
#include "StreamProgress.h"

// Arduino-Glue des Streaming-Proxys (Etappe 3d.2, nur Geraet, nicht
// host-testbar): lauscht auf config::kProxyPort, akzeptiert genau eine
// Radio-Verbindung mit Token-Pfad (/proxy/<n>), oeffnet genau eine
// Upstream-Verbindung zur aufgeloesten Station (HTTP oder HTTPS mit
// Zertifikatspruefung via eingebautem CA-Bundle, NTP-Zeitsync) und
// schiebt die komprimierten Audiodaten ueber einen festen Ringpuffer
// (kein Dekodieren/Transkodieren) zum Radio. Chunked-Transfer wird
// dekodiert, ICY-Metadaten werden beobachtet und - wenn der Upstream
// icy-metaint liefert - wie im Direktpfad unveraendert durchgereicht
// (Radio parst sie selbst, hart belegt 3b/3c). Kein offener Proxy:
// nur aktive Session mit Token, nur ein Upstream, nur ein Radio.
//
// Die reine Logik (RingBuffer/HttpChunkedDecoder/IcyMetadata/
// StreamResolver) ist host-getestet; hier steht nur Socket-/
// Zustands-Glue. Siehe docs/HTTPS_PROXY.md und docs/ICY_METADATA.md.
#include <Arduino.h>
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <WiFiClientSecure.h>  // typedef WiFiClientSecure (ESP32 4.0)

#include <cstddef>
#include <cstdint>

#include "HttpChunkedDecoder.h"
#include "IcyMetadata.h"
#include "PlaybackController.h"
#include "RingBuffer.h"
#include "StreamResolver.h"

// TLS-Heap-Reserve (H3-Hardwarebefund, 2026-12-14): Die erste
// TLS-Verbindung seit dem Boot gelingt, jede weitere scheitert in der
// CA-Bundle-Pruefung mit PSA_ERROR_INSUFFICIENT_MEMORY (-141), obwohl
// genug freier Heap gemeldet wird (Fragmentierung: kein ausreichend
// grosser zusammenhaengender Block mehr fuer mbedTLS/PSA). Belegter
// Workaround: einen grossen Block ab Boot reservieren, ihn vor jedem
// TLS-Handshake freigeben (garantiert zusammenhaengender Block) und
// ihn erst nach vollstaendigem Schliessen der TLS-Sitzung (Puffer
// freigegeben) erneut belegen - nur im Resolver via RAII-Waechter in
// fetchOnce und nur bis zum naechsten Handshake. KEINE Dauerreserve
// (Boot/Leerlauf): Sie hungert malloc aus (abort() im menustatus-
// Aufbau, Hardwarebefund 2026-12-14, Ursache plausibel).
// Zertifikatspruefung bleibt
// unveraendert aktiv (kein setInsecure, D-038).
namespace tlsreserve {
void logHeap(const char* label);
// Block belegen, falls aktuell frei (nach dem Schliessen einer
// Resolver-TLS-Sitzung und vor TLS-Versuchen; absteigende Groessen,
// kein Warten/Fehler bei Misserfolg).
void acquire();
// Block vor einem TLS-Handshake freigeben (idempotent) + Heap loggen.
void releaseForTls();
}  // namespace tlsreserve

class StreamProxy {
   public:
    void begin(uint16_t port);
    // Periodisch aus SlimProtoServer::poll() rufen (non-blocking, ausser
    // connect()/Zeitsync-Warten mit engem Timeout, s. .cpp).
    void poll(PlaybackController& playback);
    // Neue Session fuer ein aufgeloestes Ziel starten. Der SlimProto-
    // Glue weist das Radio per strm s an IP:port + tokenPath() an.
    // expectedRadioIp (nullptr/0.0.0.0 = beliebig): Nur dieser Client
    // (die SlimProto-IP des Players) wird als Radio akzeptiert - kein
    // offener Proxy fuer fremde LAN-Clients.
    bool start(const streamresolver::ResolvedStream& resolved,
               const IPAddress* expectedRadioIp = nullptr);
    // Session beenden (Stop/Senderwechsel/Player weg): alles schliessen.
    void stop(const char* reason);
    // Ring-Speicher freigeben, wenn keine Session aktiv ist (vor
    // TLS-Aufloesung genutzt, s. SlimProtoServer::resolveStationStream):
    // Der 16-KB-Ring wuerde sonst nach der ersten Proxy-Session
    // dauerhaft im Heap liegen und TLS-Handshakes (PSA -141) behindern.
    // Naechste Proxy-Session alloziert ihn lazy nach dem Connect neu.
    void releaseRingStorage();
    void manualStart() { progress_.manualStart(); }
    bool active() const { return state_ != State::kIdle; }
    const char* tokenPath() const { return tokenPath_; }

    // Diagnose fuer Web/SCPI (via PlaybackController.setBufferStats).
    uint32_t bufferUsed() const { return static_cast<uint32_t>(ring_.size()); }
    uint32_t bufferCapacity() const {
        return static_cast<uint32_t>(ring_.capacity());
    }
    uint64_t rxBytes() const { return rxBytes_; }
    uint64_t txBytes() const { return txBytes_; }
    uint32_t reconnectCount() const { return reconnectCount_; }
    uint32_t overflowCount() const { return ring_.overflowCount(); }
    uint32_t underflowCount() const { return ring_.underflowCount(); }

    // NTP-Zeitsync fuer TLS (einmalig konfigurieren, hoechstens alle
    // 60 s erneut; wartet bis waitMs auf eine plausible Uhrzeit).
    // true = Uhr plausibel (>= 2023-01-01). Kein Fehler falls false:
    // der TLS-Versuch laeuft trotzdem und meldet Zertifikatsfehler
    // explizit (kein setInsecure-Fallback, jemals).
    static bool syncTimeIfNeeded(uint32_t waitMs);

   private:
    enum class State : uint8_t {
        kIdle = 0,
        kWaitRadio = 1,     // strm s gesendet, Radio verbindet sich
        kReadRadioReq = 2,  // Radio-Request kopfweise lesen
        kConnectUp = 3,     // Upstream verbinden (TCP/TLS)
        kReadUpHeaders = 4, // Upstream-Antwortkopf lesen
        kStream = 5,        // Audio pumpen (Ring -> Radio)
        kReconnectWait = 6, // Upstream-Reconnect mit Backoff
        kError = 7,         // Fehler (Controller wurde informiert)
    };

    static constexpr size_t kIoBytes = 1024;
    static constexpr size_t kHeaderBytes = 2048;
    static constexpr uint32_t kMaxReconnects = 5;

    void closeUpstream();
    void closeRadio();
    Client* upstream();
    int upstreamConnect(const streamurl::ParsedUrl& target);
    // Ring-Speicher einmalig allozieren (lazy: erst nach erfolgreichem
    // Upstream-Connect, damit der TLS-Handshake den grossen Heap-Block
    // zuerst nutzen kann - sonst -141 INSUFFICIENT_MEMORY, H3-Befund).
    bool ensureRingStorage();
    bool sendRadioHeaders(PlaybackController& playback);
    void failSession(PlaybackController& playback, const char* message,
                     int code, bool retryable);
    void syncStats(PlaybackController& playback);
    bool pollStream(PlaybackController& playback);  // true = weiterlaufen

    WiFiServer server_{9001};
    WiFiClient radio_;
    WiFiClient plain_;
    WiFiClientSecure secure_;
    bool useSecure_ = false;

    State state_ = State::kIdle;
    streamurl::ParsedUrl target_{};
    streamresolver::ResolverSession session_;
    char tokenPath_[24] = {0};
    uint32_t tokenCounter_ = 0;

    // Fester Ring nach Upstream-Connect (4 bis 64 KiB). Im Leerlauf
    // kann der Speicher vor TLS oder Direktwiedergabe freigegeben werden.
    uint8_t* ringStorage_ = nullptr;
    size_t ringCapacity_ = 0;
    RingBuffer ring_;
    HttpChunkedDecoder chunked_;
    bool chunkedMode_ = false;
    icy::Filter icy_;
    uint32_t metaint_ = 0;
    bool headersSent_ = false;
    char contentType_[64] = {0};
    char icyName_[64] = {0};
    // Weitere ICY-Kopffelder des Upstreams: werden - wie beim
    // Direktpfad vom Radio selbst gelesen - an das Radio
    // weitergereicht (Anzeige dort *unbelegt*, Weitergabe = parse 3d.3).
    char icyGenre_[64] = {0};
    char icyDescription_[96] = {0};
    char icyUrl_[256] = {0};
    uint16_t icyBitrateKbps_ = 0;
    char lastIcyTitle_[icy::kMaxTitle] = {0};

    // Nach der Token-Pruefung wird der Radio-Request nicht mehr gelesen.
    // Erst dann folgt der Upstream-Kopf, daher reicht ein gemeinsamer Puffer.
    uint8_t header_[kHeaderBytes];
    size_t radioReqLen_ = 0;
    size_t upHeadLen_ = 0;
    // Chunked-Koerperrest aus dem Kopfsegment scheibenweise aus
    // header_ speisen (Rest kann groesser als der IO-Puffer sein).
    size_t upRestOff_ = 0;
    size_t upRestEnd_ = 0;
    IPAddress expectedRadioIp_;
    bool hasExpectedRadioIp_ = false;
    uint32_t stateSinceMs_ = 0;
    uint32_t nextReconnectMs_ = 0;
    uint32_t reconnectCount_ = 0;
    uint64_t rxBytes_ = 0;
    uint64_t txBytes_ = 0;
    streamprogress::Monitor progress_;
    int writeError_ = 0;

    uint8_t pending_[2 * kIoBytes];  // dekodiert, wartet auf ICY-Filter
    size_t pendingLen_ = 0;
    uint8_t chunkLeft_[kIoBytes];  // Chunked-Rest bei vollem Ausgabeziel
    size_t chunkLeftLen_ = 0;
};
