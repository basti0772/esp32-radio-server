#include "PlaybackController.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#include "IcyMetadata.h"

namespace {

void copyStr(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    std::strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

bool containsIgnoreCase(const char* haystack, const char* needle) {
    if (haystack == nullptr || needle == nullptr || needle[0] == '\0') {
        return false;
    }
    const size_t nlen = std::strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; ++i) {
        size_t j = 0;
        while (j < nlen && haystack[i + j] != '\0' &&
               std::tolower(static_cast<unsigned char>(haystack[i + j])) ==
                   std::tolower(static_cast<unsigned char>(needle[j]))) {
            ++j;
        }
        if (j == nlen) return true;
    }
    return false;
}

bool locationIsHttps(const char* location) {
    if (location == nullptr) return false;
    while (*location == ' ' || *location == '\t') ++location;
    return (location[0] == 'h' || location[0] == 'H') &&
           (location[1] == 't' || location[1] == 'T') &&
           (location[2] == 't' || location[2] == 'T') &&
           (location[3] == 'p' || location[3] == 'P') &&
           (location[4] == 's' || location[4] == 'S') && location[5] == ':';
}

}  // namespace

void PlaybackController::clearError() {
    lastError_[0] = '\0';
    lastErrorCode_ = playerror::kNone;
}

void PlaybackController::setError(const char* message, int code) {
    copyStr(lastError_, sizeof(lastError_), message);
    lastErrorCode_ = code;
}

void PlaybackController::fail(const char* message, int code) {
    setError(message != nullptr ? message : "Wiedergabe fehlgeschlagen", code);
    state_ = PlayState::kFailed;
}

bool PlaybackController::setStation(const char* name, const char* url,
                                    char format, uint8_t bitrateKbps) {
    StationConfig next = station_;
    streamurl::ParsedUrl parsed;
    const char* effectiveUrl = url != nullptr ? url : station_.url;
    if (!streamurl::parseStreamUrl(effectiveUrl, parsed)) {
        // Ungueltige Konfiguration ablehnen, alten Zustand (z. B.
        // laufende Wiedergabe) nicht stoeren; Fehler wird angezeigt.
        setError("Ungueltige Stream-URL", playerror::kInvalidUrl);
        return false;
    }
    if (name != nullptr && name[0] != '\0') {
        copyStr(next.name, sizeof(next.name), name);
    } else if (next.name[0] == '\0') {
        copyStr(next.name, sizeof(next.name), parsed.host);
    }
    copyStr(next.url, sizeof(next.url), effectiveUrl);
    if (format == 'm' || format == 'a') {
        next.format = format;
    } else {
        next.format = streamurl::inferFormatFromUrl(effectiveUrl, 'm');
    }
    next.bitrateKbps = bitrateKbps;
    station_ = next;
    // Aufloesungs-Vorschau auf den neuen Sender zuruecksetzen, damit
    // Web/SCPI bis zum naechsten Start keine Werte des alten Senders
    // (aufgeloeste URL/Format/Bitrate) zeigen.
    copyStr(resolvedUrl_, sizeof(resolvedUrl_), station_.url);
    resolvedFormat_ = streamresolver::AudioFormat::kUnknown;
    resolvedBitrateKbps_ = station_.bitrateKbps;
    effectiveMode_ =
        streamresolver::chooseEffectiveMode(station_.streamMode, parsed);
    currentFormat_ = station_.format;
    bufferUsed_ = 0;
    bufferCapacity_ = 0;
    rxBytes_ = 0;
    txBytes_ = 0;
    proxyReconnects_ = 0;
    // Frische Konfiguration loescht einen alten Fehler und beendet einen
    // FAILED-Zustand (neuer Versuch ist explizit ueber Play zu starten).
    // Eine geplante Wiederverbindung gehoert zum alten Sender.
    cancelReconnect();
    if (state_ == PlayState::kFailed || state_ == PlayState::kReconnecting ||
        state_ == PlayState::kStopped) {
        state_ = PlayState::kIdle;
    }
    clearError();
    return true;
}

