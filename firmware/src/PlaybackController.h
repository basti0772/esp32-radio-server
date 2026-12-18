#pragma once

// Reine Wiedergabe-Logik fuer Etappe 3b (Direkt-Streaming): Sender-
// Konfiguration (Laufzeit), Zustandsautomat IDLE -> START_SENT ->
// PLAYING / FAILED, RESP-/Redirect-/DSCO-/Timeout-Auswertung.
// Kein Netzwerk, keine Arduino-Abhaengigkeit (host-testbar): Der
// SlimProto-Server fuehrt die zurueckgegebenen Aktionen aus (DNS,
// strm q/s senden, cont senden) und meldet Ergebnisse hierher zurueck.
// Belege: docs/SLIMPROTO_PLAYBACK_SEQUENCE.md §4/§6 (Versuch 5) und
// docs/DIRECT_STREAMING.md (Direkt-vs-Proxy-Politik, D-018).
#include <cstddef>
#include <cstdint>

#include "SlimProtoParser.h"
#include "StreamResolver.h"
#include "StreamUrl.h"

enum class PlayState : uint8_t {
    kIdle = 0,         // kein aktiver Startversuch
    kStartSent = 1,    // Legacy: Start gesendet, RESP ausstehend
    kPlaying = 2,      // gueltiges RESP + cont gesendet (oder STMs)
    kFailed = 3,       // letzter Versuch fehlgeschlagen (Fehler gesetzt)
    kResolving = 4,    // Stream wird aufgeloest (Redirects/Playlist/Proxy)
    kConnecting = 5,   // Verbindung/Start zum Ziel laeuft
    kBuffering = 6,    // RESP ok, cont/Pufferphase vor STMs
    kReconnecting = 7, // begrenzte Wiederverbindung geplant
    kStopped = 8,      // manuell gestoppt
};

// Vom Glue auszufuehrende Aktion nach einem Ereignis.
enum class PlayAction : uint8_t {
    kNone = 0,
    kSendCont = 1,        // cont mit metaint aus onResp senden
    kFollowRedirect = 2,  // pendingRedirectLocation() auflösen + neu starten
    kFailStop = 3,        // Fehlerzustand erreicht: strm q senden
    kReconnect = 4,       // Wiederverbindung faellig: Startversuch wiederholen
};

// Fehlercodes (positiv; 0 = kein Fehler). Sichtbar ueber Web-UI/SCPI.
namespace playerror {
constexpr int kNone = 0;
constexpr int kInvalidUrl = 1001;
constexpr int kHttpsNotDirect = 1002;  // kein CanHTTPS im HELO (D-018)
constexpr int kHttpStatus = 1003;      // RESP >= 400 (oder ohne Status)
constexpr int kRespTimeout = 1004;
constexpr int kDsco = 1005;            // Datenkanal-Fehler (Grund != 0)
constexpr int kFormat = 1006;          // STMn / Content-Type-Mismatch
constexpr int kDns = 1007;
constexpr int kRedirect = 1008;        // zu viele / ohne Location / ungueltig
constexpr int kPlayerGone = 1009;      // SlimProto-Verbindung verloren
constexpr int kNoPlayer = 1010;        // Play ohne initialisierten Player
constexpr int kTls = 1011;             // TLS-Verbindungsfehler (Proxy)
constexpr int kCertificate = 1012;     // Zertifikatspruefung fehlgeschlagen
constexpr int kProxy = 1013;           // Proxy-/Upstream-Fehler
constexpr int kBuffer = 1014;          // Puffer-/Speicherfehler
constexpr int kReconnectExhausted = 1015;  // Wiederverbindungen erschoepft
}  // namespace playerror