bool PlaybackController::setUrl(const char* url) {
    if (url == nullptr || url[0] == '\0') {
        setError("Leere Stream-URL", playerror::kInvalidUrl);
        return false;
    }
    // Name/Format/Bitrate: bestehender Name bleibt (ausser leer),
    // Format wird aus der neuen URL abgeleitet, Bitrate unbekannt.
    const bool hadName = station_.name[0] != '\0';
    char savedName[64];
    std::strncpy(savedName, station_.name, sizeof(savedName) - 1);
    savedName[sizeof(savedName) - 1] = '\0';
    if (!setStation(hadName ? savedName : nullptr, url, 0, 0)) {
        return false;
    }
    return true;
}

void PlaybackController::setConfiguredStreamInfo(
    streamresolver::StreamMode mode, const char* expectedContentType,
    streamresolver::StreamKind playlistKind, bool metadataExpected,
    const char* logoUrl) {
    station_.streamMode = mode;
    copyStr(station_.expectedContentType,
            sizeof(station_.expectedContentType), expectedContentType);
    station_.playlistKind = playlistKind;
    station_.metadataExpected = metadataExpected;
    copyStr(station_.logoUrl, sizeof(station_.logoUrl), logoUrl);
}

void PlaybackController::setResolvedStream(
    const streamresolver::ResolvedStream& resolved) {
    if (resolved.finalUrlText[0] != '\0') {
        copyStr(resolvedUrl_, sizeof(resolvedUrl_), resolved.finalUrlText);
    }
    if (resolved.contentType[0] != '\0') {
        copyStr(contentType_, sizeof(contentType_), resolved.contentType);
    }
    if (resolved.icyName[0] != '\0') {
        copyStr(streamName_, sizeof(streamName_), resolved.icyName);
    } else if (resolved.title[0] != '\0') {
        copyStr(streamName_, sizeof(streamName_), resolved.title);
    }
    effectiveMode_ = streamresolver::chooseEffectiveMode(
        station_.streamMode, resolved.finalUrl);
    resolvedFormat_ = resolved.format;
    if (resolved.format == streamresolver::AudioFormat::kMp3) {
        currentFormat_ = 'm';
    } else if (resolved.format == streamresolver::AudioFormat::kAac) {
        currentFormat_ = 'a';
    }
    resolvedBitrateKbps_ = resolved.icyBitrateKbps != 0
                               ? resolved.icyBitrateKbps
                               : station_.bitrateKbps;
    if (resolved.icyMetaint != 0) metaint_ = resolved.icyMetaint;
}

void PlaybackController::setEffectiveMode(
    streamresolver::EffectiveStreamMode mode, const char* resolvedUrl) {
    effectiveMode_ = mode;
    if (resolvedUrl != nullptr && resolvedUrl[0] != '\0') {
        copyStr(resolvedUrl_, sizeof(resolvedUrl_), resolvedUrl);
    }
}

void PlaybackController::setLastStatus(const char* status) {
    copyStr(lastStatus_, sizeof(lastStatus_), status);
}

void PlaybackController::setBufferStats(uint32_t usedBytes,
                                        uint32_t capacityBytes, uint64_t rxBytes,
                                        uint64_t txBytes,
                                        uint32_t proxyReconnects) {
    bufferUsed_ = usedBytes;
    bufferCapacity_ = capacityBytes;
    rxBytes_ = rxBytes;
    txBytes_ = txBytes;
    proxyReconnects_ = proxyReconnects;
}

bool PlaybackController::scheduleReconnect(uint32_t nowMs, bool retryable) {
    constexpr uint32_t kMaxAttempts = 5;
    if (!retryable) return false;
    if (reconnectAttempts_ >= kMaxAttempts) {
        setError("Wiederverbindung erschoepft", playerror::kReconnectExhausted);
        state_ = PlayState::kFailed;
        nextReconnectMs_ = 0;
        return false;
    }
    uint32_t delayMs = 1000u << reconnectAttempts_;
    if (delayMs > 30000u) delayMs = 30000u;
    ++reconnectAttempts_;
    nextReconnectMs_ = nowMs + delayMs;
    if (lastErrorCode_ == playerror::kNone) {
        setError("Stream unterbrochen, Wiederverbindung geplant",
                 playerror::kDsco);
    }
    state_ = PlayState::kReconnecting;
    return true;
}