struct StationConfig {
    char name[64] = {0};
    char url[streamurl::kMaxUrl] = {0};
    char format = 'm';  // SlimProto-Formatbyte: 'm' MP3, 'a' AAC-ADTS
    uint8_t bitrateKbps = 0;  // 0 = unbekannt
    // Etappe 3d: optionale Streaming-Eigenschaften (AUTO-Default).
    streamresolver::StreamMode streamMode = streamresolver::StreamMode::kAuto;
    char expectedContentType[streamresolver::kMaxContentType] = {0};
    streamresolver::StreamKind playlistKind = streamresolver::StreamKind::kUnknown;
    bool metadataExpected = false;
    char logoUrl[streamurl::kMaxUrl] = {0};
};

class PlaybackController {
   public:
    // Laufzeit-Konfiguration setzen. format 0 = aus URL ableiten.
    // name/url nullptr = unveraendert. false = URL ungueltig (Fehler
    // gesetzt, alte Konfiguration bleibt). Aendert den laufenden
    // Zustand nicht; Play/Restart uebernimmt die neue Konfiguration.
    bool setStation(const char* name, const char* url, char format,
                    uint8_t bitrateKbps);
    // Nur URL setzen (Format-Byte wird abgeleitet, Bitrate -> 0,
    // Name bleibt, ausser er war leer -> Hostname). Wie setStation leerer
    // Teiler: false bei ungueltiger URL.
    bool setUrl(const char* url);

    // Etappe 3d: Streamingmodus + optionale Sendereigenschaften setzen
    // (wirkt ab dem naechsten Start). nullptr/leer = unveraendert.
    void setStreamMode(streamresolver::StreamMode mode) {
        station_.streamMode = mode;
    }
    void setConfiguredStreamInfo(streamresolver::StreamMode mode,
                                 const char* expectedContentType,
                                 streamresolver::StreamKind playlistKind,
                                 bool metadataExpected, const char* logoUrl);
    // Ergebnis einer Stream-Aufloesung uebernehmen (Anzeige/SCPI/Web).
    void setResolvedStream(const streamresolver::ResolvedStream& resolved);
    void setEffectiveMode(streamresolver::EffectiveStreamMode mode,
                          const char* resolvedUrl);
    void setLastStatus(const char* status);
    // Puffer-/Proxy-Zaehler fuer Web/SCPI (vom Proxy-Glue gefuelllt).
    void setBufferStats(uint32_t usedBytes, uint32_t capacityBytes,
                        uint64_t rxBytes, uint64_t txBytes,
                        uint32_t proxyReconnects);

    const StationConfig& station() const { return station_; }
    // Ziel des laufenden/letzten Startversuchs (nach Redirects das
    // aktuelle Ziel). Vor dem ersten Start = Stations-URL.
    bool currentTarget(streamurl::ParsedUrl& out) const;

    // HELO-Capability des Players (CanHTTPS) – von SlimProtoServer
    // bei jedem HELO aktualisiert (D-018: HTTPS nie direkt ohne).
    void setPlayerCanHttps(bool v) { playerCanHttps_ = v; }
    bool playerCanHttps() const { return playerCanHttps_; }

    // Startversuch vorbereiten: parst die Stations-URL, prueft die
    // HTTPS-Politik. true = Glue darf jetzt DNS + strm q + strm s senden
    // und danach markStartSent() rufen. false = FAILED gesetzt.
    bool beginPlay(uint32_t nowMs);
    // Wie beginPlay, behaelt aber den Wiederverbindungs-Zaehler.
    bool beginPlay(uint32_t nowMs, bool preserveReconnect);
    void markStartSent(uint32_t nowMs);
    void markResolving() {
        if (state_ == PlayState::kIdle || state_ == PlayState::kReconnecting ||
            state_ == PlayState::kStopped || state_ == PlayState::kFailed ||
            state_ == PlayState::kStartSent || state_ == PlayState::kPlaying) {
            state_ = PlayState::kResolving;
        }
    }
    void markConnecting() {
        if (state_ == PlayState::kResolving || state_ == PlayState::kIdle) {
            state_ = PlayState::kConnecting;
        }
    }
    void markBuffering() {
        if (active()) state_ = PlayState::kBuffering;
    }
    // Nach cont/STMs: tatsaechlich spielend, Wiederverbindung zuruecksetzen.
    void markPlaying();
    // Nach kFollowRedirect: neues Ziel uebernehmen (Glue hat mit
    // streamurl::resolveLocation aufgeloest), dann DNS + q + s, dann
    // markStartSent().
    void applyRedirectTarget(const streamurl::ParsedUrl& target);
    const char* pendingRedirectLocation() const { return pendingLocation_; }