void PlaybackController::cancelReconnect() {
    reconnectAttempts_ = 0;
    nextReconnectMs_ = 0;
    ++generation_;
}

void PlaybackController::markPlaying() {
    if (state_ == PlayState::kBuffering || state_ == PlayState::kConnecting ||
        state_ == PlayState::kStartSent || state_ == PlayState::kResolving) {
        state_ = PlayState::kPlaying;
    }
    reconnectAttempts_ = 0;
    nextReconnectMs_ = 0;
    clearError();
}

bool PlaybackController::currentTarget(streamurl::ParsedUrl& out) const {
    if (hasCurrentTarget_) {
        out = currentTarget_;
        return out.valid;
    }
    return streamurl::parseStreamUrl(station_.url, out);
}

bool PlaybackController::beginPlay(uint32_t nowMs) {
    return beginPlay(nowMs, false);
}

bool PlaybackController::beginPlay(uint32_t nowMs, bool preserveReconnect) {
    (void)nowMs;
    streamurl::ParsedUrl target;
    if (!streamurl::parseStreamUrl(station_.url, target)) {
        fail("Ungueltige Stream-URL", playerror::kInvalidUrl);
        return false;
    }
    if (!preserveReconnect) cancelReconnect();
    if (target.https && !playerCanHttps_ &&
        station_.streamMode == streamresolver::StreamMode::kDirect) {
        // D-018: Explizit direkt gewaehltes HTTPS ohne CanHTTPS im HELO
        // bleibt ein Fehler. AUTO/PROXY loest das Glue ueber den Proxy
        // auf (3d.2) und darf hier beginnen (RESOLVING folgt im Glue).
        fail("HTTPS-Direktstream nicht moeglich (Player ohne CanHTTPS)",
             playerror::kHttpsNotDirect);
        return false;
    }
    currentTarget_ = target;
    hasCurrentTarget_ = true;
    redirectSession_.begin(station_.url);
    currentFormat_ = station_.format;
    effectiveMode_ = streamresolver::chooseEffectiveMode(station_.streamMode,
                                                         target);
    // Praeview uebernehmen, Glue bestaetigt nach der Aufloesung.
    copyStr(resolvedUrl_, sizeof(resolvedUrl_), station_.url);
    pendingLocation_[0] = '\0';
    metaint_ = 0;
    contentType_[0] = '\0';
    metaTitle_[0] = '\0';
    metaArtist_[0] = '\0';
    metaStreamUrl_[0] = '\0';
    streamName_[0] = '\0';
    resolvedFormat_ = streamresolver::AudioFormat::kUnknown;
    resolvedBitrateKbps_ = station_.bitrateKbps;
    // Diagnose-Zaehler gehoeren zum neuen Versuch (Direktpfad: keine
    // Proxy-Werte des vorherigen Senders stehen lassen).
    bufferUsed_ = 0;
    bufferCapacity_ = 0;
    rxBytes_ = 0;
    txBytes_ = 0;
    proxyReconnects_ = 0;
    clearError();
    state_ = PlayState::kStartSent;
    return true;
}

void PlaybackController::markStartSent(uint32_t nowMs) {
    startSentMs_ = nowMs;
    if (state_ == PlayState::kIdle) state_ = PlayState::kStartSent;
}

void PlaybackController::applyRedirectTarget(
    const streamurl::ParsedUrl& target) {
    currentTarget_ = target;
    hasCurrentTarget_ = target.valid;
    pendingLocation_[0] = '\0';
}