    // RESP empfangen: Status/Header auswerten. Gibt die auszufuehrende
    // Aktion zurueck (kSendCont / kFollowRedirect / kFailStop / kNone
    // bei veralteter RESP ohne aktiven Versuch).
    PlayAction onResp(uint32_t nowMs, const slimproto::RespInfo& resp);

    // STAT-Ereignis (4 Zeichen, z. B. "STMs"). STMs: START_SENT ->
    // PLAYING; STMn -> FAILED (kFormat); STMu -> Underrun-Zaehler.
    void onStatEvent(const char eventCode[5], uint32_t nowMs);

    // DSCO (Datenkanal-Ende): Grund != 0 waehrend START_SENT/PLAYING ->
    // FAILED; Grund 0 waehrend PLAYING -> IDLE (normales Ende).
    // Rueckgabe: true, wenn das Glue ein 'strm q' senden soll.
    bool onDsco(uint8_t reason, uint32_t nowMs);

    // Periodische Pruefung: RESP-Timeout in START_SENT -> FAILED +
    // kFailStop. Sonst kNone.
    PlayAction poll(uint32_t nowMs, uint32_t respTimeoutMs);

    // Stop-Kommando: PLAYING/START_SENT/FAILED -> IDLE.
    // Rueckgabe: true, wenn ein Versuch aktiv war (Glue sendet 'strm q').
    bool requestStop();

    // SlimProto-Verbindung verloren: -> IDLE, Fehler kPlayerGone
    // (nur wenn ein Versuch aktiv war).
    void onPlayerDisconnected();

    // Fehler setzen (-> FAILED mit Code), z. B. DNS-Fehlschlag im Glue.
    void fail(const char* message, int code);

    // Begrenzte automatische Wiederverbindung (Etappe 3d): nach einem
    // retry-faehigen Abbruch RECONNECTING mit Backoff (1,2,4,8,16 s,
    // max. 30 s) und hoechstens 5 Versuchen. Manueller Stopp/Sender-
    // wechsel bricht sie ueber cancelReconnect()/generation_ ab.
    bool scheduleReconnect(uint32_t nowMs, bool retryable = true);
    void cancelReconnect();
    bool reconnectDue(uint32_t nowMs) const {
        return state_ == PlayState::kReconnecting && reconnectAttempts_ > 0 &&
               static_cast<int32_t>(nowMs - nextReconnectMs_) >= 0;
    }
    uint32_t reconnectAttempts() const { return reconnectAttempts_; }
    uint32_t generation() const { return generation_; }

    PlayState state() const { return state_; }
    bool playing() const { return state_ == PlayState::kPlaying; }
    bool active() const {
        return state_ == PlayState::kStartSent ||
               state_ == PlayState::kResolving ||
               state_ == PlayState::kConnecting ||
               state_ == PlayState::kBuffering ||
               state_ == PlayState::kPlaying ||
               state_ == PlayState::kReconnecting;
    }
    const char* stateName() const;
    // Erweiterte Zustandsnamen fuer Web/SCPI: IDLE, RESOLVING,
    // CONNECTING, BUFFERING, PLAYING, RECONNECTING, STOPPED, ERROR.
    const char* extendedStateName() const;
    uint32_t metaint() const { return metaint_; }
    const char* contentType() const { return contentType_; }
    const char* metaTitle() const { return metaTitle_; }
    const char* metaArtist() const { return metaArtist_; }
    const char* streamName() const { return streamName_; }
    // META-Nutzlast auswerten (ICY StreamTitle). true = Titel gesetzt.
    bool setMetaTitleFromIcy(const uint8_t* data, size_t len);
    // Titel/Interpret aus dem Proxy-ICY-Filter uebernehmen.
    void setIcyMetadata(const char* title, const char* artist,
                        const char* streamUrl);
    // Anzeige-Titel: StreamTitle, sonst icy-name, sonst Sendername.
    const char* displayTitle() const {
        if (metaTitle_[0] != '\0') return metaTitle_;
        if (streamName_[0] != '\0') return streamName_;
        return station_.name;
    }
    // Effektives Formatbyte des laufenden Versuchs ('m'/'a'); wird aus
    // der Aufloesung uebernommen, sonst Stationsformat (3d.2 AAC).
    char currentFormat() const {
        return currentFormat_ != 0 ? currentFormat_ : station_.format;
    }
    const char* lastError() const { return lastError_; }
    int lastErrorCode() const { return lastErrorCode_; }
    uint32_t underrunCount() const { return underrunCount_; }
    uint8_t redirectsUsed() const { return redirectSession_.redirects(); }
    uint32_t startSentMs() const { return startSentMs_; }

    // 3d-Diagnose fuer Web/SCPI.
    streamresolver::EffectiveStreamMode effectiveMode() const {
        return effectiveMode_;
    }
    const char* resolvedUrl() const { return resolvedUrl_; }
    streamresolver::AudioFormat resolvedFormat() const { return resolvedFormat_; }
    uint16_t resolvedBitrateKbps() const { return resolvedBitrateKbps_; }
    const char* lastStatus() const { return lastStatus_; }
    const char* metaStreamUrl() const { return metaStreamUrl_; }
    uint32_t bufferUsedBytes() const { return bufferUsed_; }
    uint32_t bufferCapacityBytes() const { return bufferCapacity_; }
    uint64_t rxBytes() const { return rxBytes_; }
    uint64_t txBytes() const { return txBytes_; }
    uint32_t proxyReconnects() const { return proxyReconnects_; }

   private:
    void clearError();
    void setError(const char* message, int code);

    StationConfig station_{};
    streamurl::ParsedUrl currentTarget_{};
    bool hasCurrentTarget_ = false;
    PlayState state_ = PlayState::kIdle;
    bool playerCanHttps_ = false;
    uint32_t startSentMs_ = 0;
    uint32_t metaint_ = 0;
    streamresolver::ResolverSession redirectSession_;
    char pendingLocation_[streamurl::kMaxLocation] = {0};
    char contentType_[64] = {0};
    char metaTitle_[96] = {0};
    char metaArtist_[96] = {0};
    char metaStreamUrl_[256] = {0};
    char streamName_[64] = {0};
    char resolvedUrl_[streamurl::kMaxUrl] = {0};
    streamresolver::EffectiveStreamMode effectiveMode_ =
        streamresolver::EffectiveStreamMode::kDirect;
    streamresolver::AudioFormat resolvedFormat_ =
        streamresolver::AudioFormat::kUnknown;
    uint16_t resolvedBitrateKbps_ = 0;
    char lastStatus_[128] = {0};
    uint32_t bufferUsed_ = 0;
    uint32_t bufferCapacity_ = 0;
    uint64_t rxBytes_ = 0;
    uint64_t txBytes_ = 0;
    uint32_t proxyReconnects_ = 0;
    uint32_t reconnectAttempts_ = 0;
    uint32_t nextReconnectMs_ = 0;
    uint32_t generation_ = 0;
    char currentFormat_ = 'm';
    char lastError_[96] = {0};
    int lastErrorCode_ = playerror::kNone;
    uint32_t underrunCount_ = 0;
};