PlayAction PlaybackController::onResp(uint32_t nowMs,
                                      const slimproto::RespInfo& resp) {
    (void)nowMs;
    if (state_ != PlayState::kStartSent &&
        state_ != PlayState::kConnecting &&
        state_ != PlayState::kBuffering) {
        return PlayAction::kNone;  // veraltete RESP ignorieren
    }
    copyStr(contentType_, sizeof(contentType_), resp.contentType);

    if (resp.status == 0) {
        fail("RESP ohne HTTP-Status", playerror::kHttpStatus);
        return PlayAction::kFailStop;
    }
    if (resp.status >= 200 && resp.status < 300) {
        // Format-Plausibilitaet gegen Content-Type (Sequenz §5.2):
        // harte Mismatches (AAC-Antwort bei MP3-Start und umgekehrt)
        // als Formatfehler werten; generisches "audio/*" bleibt erlaubt.
        // AAC in MP4-Container ist vom Radio nicht als ADTS spielbar
        // (3d.2, *plausibel* aus Formatbyte 'a' = ADTS im HELO/RESP).
        const bool isAacType = containsIgnoreCase(resp.contentType, "aac");
        const bool isMp3Type = containsIgnoreCase(resp.contentType, "mpeg");
        const bool isMp4Type = containsIgnoreCase(resp.contentType, "mp4");
        const char fmt = currentFormat();
        if (isMp4Type) {
            fail("AAC in MP4-Container nicht unterstuetzt", playerror::kFormat);
            return PlayAction::kFailStop;
        }
        if (fmt == 'm' && isAacType) {
            fail("Sender liefert AAC, MP3 gestartet", playerror::kFormat);
            return PlayAction::kFailStop;
        }
        if (fmt == 'a' && isMp3Type && !isAacType) {
            fail("Sender liefert MP3, AAC gestartet", playerror::kFormat);
            return PlayAction::kFailStop;
        }
        metaint_ = resp.hasMetaint ? resp.icyMetaint : 0;
        state_ = PlayState::kPlaying;
        reconnectAttempts_ = 0;
        nextReconnectMs_ = 0;
        clearError();
        if (metaint_ != 0) {
            resolvedFormat_ = fmt == 'a' ? streamresolver::AudioFormat::kAac
                                         : streamresolver::AudioFormat::kMp3;
        }
        return PlayAction::kSendCont;
    }
    if (resp.status >= 300 && resp.status < 400) {
        if (!resp.hasLocation || resp.location[0] == '\0') {
            fail("Redirect ohne Location", playerror::kRedirect);
            return PlayAction::kFailStop;
        }
        if (locationIsHttps(resp.location) && !playerCanHttps_ &&
            station_.streamMode == streamresolver::StreamMode::kDirect) {
            fail("Redirect auf HTTPS nicht direkt moeglich",
                 playerror::kHttpsNotDirect);
            return PlayAction::kFailStop;
        }
        if (!streamresolver::isRedirectStatus(resp.status)) {
            fail("Redirect-Status ohne Weiterleitung", playerror::kRedirect);
            return PlayAction::kFailStop;
        }
        copyStr(pendingLocation_, sizeof(pendingLocation_), resp.location);
        // Zentrale Session: max. 5 Redirects + Schleifenerkennung (3d.1).
        if (!redirectSession_.onRedirect(resp.location)) {
            setError(redirectSession_.errorText()[0] != '\0'
                         ? redirectSession_.errorText()
                         : "Redirect fehlgeschlagen",
                     playerror::kRedirect);
            state_ = PlayState::kFailed;
            return PlayAction::kFailStop;
        }
        return PlayAction::kFollowRedirect;
    }
    char msg[96];
    std::snprintf(msg, sizeof(msg), "HTTP %u vom Sender",
                  static_cast<unsigned>(resp.status));
    fail(msg, playerror::kHttpStatus);
    return PlayAction::kFailStop;
}

void PlaybackController::onStatEvent(const char eventCode[5],
                                     uint32_t nowMs) {
    (void)nowMs;
    if (eventCode == nullptr) return;
    if (std::memcmp(eventCode, "STMs", 4) == 0) {
        if (state_ == PlayState::kStartSent ||
            state_ == PlayState::kConnecting ||
            state_ == PlayState::kBuffering ||
            state_ == PlayState::kResolving) {
            markPlaying();
        }
    } else if (std::memcmp(eventCode, "STMn", 4) == 0) {
        if (active()) {
            fail("Format nicht unterstuetzt (STMn)", playerror::kFormat);
        }
    } else if (std::memcmp(eventCode, "STMu", 4) == 0) {
        ++underrunCount_;
    }
    // STMf (Close) bewusst nicht als Fehler: Der Senderwechsel laeuft
    // ueber 'strm q'; das Datenkanal-Ende meldet DSCO (s. Spezifikation).
}

bool PlaybackController::onDsco(uint8_t reason, uint32_t nowMs) {
    (void)nowMs;
    if (reason == 0) {
        if (state_ == PlayState::kPlaying) {
            state_ = PlayState::kIdle;
            metaTitle_[0] = '\0';
            return false;
        }
        return false;
    }
    if (active()) {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "Datenkanal beendet (DSCO %u)",
                      static_cast<unsigned>(reason));
        fail(msg, playerror::kDsco);
        return true;
    }
    return false;
}

PlayAction PlaybackController::poll(uint32_t nowMs, uint32_t respTimeoutMs) {
    if (reconnectDue(nowMs)) {
        return PlayAction::kReconnect;
    }
    if ((state_ == PlayState::kStartSent ||
         state_ == PlayState::kConnecting) &&
        nowMs - startSentMs_ >= respTimeoutMs && startSentMs_ != 0) {
        fail("Keine Antwort vom Sender (RESP-Timeout)",
             playerror::kRespTimeout);
        return PlayAction::kFailStop;
    }
    return PlayAction::kNone;
}

bool PlaybackController::requestStop() {
    const bool wasActive = active();
    // Manueller Stopp bricht jede geplante Wiederverbindung ab (3d.4):
    // kein stiller Neustart nach Pause/Stop/Senderwechsel.
    cancelReconnect();
    if (state_ != PlayState::kIdle) {
        state_ = PlayState::kStopped;
    }
    metaTitle_[0] = '\0';
    metaArtist_[0] = '\0';
    // Fehler bleibt zur Anzeige stehen; Zustand STOPPED getrennt davon.
    return wasActive;
}

void PlaybackController::onPlayerDisconnected() {
    if (active()) {
        setError("Player-Verbindung verloren", playerror::kPlayerGone);
    }
    cancelReconnect();
    state_ = PlayState::kIdle;
    metaTitle_[0] = '\0';
    metaArtist_[0] = '\0';
}

const char* PlaybackController::stateName() const {
    switch (state_) {
        case PlayState::kIdle: return "IDLE";
        case PlayState::kStartSent: return "START_SENT";
        case PlayState::kPlaying: return "PLAYING";
        case PlayState::kFailed: return "FAILED";
        case PlayState::kResolving: return "RESOLVING";
        case PlayState::kConnecting: return "CONNECTING";
        case PlayState::kBuffering: return "BUFFERING";
        case PlayState::kReconnecting: return "RECONNECTING";
        case PlayState::kStopped: return "STOPPED";
    }
    return "?";
}

const char* PlaybackController::extendedStateName() const {
    // Anzeigeform aus 3d (Web/SCPI): START_SENT zaehlt als CONNECTING,
    // FAILED als ERROR; alle anderen Namen sind identisch.
    switch (state_) {
        case PlayState::kIdle: return "IDLE";
        case PlayState::kStartSent: return "CONNECTING";
        case PlayState::kPlaying: return "PLAYING";
        case PlayState::kFailed: return "ERROR";
        case PlayState::kResolving: return "RESOLVING";
        case PlayState::kConnecting: return "CONNECTING";
        case PlayState::kBuffering: return "BUFFERING";
        case PlayState::kReconnecting: return "RECONNECTING";
        case PlayState::kStopped: return "STOPPED";
    }
    return "?";
}

bool PlaybackController::setMetaTitleFromIcy(const uint8_t* data, size_t len) {
    char raw[96] = {0};
    if (!icy::parseStreamTitle(data, len, raw, sizeof(raw))) {
        // Fallback auf den bisherigen Parser (identische Form).
        if (!slimproto::parseIcyStreamTitle(data, len, raw, sizeof(raw))) {
            return false;
        }
    }
    icy::splitArtistTitle(raw, metaArtist_, sizeof(metaArtist_), metaTitle_,
                          sizeof(metaTitle_));
    return metaTitle_[0] != '\0';
}

void PlaybackController::setIcyMetadata(const char* title, const char* artist,
                                        const char* streamUrl) {
    if (title != nullptr) {
        copyStr(metaTitle_, sizeof(metaTitle_), title);
    }
    if (artist != nullptr) {
        copyStr(metaArtist_, sizeof(metaArtist_), artist);
    }
    if (streamUrl != nullptr) {
        copyStr(metaStreamUrl_, sizeof(metaStreamUrl_), streamUrl);
    }
}
