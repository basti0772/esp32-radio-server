#include "SlimProtoServer.h"
#include "RadioSocket.h"
#include "StationDisplay.h"

#include <NetworkClientSecure.h>

#include <cstring>
#include <new>

#include "Config.h"
#include "HttpChunkedDecoder.h"
#include "Logger.h"

namespace {

constexpr size_t kFetchHeadBytes = 2048;
constexpr size_t kPlaylistBufferBytes = streamresolver::kMaxPlaylistBytes + 1;

// header-Ende in buf finden (0 = nicht gefunden). Rueckgabe laenge inkl. Ende.
size_t findHeaderEndStatic(const char* buf, size_t len) {
    if (len < 2) return 0;
    for (size_t i = 0; i + 3 < len; ++i) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' &&
            buf[i + 3] == '\n') {
            return i + 4;
        }
    }
    for (size_t i = 0; i + 1 < len; ++i) {
        if (buf[i] == '\n' && buf[i + 1] == '\n') return i + 2;
    }
    return 0;
}

bool pathLooksLikePlaylist(const char* path) {
    if (path == nullptr) return false;
    char buf[streamurl::kMaxPath] = {0};
    std::strncpy(buf, path, sizeof(buf) - 1);
    char* q = std::strchr(buf, '?');
    if (q != nullptr) *q = '\0';
    const size_t n = std::strlen(buf);
    struct Suffix { const char* s; };
    const Suffix suffixes[] = {{".m3u8"}, {".m3u"}, {".pls"}};
    for (const Suffix& suf : suffixes) {
        const size_t sl = std::strlen(suf.s);
        if (n < sl) continue;
        bool ok = true;
        for (size_t i = 0; i < sl; ++i) {
            char c = buf[n - sl + i];
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            if (c != suf.s[i]) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}

// RAII-Wächter für die TLS-Heap-Reserve in fetchOnce: Sein Destruktor
// läuft bei jedem Funktionsende – und zwar erst NACH dem lokalen
// WiFiClientSecure-Objekt (spätere Deklaration = frühere Zerstörung).
// Dadurch wird die Reserve erst wieder belegt, wenn die mbedTLS-
// Recordpuffer (je 16 KB in/out) der Sitzung freigegeben sind und ihr
// zusammenhängender Heap-Bereich zurückgewonnen ist. Ein Belegen direkt
// nach dem Connect (Sitzung noch aktiv) würde den Rest des Lochs mit
// einem kleinen Block zerstückeln, sodass der nächste Hop wieder an
// PSA-Speicher scheitert (H3-Befund, s. tlsreserve in StreamProxy.h).
struct TlsReserveRestore {
    // Nur scharf schalten, wenn dieser Fetch die Reserve für einen
    // TLS-Handshake freigegeben hat (arm()). Reine HTTP-Fetches
    // belegen die Reserve danach NICHT – sonst stünde sie während
    // der folgenden Direktwiedergabe dauerhaft im Heap (s. begin()).
    void arm() { armed = true; }
    // Nach fehlgeschlagenem Connect nicht wieder belegen: Die Reserve
    // wuerde sonst die Allokationen des Reconnect-/Neuaufloesungs-
    // Versuchs aushungern ("Kein Speicher fuer Stream-Aufloesung",
    // Hardwarebefund 2026-12-14).
    void disarm() { armed = false; }
    ~TlsReserveRestore() {
        if (armed) tlsreserve::acquire();
    }
    bool armed = false;
};

// Ein synchroner Upstream-Fetch fuer die Aufloesung (3d.2): verbindet,
// sendet GET (mit Icy-Metadata), liest den Antwortkopf (headBuf_) und
// auf Wunsch den Koerper (bodyBuf_, fuer Playlists <= 8 KB, chunked-
// dekodiert). Rueckgabe: 0 ok, 1 Verbindungsfehler, 2 TLS-Zertifikat,
// 3 Timeout/Protokoll, 4 Koerper zu gross. statusOut wird gesetzt,
// sobald der Kopf gelesen ist. Bewusst blockierend mit Timeout
// (Aufloesung laeuft vor dem Start; kein Audio-Empfang parallel).
int fetchOnce(const streamurl::ParsedUrl& target, bool wantBody, char* headBuf,
              size_t headCap, size_t& headLenOut, uint8_t*& bodyBuf,
              size_t bodyCap, size_t& bodyLenOut, int& statusOut,
              bool& certErrorOut) {
    // bodyBuf ist eine Referenz auf den Zeiger des Aufrufers: Ist er
    // null (Aufrufer hat ihn vor dem TLS-Handshake freigegeben, s.
    // resolveStationStream), wird der Playlistpuffer erst NACH dem
    // Handshake alloziert – wenn eine Playlist wirklich gelesen wird.
    // So steht der 8-KB-Block während der Zertifikatsprüfung als
    // Temporärblock bereit (H3: Let's-Encrypt-Kette braucht mehr
    // zusammenhängende Temporärfläche als die Amazon-Kette).
    // Früheste lokale Deklaration: Destruktor läuft bei jedem Rückpfad
    // als Letzter (s. TlsReserveRestore oben) und belegt die Reserve
    // erst nach Freigabe der TLS-Sitzung durch `secure` wieder.
    TlsReserveRestore reserveRestore;
    headLenOut = 0;
    bodyLenOut = 0;
    statusOut = 0;
    certErrorOut = false;
    char req[768];
    {
        char hostHeader[streamurl::kMaxHost + 16];
        if (target.explicitPort || target.port != (target.https ? 443 : 80)) {
            std::snprintf(hostHeader, sizeof(hostHeader), "%s:%u", target.host,
                          static_cast<unsigned>(target.port));
        } else {
            std::snprintf(hostHeader, sizeof(hostHeader), "%s", target.host);
        }
        char auth[96] = {0};
        if (target.hasUserinfo) {
            char b64[80] = {0};
            if (streamurl::base64Encode(
                    reinterpret_cast<const uint8_t*>(target.userinfo),
                    std::strlen(target.userinfo), b64, sizeof(b64))) {
                std::snprintf(auth, sizeof(auth),
                              "Authorization: Basic %s\r\n", b64);
            }
        }
        const int n = std::snprintf(
            req, sizeof(req),
            "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\n"
            "Icy-Metadata: 1\r\n%sConnection: close\r\n\r\n",
            target.path, hostHeader, config::kStreamUserAgent, auth);
        if (n <= 0 || static_cast<size_t>(n) >= sizeof(req)) return 3;
    }
    WiFiClient plain;
    WiFiClientSecure secure;
    Client* client = nullptr;
    if (target.https) {
        const bool timeSynced = StreamProxy::syncTimeIfNeeded(3000);
        LOGI("PLAY", "TLS-Fetch %s:%u Zeitsync=%d",
             target.host, static_cast<unsigned>(target.port),
             timeSynced ? 1 : 0);
        secure.setTimeout(static_cast<int>(config::kUpstreamTimeoutMs));
        secure.useBuiltinCACertBundle();  // Pruefung immer aktiv (3d.2)
        // Heap-Reserve freigeben: zusammenhaengenden Block fuer den
        // Handshake bereitstellen (H3-Befund PSA -141, s. StreamProxy.h).
        // Falls die Reserve (noch) nicht gehalten wird (z. B. nach einer
        // Proxy-Session), erst erneut belegen, dann freigeben.
        tlsreserve::acquire();
        tlsreserve::releaseForTls();
        reserveRestore.arm();  // nach Sitzungsende wieder belegen
        LOGI("PLAY", "TLS-Fetch Heap vor Connect: frei=%u min=%u maxblock=%u",
             static_cast<unsigned>(ESP.getFreeHeap()),
             static_cast<unsigned>(ESP.getMinFreeHeap()),
             static_cast<unsigned>(ESP.getMaxAllocHeap()));
        const int connRc = secure.connect(
            target.host, target.port,
            static_cast<int>(config::kUpstreamTimeoutMs));
        // KEIN tlsreserve::acquire() hier: Die Sitzung hält ihre 32-KB-
        // Recordpuffer noch; die Reserve wird erst beim Funktionsende
        // durch TlsReserveRestore (nach secure-Destruktion) belegt.
        if (connRc != 1) {
            char errBuf[128] = {0};
            const int tlsErr = secure.lastError(errBuf, sizeof(errBuf));
            LOGE("PLAY", "TLS-Fetch-Verbindung fehlgeschlagen: code=%d (%s)",
                 tlsErr, errBuf);
            certErrorOut = std::strstr(errBuf, "cert") != nullptr ||
                           std::strstr(errBuf, "Cert") != nullptr ||
                           std::strstr(errBuf, "CERT") != nullptr ||
                           std::strstr(errBuf, "Certificate") != nullptr ||
                           std::strstr(errBuf, "verify") != nullptr;
            reserveRestore.disarm();  // s. TlsReserveRestore::disarm
            return certErrorOut ? 2 : 1;
        }
        client = &secure;
    } else {
        plain.setTimeout(static_cast<int>(config::kUpstreamTimeoutMs));
        if (plain.connect(target.host, target.port) != 1) return 1;
        client = &plain;
    }
    if (client->write(reinterpret_cast<const uint8_t*>(req),
                      std::strlen(req)) != std::strlen(req)) {
        return 1;
    }
    const uint32_t deadline = millis() + config::kUpstreamTimeoutMs;
    size_t headEnd = 0;
    while (static_cast<int32_t>(deadline - millis()) > 0) {
        while (client->available() > 0 && headLenOut < headCap) {
            const int r = client->read(
                reinterpret_cast<uint8_t*>(headBuf) + headLenOut,
                headCap - headLenOut);
            if (r <= 0) break;
            headLenOut += static_cast<size_t>(r);
        }
        headEnd = findHeaderEndStatic(headBuf, headLenOut);
        if (headEnd > 0) break;
        if (headLenOut >= headCap) return 3;
        if (!client->connected() && client->available() == 0) return 3;
        delay(10);
    }
    if (headEnd == 0) return 3;
    headBuf[headLenOut < headCap ? headLenOut : headCap - 1] = '\0';
    int status = 0;
    if (!streamresolver::parseHttpStatusLine(headBuf, headLenOut, status)) {
        return 3;
    }
    statusOut = status;
    if (!wantBody) {
        client->stop();
        return 0;
    }
    // Koerper nur fuer Playlists lesen: Bei Audiostreams wuerde der
    // Koerper-Lesezyklus den (endlosen) Strom sinnlos bis zum Puffer-
    // Limit abrufen. Die Art folgt aus Content-Type/Pfad (3d.1) - so
    // genuegt ein einziger Fetch auch fuer Playlists (kein Doppel-
    // Abruf mit ggf. abgelaufenen Signatur-URLs).
    {
        char ct0[64] = {0};
        streamresolver::extractHeaderValue(headBuf, headEnd, "Content-Type",
                                           ct0, sizeof(ct0));
        const streamresolver::StreamKind kind0 =
            streamresolver::kindFromContentTypeAndPath(ct0, target.path);
        if (kind0 != streamresolver::StreamKind::kM3uPlaylist &&
            kind0 != streamresolver::StreamKind::kPlsPlaylist) {
            client->stop();
            return 0;
        }
    }
    // Playlist-Koerper wird gelesen: Puffer ggf. erst jetzt (nach dem
    // Handshake) allozieren (s. Signatur-Kommentar oben).
    if (bodyBuf == nullptr) {
        bodyBuf = new (std::nothrow) uint8_t[bodyCap + 1]();
        if (bodyBuf == nullptr) {
            LOGE("PLAY", "Playlistpuffer-Allokation nach Handshake fehlgeschlagen");
            client->stop();
            return 4;
        }
    }
    // Koerper lesen (Playlist): Chunked dekodieren oder Content-Length.
    char te[64] = {0};
    streamresolver::extractHeaderValue(headBuf, headEnd, "Transfer-Encoding",
                                       te, sizeof(te));
    const bool chunked = headerValueHasChunked(te);
    uint64_t contentLength = 0;
    bool hasContentLength = false;
    {
        char cl[32] = {0};
        if (streamresolver::extractHeaderValue(headBuf, headEnd,
                                               "Content-Length", cl,
                                               sizeof(cl))) {
            hasContentLength = streamresolver::parseUint64Field(cl, contentLength);
        }
    }
    if (!chunked && hasContentLength && contentLength > bodyCap) {
        client->stop();
        return 4;
    }
    uint8_t inBuf[1024];
    HttpChunkedDecoder decoder;
    size_t inLeft = 0;  // unverbrauchter Rest in inBuf_ (chunked)
    size_t inOff = 0;
    // Kopf-Rest (Koerperbytes hinter headEnd im selben Segment, die
    // beim Kopf-Lesen mitgelesen wurden) scheibenweise uebernehmen -
    // niemals verwerfen, auch wenn er groesser als inBuf ist.
    const size_t headTotal = headLenOut;
    size_t restOff = headEnd;
    bool completed = false;  // Koerper vollstaendig (Ende erreicht)
    const uint32_t bodyDeadline = millis() + config::kUpstreamTimeoutMs;
    while (static_cast<int32_t>(bodyDeadline - millis()) > 0) {
        if (chunked && decoder.done()) { completed = true; break; }
        if (!chunked && hasContentLength && bodyLenOut >= contentLength) {
            completed = true;
            break;
        }
        // Erst Rest aus dem Kopf-Segment verarbeiten, dann nachlesen.
        if (inLeft == 0 && restOff < headTotal) {
            const size_t keep = headTotal - restOff < sizeof(inBuf)
                                    ? headTotal - restOff
                                    : sizeof(inBuf);
            std::memcpy(inBuf, headBuf + restOff, keep);
            inLeft = keep;
            inOff = 0;
            restOff += keep;
        }
        if (inLeft == 0) {
            const int avail = client->available();
            if (avail <= 0) {
                if (!client->connected()) { completed = true; break; }
                delay(10);
                continue;
            }
            const size_t want = static_cast<size_t>(avail) < sizeof(inBuf)
                                    ? static_cast<size_t>(avail)
                                    : sizeof(inBuf);
            const int r = client->read(inBuf, want);
            if (r <= 0) {
                if (!client->connected()) { completed = true; break; }
                delay(10);
                continue;
            }
            inLeft = static_cast<size_t>(r);
            inOff = 0;
        }
        if (chunked) {
            const size_t space = bodyLenOut < bodyCap ? bodyCap - bodyLenOut : 0;
            if (space == 0) { client->stop(); return 4; }
            const HttpChunkedDecoder::Result res = decoder.feed(
                inBuf + inOff, inLeft, bodyBuf + bodyLenOut, space);
            if (res.error) { client->stop(); return 3; }
            bodyLenOut += res.produced;
            inOff += res.consumed;
            inLeft -= res.consumed;
            if (inLeft == 0) inOff = 0;
        } else {
            size_t take = inLeft;
            if (hasContentLength) {
                const size_t remain =
                    static_cast<size_t>(contentLength) - bodyLenOut;
                if (take > remain) take = remain;
            }
            if (take > bodyCap - bodyLenOut) take = bodyCap - bodyLenOut;
            std::memcpy(bodyBuf + bodyLenOut, inBuf + inOff, take);
            bodyLenOut += take;
            inOff += take;
            inLeft -= take;
            if (inLeft == 0) inOff = 0;
        }
    }
    client->stop();
    // Zeitlimit ohne Koerper-Ende ist ein unvollstaendiger Abruf -
    // kein stiller Erfolg mit Teil-Playlist.
    return completed ? 0 : 3;
}

}  // namespace

void SlimProtoServer::releaseTlsBuffers() {
    // Resolver und Radio Browser laufen nacheinander auf dem loopTask.
    // fetchOnce bzw. resolveStationStream legen den Puffer bei Bedarf neu an.
    delete[] playlistBuf_;
    playlistBuf_ = nullptr;
    if (proxy_) proxy_->releaseRingStorage();  // nur im Leerlauf
}

void SlimProtoServer::begin(uint16_t port) {
    // Proxy und Arbeitspuffer einmalig auf dem Heap allozieren: Die
    // Objekte (Ring 16 KB + IO-/Headerpuffer) wuerden sonst das
    // statische DRAM-Segment (interne SRAM ohne PSRAM) sprengen.
    if (proxy_ == nullptr) {
        proxy_ = new (std::nothrow) StreamProxy();
    }
    if (fetchHead_ == nullptr) {
        fetchHead_ = new (std::nothrow) char[kFetchHeadBytes]();
    }
    if (playlistBuf_ == nullptr) {
        playlistBuf_ =
            new (std::nothrow) uint8_t[kPlaylistBufferBytes]();
    }
    // KEINE TLS-Heap-Reserve ab Boot halten (Hardwarebefund
    // 2026-12-14): Eine 49-KB-Dauerreserve lässt für malloc
    // (MALLOC_CAP_DEFAULT) nur ~14 KB in Fragmenten (maxblock ~5 KB)
    // übrig; danach abortierte die Firmware wiederholt beim
    // CometD-menustatus-Aufbau (Radio konnte sich nicht verbinden).
    // Die Reserve wird nur noch kurz zwischen den Resolver-Hops
    // gehalten (TlsReserveRestore in fetchOnce, s. StreamProxy.h).
    if (proxy_ != nullptr && fetchHead_ != nullptr &&
        playlistBuf_ != nullptr) {
        proxy_->begin(config::kProxyPort);  // Etappe 3d.2: interner Proxy
    } else {
        LOGE("PLAY", "Proxy-Allokation fehlgeschlagen (Direktpfad bleibt)");
        delete proxy_;
        proxy_ = nullptr;
        delete[] fetchHead_;
        fetchHead_ = nullptr;
        delete[] playlistBuf_;
        playlistBuf_ = nullptr;
    }
    server_.begin(port);
    // Startwert: persistierter "aktueller" Sender der Datenbank (3c),
    // sonst die zentrale Sender-Konfiguration aus Config.h (3b-Default).
    const stationstore::StationEntry* current =
        store_ != nullptr ? store_->current() : nullptr;
    if (current != nullptr) {
        playback_.setStation(current->name, current->url.c_str(), current->format,
                             current->bitrateKbps);
        playback_.setConfiguredStreamInfo(
            current->streamMode, current->expectedContentType,
            current->playlistKind, current->metadataExpected, current->logoUrl.c_str());
    } else {
        playback_.setStation(config::kDefaultStationName,
                             config::kDefaultStationUrl,
                             config::kDefaultStationFormat,
                             config::kDefaultStationBitrateKbps);
    }
    LOGI("TCP", "SlimProto server started (TCP %u)", port);
    LOGI("PLAY", "Sender: '%s' (%s)", playback_.station().name,
         playback_.station().url);
}

bool SlimProtoServer::sendFrame(const char opcode[4], const uint8_t* payload,
                                size_t payloadLen) {
    if (!hasClient_) return false;
    size_t outLen = 0;
    if (!slimproto::buildServerFrame(opcode, payload, payloadLen, txBuf_,
                                     sizeof(txBuf_), outLen)) {
        LOGE("SLIMPROTO", "Sende-Frame '%s' zu gross (%u bytes)", opcode,
             static_cast<unsigned>(payloadLen));
        return false;
    }
    if (!output_.write(txBuf_,outLen,millis(),radioio::Send{client_.fd()})) {
        LOGW("TCP","SlimProto send failed");
        return false;
    }
    // TX counts accepted frames, including a queued tail.
    session_.noteFrameSent();
    LOGD("SLIMPROTO_TX", "frame %s len=%u", opcode,
         static_cast<unsigned>(payloadLen));
    Logger::hexDump(LogLevel::kDebug, "SLIMPROTO_TX", txBuf_, outLen < 160 ? outLen : 160);
    return true;
}

bool SlimProtoServer::sendStrmKeepalive() {
    uint8_t payload[24];
    slimproto::buildStrmKeepalive24(payload);
    const bool ok = sendFrame("strm", payload, sizeof(payload));
    if (ok) {
        lastKeepaliveMs_ = millis();
        keepaliveActive_ = true;
    }
    return ok;
}

bool SlimProtoServer::sendStrmStop() {
    uint8_t payload[24];
    slimproto::buildStrmStop24(payload);
    return sendFrame("strm", payload, sizeof(payload));
}

void SlimProtoServer::pollKeepalive() {
    if (!hasClient_ || !keepaliveActive_ || output_.pending()) return;
    const uint32_t nowMs = millis();
    if (nowMs - lastKeepaliveMs_ < config::kSlimProtoKeepaliveMs) return;
    lastKeepaliveMs_ = nowMs;
    LOGD("SLIMPROTO", "periodischer Keepalive (strm t)");
    sendStrmKeepalive();
}

void SlimProtoServer::pollPlayback() {
    // Proxy laeuft auch waehrend SlimProto-Pausen (eigene Zustands-
    // maschine); bei getrenntem Player stoppt ihn closeClient().
    if (proxy_ != nullptr) proxy_->poll(playback_);
    if (!hasClient_) return;
    const PlayAction action =
        playback_.poll(millis(), config::kRespTimeoutMs);
    if (action == PlayAction::kFailStop) {
        LOGE("PLAY", "Wiedergabe fehlgeschlagen: %s", playback_.lastError());
        sendStrmStop();
        maybeScheduleReconnect(true);
    } else if (action == PlayAction::kReconnect) {
        LOGI("PLAY", "Wiederverbindung faellig (Versuch %u)",
             static_cast<unsigned>(playback_.reconnectAttempts()));
        playInternal(true);
    }
}

void SlimProtoServer::maybeScheduleReconnect(bool retryable) {
    if (!retryable) return;
    // Deterministische Fehler heilt ein sofortiger Neueversuch nicht
    // (Zertifikat wird explizit gemeldet statt falsch retried, Format/
    // Container und ungueltige URL sind Eigenschaften des Senders).
    {
        const int ec = playback_.lastErrorCode();
        if (ec == playerror::kCertificate || ec == playerror::kFormat ||
            ec == playerror::kInvalidUrl ||
            ec == playerror::kHttpsNotDirect) {
            LOGI("PLAY", "Kein Retry (Fehlercode %d nicht retryfaehig)", ec);
            return;
        }
    }
    // Manueller Stopp/Senderwechsel hat die Wiederverbindung bereits
    // abgebrochen (cancelReconnect in requestStop/setStation) - dann
    // ist nichts zu planen. Doppelte Planung (DSCO nach Proxy-Fehler)
    // ebenfalls vermeiden.
    if (playback_.state() == PlayState::kStopped ||
        playback_.state() == PlayState::kReconnecting ||
        playback_.state() == PlayState::kIdle) {
        return;
    }
    if (playback_.scheduleReconnect(millis(), true)) {
        LOGI("PLAY", "Wiederverbindung geplant (Verz. via Backoff, max. 5)");
    } else {
        LOGE("PLAY", "Wiederverbindungen erschoepft: %s",
             playback_.lastError());
        if (!browserStation_ && store_ != nullptr && store_->current() != nullptr) {
            store_->setLastStatus(store_->currentId(), "ERROR");
        }
    }
}

bool SlimProtoServer::sendInitialisation() {
    // Wie LMS beim HELO: zuerst den Spielernamen anfragen (setd id 0),
    // dann Audioausgaenge aktivieren (aude) und Gain setzen (audg).
    // Gain aus der aktuellen UI-Lautstaerke (Etappe 3b: LMS-Mapping,
    // volumeToGain1616); Default 25 entspricht dem 3a-Anzeigestand.
    uint8_t setd[1];
    slimproto::buildSetdPlayernameRequest(setd);
    if (!sendFrame("setd", setd, sizeof(setd))) return false;

    uint8_t aude[2];
    slimproto::buildAude(true, aude);
    if (!sendFrame("aude", aude, sizeof(aude))) return false;

    const uint32_t gain = slimproto::volumeToGain1616(session_.volume());
    uint8_t audg[18];
    slimproto::buildAudg(gain, gain, 1, 255, audg);
    if (!sendFrame("audg", audg, sizeof(audg))) return false;

    LOGI("SLIMPROTO",
         "Initialisierung gesendet (setd playername, aude on, audg vol=%u)",
         static_cast<unsigned>(session_.volume()));
    return true;
}

// --- Etappe 3b: Wiedergabe ---

bool SlimProtoServer::configureStation(const char* name, const char* url,
                                       char format, uint8_t bitrateKbps) {
    resume_.cancel();
    const char* effName = name;
    const char* effUrl = url;
    char nameBuf[64] = {0};
    char urlBuf[streamurl::kMaxUrl] = {0};
    if (effName == nullptr) {
        std::strncpy(nameBuf, playback_.station().name, sizeof(nameBuf) - 1);
        effName = nameBuf;
    }
    if (effUrl == nullptr) {
        std::strncpy(urlBuf, playback_.station().url, sizeof(urlBuf) - 1);
        effUrl = urlBuf;
    }
    const bool ok = playback_.setStation(effName, effUrl, format, bitrateKbps);
    if (ok) {
        browserStation_ = false;
        LOGI("PLAY", "Sender gesetzt: '%s' %s (format %c)",
             playback_.station().name, playback_.station().url,
             playback_.station().format);
    } else {
        LOGW("PLAY", "Sender abgelehnt: %s", playback_.lastError());
    }
    return ok;
}

bool SlimProtoServer::resolveTargetIp(const streamurl::ParsedUrl& target,
                                      uint8_t ipOut[4]) {
    if (streamurl::parseIpv4Literal(target.host, ipOut)) return true;
    IPAddress ip;
    // blocking lwIP-Aufloesung (typ. < 1 s im Heim-WLAN); kein Audio laeuft
    // darueber, der Aufrufer (play/Redirect) wartet einmalig darauf.
    const int ok = WiFi.hostByName(target.host, ip);
    if (ok != 1) return false;
    const String dotted = ip.toString();
    return streamurl::parseIpv4Literal(dotted.c_str(), ipOut);
}

bool SlimProtoServer::dispatchStart(const streamurl::ParsedUrl& target,
                                    char format) {
    uint8_t ip[4] = {0, 0, 0, 0};
    if (!resolveTargetIp(target, ip)) {
        char msg[128];
        std::snprintf(msg, sizeof(msg), "DNS-Aufloesung fehlgeschlagen: %s",
                      target.host);
        playback_.fail(msg, playerror::kDns);
        LOGE("PLAY", "%s", msg);
        return false;
    }
    size_t reqLen = 0;
    if (!streamurl::buildHttpRequest(target, config::kStreamUserAgent,
                                     requestBuf_, sizeof(requestBuf_),
                                     reqLen)) {
        playback_.fail("HTTP-Request zu gross", playerror::kRedirect);
        LOGE("PLAY", "HTTP-Request fuer %s zu gross", target.host);
        return false;
    }
    size_t payloadLen = 0;
    if (!slimproto::buildStreamStartCommand(format, ip, target.port, requestBuf_,
                                            startPayload_, sizeof(startPayload_),
                                            payloadLen)) {
        playback_.fail("strm-s-Frame nicht baubar (Format?)",
                       playerror::kFormat);
        LOGE("PLAY", "strm s nicht baubar (format %c)", format);
        return false;
    }
    // Sequenz (Spezifikation §4): erst strm q (Stop des Vorherigen),
    // dann strm s mit Autostart '3' direkt zur Station.
    if (!sendStrmStop()) return false;
    if (!sendFrame("strm", startPayload_, payloadLen)) return false;
    playback_.markStartSent(millis());
    LOGI("PLAY", "strm s gesendet: %c -> %u.%u.%u.%u:%u %s (req %u bytes)",
         format, ip[0], ip[1], ip[2], ip[3], static_cast<unsigned>(target.port),
         target.path, static_cast<unsigned>(reqLen));
    return true;
}

bool SlimProtoServer::setStreamMode(streamresolver::StreamMode mode) {
    playback_.setStreamMode(mode);
    playback_.setLastStatus(streamresolver::streamModeName(mode));
    if (!browserStation_ && store_ != nullptr && store_->current() != nullptr) {
        store_->setStationStreamMode(store_->currentId(), mode);
        store_->setLastStatus(store_->currentId(),
                              streamresolver::streamModeName(mode));
    }
    LOGI("PLAY", "Streaming-Modus gesetzt: %s (wirkt ab naechstem Start)",
         streamresolver::streamModeName(mode));
    return true;
}

bool SlimProtoServer::resolveStationStream(
    streamresolver::ResolvedStream& out) {
    using namespace streamresolver;
    if (fetchHead_ == nullptr) {
        playback_.fail("Kein Speicher fuer Stream-Aufloesung",
                       playerror::kBuffer);
        LOGE("PLAY", "%s", playback_.lastError());
        return false;
    }
    // Playlistpuffer wird vor TLS-Hops freigegeben (s. unten) und ggf.
    // von fetchOnce neu alloziert; hier beim Einstieg wiederherstellen,
    // falls ein vorheriger Lauf ihn freigelassen hat. Zuerst eine ggf.
    // gehaltene TLS-Reserve freigeben, damit diese Allokation nicht
    // an der Reserve scheitert (Reconnect-Befund 2026-12-14).
    tlsreserve::releaseForTls();
    if (playlistBuf_ == nullptr) {
        playlistBuf_ = new (std::nothrow) uint8_t[kPlaylistBufferBytes]();
    }
    if (playlistBuf_ == nullptr) {
        playback_.fail("Kein Speicher fuer Stream-Aufloesung",
                       playerror::kBuffer);
        LOGE("PLAY", "%s", playback_.lastError());
        return false;
    }
    ResolverSession session;
    if (!session.begin(playback_.station().url)) {
        playback_.fail(session.errorText(), playerror::kInvalidUrl);
        return false;
    }
    char playlistTitle[kMaxTitle] = {0};
    bool havePlaylistTitle = false;
    constexpr int kMaxHops = 8;
    for (int hop = 0; hop < kMaxHops; ++hop) {
        const streamurl::ParsedUrl current = session.current();
        size_t headLen = 0;
        size_t bodyLen = 0;
        int status = 0;
        bool certError = false;
        // wantBody=true: fetchOnce liest den Koerper nur bei Playlists
        // (Content-Type/Pfad), sonst stoppt es nach dem Kopf. Damit
        // genuegt genau ein Abruf je Hop - auch keine abgelaufenen
        // Einmal-Signaturen zwischen Kopf- und Koerper-Abruf.
        if (current.https) {
            releaseTlsBuffers();
        }
        const int rc = fetchOnce(current, true, fetchHead_,
                                 kFetchHeadBytes - 1, headLen, playlistBuf_,
                                 kPlaylistBufferBytes - 1, bodyLen, status,
                                 certError);
        if (rc == 2 || certError) {
            playback_.fail(
                "TLS-Zertifikat nicht akzeptiert (Pruefung aktiv)",
                playerror::kCertificate);
            LOGE("PLAY", "%s", playback_.lastError());
            return false;
        }
        if (rc == 4) {
            playback_.fail("Playlist zu gross (max. 8 KB)",
                           playerror::kFormat);
            LOGE("PLAY", "%s", playback_.lastError());
            return false;
        }
        if (rc != 0) {
            playback_.fail(rc == 3 ? "Zeitlimit/Protokoll bei Aufloesung"
                                   : "Sender nicht erreichbar (Aufloesung)",
                           rc == 3 ? playerror::kRespTimeout
                                   : playerror::kDns);
            LOGE("PLAY", "%s: %s:%u rc=%d", playback_.lastError(),
                 current.host, static_cast<unsigned>(current.port), rc);
            return false;
        }
        // Kopf in fetchHead_ (headLen Bytes gelesen); Header-Auswertung
        // nur bis zum Kopfende (danach koennten Audiodaten folgen).
        const size_t hend = findHeaderEndStatic(fetchHead_, headLen);
        const size_t hlen = hend > 0 ? hend : headLen;
        char loc[streamurl::kMaxLocation] = {0};
        if (isRedirectStatus(status)) {
            extractHeaderValue(fetchHead_, hlen, "Location", loc, sizeof(loc));
            if (loc[0] == '\0' || !session.onRedirect(loc)) {
                playback_.fail(
                    session.errorText()[0] != '\0' ? session.errorText()
                                                  : "Redirect fehlgeschlagen",
                    playerror::kRedirect);
                LOGE("PLAY", "%s", playback_.lastError());
                return false;
            }
            continue;
        }
        if (status < 200 || status >= 300) {
            char msg[128];
            std::snprintf(msg, sizeof(msg), "HTTP %d vom Sender", status);
            playback_.fail(msg, playerror::kHttpStatus);
            LOGE("PLAY", "%s", msg);
            return false;
        }
        char ct[64] = {0};
        extractHeaderValue(fetchHead_, hlen, "Content-Type", ct, sizeof(ct));
        char tok[64] = {0};
        uint32_t metaint = 0;
        if (extractHeaderValue(fetchHead_, hlen, "icy-metaint", tok,
                               sizeof(tok))) {
            parseUintField(tok, metaint);
        }
        uint16_t br = 0;
        if (extractHeaderValue(fetchHead_, hlen, "icy-br", tok, sizeof(tok))) {
            uint32_t v = 0;
            if (parseUintField(tok, v) && v <= 65535) br = static_cast<uint16_t>(v);
        }
        char icyName[64] = {0};
        extractHeaderValue(fetchHead_, hlen, "icy-name", icyName,
                           sizeof(icyName));
        char te[64] = {0};
        extractHeaderValue(fetchHead_, hlen, "Transfer-Encoding", te,
                           sizeof(te));
        uint64_t clen = 0;
        bool hasClen = false;
        if (extractHeaderValue(fetchHead_, hlen, "Content-Length", tok,
                               sizeof(tok))) {
            hasClen = parseUint64Field(tok, clen);
        }
        const StreamKind kind =
            kindFromContentTypeAndPath(ct, current.path);
        if (kind == StreamKind::kM3uPlaylist ||
            kind == StreamKind::kPlsPlaylist) {
            if (hasClen && clen > kMaxPlaylistBytes) {
                playback_.fail("Playlist zu gross (max. 8 KB)",
                               playerror::kFormat);
                return false;
            }
            // Koerper stammt aus genau diesem Fetch (fetchOnce liest
            // ihn bei Playlist-Art); bodyLen ist dort begrenzt (<= 8 KB).
            playlistBuf_[bodyLen] = '\0';
            PlaylistEntry entry;
            StreamKind detected = StreamKind::kUnknown;
            const int perr = parsePlaylistBody(
                reinterpret_cast<const char*>(playlistBuf_), bodyLen, current,
                entry, &detected);
            if (perr == err::kHlsUnsupported) {
                playback_.fail("HLS wird nicht unterstuetzt",
                               playerror::kFormat);
                LOGE("PLAY", "%s", playback_.lastError());
                return false;
            }
            if (perr != err::kOk) {
                playback_.fail("Playlist ungueltig/leer", playerror::kFormat);
                return false;
            }
            if (entry.title[0] != '\0') {
                std::strncpy(playlistTitle, entry.title,
                             sizeof(playlistTitle) - 1);
                havePlaylistTitle = true;
            }
            if (!session.begin(entry.urlText)) {
                playback_.fail(session.errorText(), playerror::kInvalidUrl);
                return false;
            }
            continue;  // naechster Hop: eigentlicher Audiostrom
        }
        if (kind == StreamKind::kHls) {
            playback_.fail("HLS wird nicht unterstuetzt", playerror::kFormat);
            return false;
        }
        if (!session.finish(ct, metaint, br,
                            icyName[0] != '\0' ? icyName : nullptr)) {
            playback_.fail(session.errorText(), playerror::kFormat);
            LOGE("PLAY", "Aufloesung abgelehnt: %s", playback_.lastError());
            return false;
        }
        session.setTransportInfo(headerValueHasChunked(te), hasClen, clen);
        out = session.result();
        if (havePlaylistTitle) {
            std::strncpy(out.title, playlistTitle, sizeof(out.title) - 1);
            out.title[sizeof(out.title) - 1] = '\0';
        }
        if (out.aacInOtherContainer) {
            playback_.fail("AAC in MP4-Container nicht unterstuetzt",
                           playerror::kFormat);
            LOGE("PLAY", "%s (Ziel %s)", playback_.lastError(),
                 out.finalUrlText);
            return false;
        }
        LOGI("PLAY",
             "Aufgeloest: %s | %s | %s | metaint=%u redirects=%u",
             out.finalUrlText, out.contentType,
             effectiveStreamModeName(
                 chooseEffectiveMode(playback_.station().streamMode,
                                     out.finalUrl)),
             static_cast<unsigned>(out.icyMetaint),
             static_cast<unsigned>(out.redirects));
        return true;
    }
    playback_.fail("Zu viele Aufloesungs-Schritte (Redirects/Playlisten)",
                   playerror::kRedirect);
    return false;
}

bool SlimProtoServer::dispatchProxyStart(char format) {
    if (proxy_ == nullptr) {
        playback_.fail("Proxy nicht verfuegbar (Allokation)", playerror::kBuffer);
        return false;
    }
    const IPAddress ip = WiFi.localIP();
    if (ip == IPAddress(0, 0, 0, 0)) {
        playback_.fail("Keine lokale IP fuer Proxy-Start", playerror::kProxy);
        return false;
    }
    uint8_t ipBytes[4] = {ip[0], ip[1], ip[2], ip[3]};
    const String ipStr = ip.toString();
    const int n = std::snprintf(
        requestBuf_, sizeof(requestBuf_),
        "GET %s HTTP/1.1\r\nHost: %s:%u\r\nUser-Agent: %s\r\n"
        "Connection: close\r\n\r\n",
        proxy_->tokenPath(), ipStr.c_str(),
        static_cast<unsigned>(config::kProxyPort), config::kStreamUserAgent);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(requestBuf_)) {
        playback_.fail("Proxy-Request zu gross", playerror::kProxy);
        return false;
    }
    size_t payloadLen = 0;
    if (!slimproto::buildStreamStartCommand(
            format, ipBytes, config::kProxyPort, requestBuf_, startPayload_,
            sizeof(startPayload_), payloadLen)) {
        playback_.fail("strm-s-Frame nicht baubar (Proxy)", playerror::kFormat);
        return false;
    }
    if (!sendStrmStop()) return false;
    if (!sendFrame("strm", startPayload_, payloadLen)) return false;
    playback_.markStartSent(millis());
    LOGI("PLAY", "strm s an Proxy gesendet: %c -> %s:%u %s", format,
         ipStr.c_str(), static_cast<unsigned>(config::kProxyPort),
         proxy_->tokenPath());
    return true;
}

bool SlimProtoServer::play() {
    resume_.cancel();
    if (proxy_) proxy_->manualStart();
    return playInternal(false);
}

bool SlimProtoServer::playInternal(bool preserveReconnect,
                                   bool forceResolve) {
    if (!session_.initialized()) {
        playback_.fail("Kein Player verbunden (HELO/Init ausstehend)",
                       playerror::kNoPlayer);
        LOGW("PLAY", "Play abgelehnt: Player nicht initialisiert");
        return false;
    }
    if (!hasClient_) return false;
    streamurl::ParsedUrl target;
    if (!playback_.beginPlay(millis(), preserveReconnect)) {
        LOGW("PLAY", "Play abgelehnt: %s", playback_.lastError());
        return false;
    }
    if (!playback_.currentTarget(target)) return false;
    // Frischer Start beendet jede alte Proxy-Session (Senderwechsel).
    if (proxy_ != nullptr) proxy_->stop("neuer Start");
    const streamresolver::StreamMode configured =
        playback_.station().streamMode;
    const bool playlistPath = pathLooksLikePlaylist(target.path);
    const bool needResolve =
        forceResolve ||
        configured == streamresolver::StreamMode::kProxy || target.https ||
        playlistPath ||
        playback_.station().playlistKind ==
            streamresolver::StreamKind::kM3uPlaylist ||
        playback_.station().playlistKind ==
            streamresolver::StreamKind::kPlsPlaylist;
    bool started = false;
    if (!needResolve) {
        started = dispatchStart(target, playback_.currentFormat());
    } else {
        playback_.markResolving();
        streamresolver::ResolvedStream resolved;
        if (!resolveStationStream(resolved)) {
            if (!browserStation_ && store_ != nullptr && store_->current() != nullptr) {
                store_->setLastStatus(store_->currentId(),
                                      playback_.lastError());
            }
            maybeScheduleReconnect(true);
            return false;
        }
        playback_.setResolvedStream(resolved);
        playback_.markConnecting();
        if (playback_.effectiveMode() ==
            streamresolver::EffectiveStreamMode::kDirect) {
            playback_.applyRedirectTarget(resolved.finalUrl);
            started = dispatchStart(resolved.finalUrl,
                                    playback_.currentFormat());
        } else {
            if (proxy_ != nullptr && proxy_->start(resolved, &remoteIp_)) {
                started = dispatchProxyStart(playback_.currentFormat());
                if (!started && proxy_ != nullptr) {
                    // Keine verwaiste Session hinterlassen, wenn das
                    // strm s an das Radio nicht rausging.
                    proxy_->stop("Proxy-Start an Radio fehlgeschlagen");
                    maybeScheduleReconnect(true);
                }
            } else {
                playback_.fail("Proxy-Start fehlgeschlagen",
                               playerror::kProxy);
                maybeScheduleReconnect(true);
                return false;
            }
        }
    }
    if (started && !browserStation_ && store_ != nullptr && store_->current() != nullptr &&
        std::strcmp(store_->current()->url.c_str(), playback_.station().url) == 0) {
        // Tatsaechlich gestarteter Sender gehoert in die MRU-Liste (3c).
        store_->recordRecent(store_->currentId());
        store_->setLastStatus(
            store_->currentId(),
            streamresolver::effectiveStreamModeName(playback_.effectiveMode()));
    }
    return started;
}

bool SlimProtoServer::playBrowserStation(const rb::Station& row) {
    const char format = rb::formatOf(row);
    if (!format || !session_.initialized() || !hasClient_) return false;
    // UTF-8 nur an Zeichengrenzen kuerzen. Die Kopie bleibt nach NEXT erhalten.
    char name[sizeof(StationConfig::name)] = {};
    size_t n = std::strlen(row.name);
    if (n >= sizeof(name)) {
        n = sizeof(name)-1;
        while (n && (static_cast<unsigned char>(row.name[n]) & 0xc0) == 0x80) --n;
    }
    std::memcpy(name,row.name,n);
    if (!playback_.setStation(name,row.url,format,0)) return false;
    browserStation_ = true;
    directoryInfo_=display::directoryInfo(row);
    directoryRate_=row.bitrate;
    playback_.setConfiguredStreamInfo(streamresolver::StreamMode::kAuto,"",
                                     streamresolver::StreamKind::kUnknown,true,
                                     display::usableIcon(row.icon) ? row.icon : "");
    return play();
}

bool SlimProtoServer::selectStation(const char* stationId) {
    if (store_ == nullptr || stationId == nullptr) return false;
    const stationstore::StationEntry* entry = store_->findById(stationId);
    if (entry == nullptr) {
        LOGW("PLAY", "Sender '%s' unbekannt (Auswahl abgelehnt)", stationId);
        return false;
    }
    // Kopien, weil configureStation/play die Datenbank aendern koennen.
    char name[stationstore::kMaxName] = {0};
    char url[streamurl::kMaxUrl] = {0};
    std::strncpy(name, entry->name, sizeof(name) - 1);
    std::strncpy(url, entry->url.c_str(), sizeof(url) - 1);
    const char format = entry->format;
    const uint8_t bitrate = entry->bitrateKbps;
    // 3d.2: Stream-Eigenschaften des Senders vor dem Start uebernehmen.
    const streamresolver::StreamMode streamMode = entry->streamMode;
    char expectedCt[stationstore::kMaxContentType] = {0};
    std::strncpy(expectedCt, entry->expectedContentType,
                 sizeof(expectedCt) - 1);
    const streamresolver::StreamKind playlistKind = entry->playlistKind;
    const bool metadataExpected = entry->metadataExpected;
    char logo[stationstore::kMaxLogoUrl] = {0};
    std::strncpy(logo, entry->logoUrl.c_str(), sizeof(logo) - 1);
    store_->setCurrent(stationId);
    if (!configureStation(name, url, format, bitrate)) return false;
    playback_.setConfiguredStreamInfo(streamMode, expectedCt, playlistKind,
                                      metadataExpected, logo);
    return play();  // play() nimmt erfolgreiche Starts in die MRU auf
}

bool SlimProtoServer::restartPlayback() { return play(); }

bool SlimProtoServer::stopPlayback() {
    resume_.cancel();
    if (proxy_ != nullptr) {
        proxy_->stop("Stop");  // 3d.2: Upstream sauber schliessen
    }
    if (!session_.initialized() || !hasClient_) {
        playback_.requestStop();
        return false;
    }
    const bool wasActive = playback_.requestStop();
    if (!sendStrmStop()) return false;
    LOGI("PLAY", "Stop gesendet (war aktiv: %d)", wasActive ? 1 : 0);
    return true;
}

bool SlimProtoServer::setVolume(uint8_t volume0to100) {
    const uint8_t v = volume0to100 > 100 ? 100 : volume0to100;
    const uint32_t oldGain = slimproto::volumeToGain1616(session_.volume());
    const uint32_t newGain = slimproto::volumeToGain1616(v);
    session_.setVolume(v);
    if (!hasClient_) {
        LOGI("PLAY", "Lautstaerke gespeichert: %u (kein Player)", v);
        return false;
    }
    uint8_t audg[18];
    slimproto::buildAudg(oldGain, newGain, 1, 255, audg);
    const bool ok = sendFrame("audg", audg, sizeof(audg));
    if (ok) {
        LOGI("PLAY", "Lautstaerke gesetzt: %u (gain 0x%08lx)", v,
             static_cast<unsigned long>(newGain));
    }
    return ok;
}

bool SlimProtoServer::handleRespFrame(const uint8_t* payload, size_t len) {
    slimproto::RespInfo resp;
    const bool parsed = slimproto::parseRespHeaders(payload, len, resp);
    LOGI("PLAY", "RESP len=%u status=%u metaint=%u type='%s'",
         static_cast<unsigned>(len), static_cast<unsigned>(resp.status),
         static_cast<unsigned>(resp.icyMetaint), resp.contentType);
    if (!parsed) {
        // Unparsebare RESP: Controller wertet als Fehler (status 0).
        const PlayAction reset = playback_.onResp(millis(), resp);
        if (reset == PlayAction::kFailStop) sendStrmStop();
        return false;
    }
    const PlayAction action = playback_.onResp(millis(), resp);
    switch (action) {
        case PlayAction::kSendCont: {
            uint8_t cont[7];
            slimproto::buildCont(playback_.metaint(), 0, 0, cont);
            const bool ok = sendFrame("cont", cont, sizeof(cont));
            LOGI("PLAY", "cont gesendet (metaint=%u, ok=%d): Wiedergabe laeuft",
                 static_cast<unsigned>(playback_.metaint()), ok ? 1 : 0);
            if (ok) playback_.markPlaying();
            return ok;
        }
        case PlayAction::kFollowRedirect: {
            streamurl::ParsedUrl base;
            streamurl::ParsedUrl next;
            const char* loc = playback_.pendingRedirectLocation();
            if (playback_.currentTarget(base) &&
                streamurl::resolveLocation(base, loc, next)) {
                if (next.https && !playback_.playerCanHttps() &&
                    playback_.station().streamMode ==
                        streamresolver::StreamMode::kDirect) {
                    playback_.fail("Redirect auf HTTPS nicht direkt moeglich",
                                   playerror::kHttpsNotDirect);
                    LOGE("PLAY", "%s", playback_.lastError());
                    sendStrmStop();
                    return false;
                }
                if (next.https && !playback_.playerCanHttps()) {
                    // 3d.2: HTTPS-Ziel nach Redirect -> Aufloesung + Proxy
                    // ab der Stations-URL neu starten (Schleifen-/Grenzen-
                    // Schutz steckt im Resolver, max. 5 Redirects).
                    LOGI("PLAY",
                         "Redirect auf HTTPS -> Neustart mit Aufloesung/Proxy");
                    // forceResolve=true ist noetig (H4-Befund): Der
                    // AUTO-HTTP-Start wuerde sonst erneut direkt an
                    // das Radio gehen und den 301er endlos wiederholen.
                    return playInternal(true, true);
                }
                playback_.applyRedirectTarget(next);
                LOGI("PLAY", "Redirect #%u -> %s:%u%s",
                     static_cast<unsigned>(playback_.redirectsUsed()),
                     next.host, static_cast<unsigned>(next.port), next.path);
                return dispatchStart(next, playback_.station().format);
            }
            playback_.fail("Redirect-Ziel ungueltig", playerror::kRedirect);
            LOGE("PLAY", "Redirect-Ziel ungueltig: '%s'", loc);
            sendStrmStop();
            return false;
        }
        case PlayAction::kFailStop:
            LOGE("PLAY", "Startversuch fehlgeschlagen: %s",
                 playback_.lastError());
            sendStrmStop();
            maybeScheduleReconnect(true);
            return false;
        case PlayAction::kReconnect:
            return playInternal(true);
        case PlayAction::kNone:
            LOGD("PLAY", "RESP ignoriert (kein aktiver Versuch)");
            return true;
    }
    return false;
}

void SlimProtoServer::handleFrame(const slimproto::Frame& frame) {
    const char* op = frame.opcode;
    const uint8_t* p = frame.payload;
    const size_t n = frame.payloadLen;

    if (std::memcmp(op, "HELO", 4) == 0) {
        HeloInfo info;
        if (!parseHelo(p, n, info)) {
            LOGW("SLIMPROTO", "HELO zu kurz (%u bytes), ignoriert",
                 static_cast<unsigned>(n));
            return;
        }
        session_.onHelo(info, millis());
        playback_.setPlayerCanHttps(info.canHttps);
        char macStr[18];
        formatMac(info.mac, macStr);
        LOGI("SLIMPROTO", "HELO received from %s (device %u rev %u lang %s)",
             macStr, info.deviceId, info.revision,
             info.language[0] != '\0' ? info.language : "?");
        LOGI("SLIMPROTO", "Model=%s Firmware=%s CanHTTPS=%s",
             info.model[0] != '\0' ? info.model : "?",
             info.firmware[0] != '\0' ? info.firmware : "?",
             info.canHttps ? "yes" : "no");
        LOGD("SLIMPROTO", "Capabilities: %s", info.capabilities);
        LOGD("SLIMPROTO",
             "wlanMask=0x%04x reconnect=%d codecs mp3=%d aac=%d ogg=%d flc=%d "
             "wma=%d",
             info.wlanChannelList, (info.wlanChannelList & 0x4000) ? 1 : 0,
             info.hasMp3 ? 1 : 0, info.hasAac ? 1 : 0, info.hasOgg ? 1 : 0,
             info.hasFlac ? 1 : 0, info.hasWma ? 1 : 0);
        Logger::hexDump(LogLevel::kDebug, "SLIMPROTO_RX", p, n < 128 ? n : 128);
        if (sendInitialisation()) {
            keepaliveActive_ = true;
            lastKeepaliveMs_ = millis();
        }
        return;
    }

    if (std::memcmp(op, "STAT", 4) == 0) {
        StatInfo st;
        if (!parseStat(p, n, st)) {
            LOGW("SLIMPROTO", "STAT ohne Event-Code (%u bytes)",
                 static_cast<unsigned>(n));
            return;
        }
        session_.onStat(st, millis());
        const bool isTimer = std::memcmp(st.eventCode, "STMt", 4) == 0;
        // Wiedergabe-Zustand (3b) vor dem Logging aktualisieren.
        playback_.onStatEvent(st.eventCode, millis());
        if (isTimer) {
            static uint32_t reported=0;
            if(st.fullLayout && playback_.playing() && millis()-reported>=5000){
                reported=millis();
                LOGI("TIMING","progress elapsed=%u rx_low=%u",
                     unsigned(st.elapsedMilliseconds),unsigned(st.bytesReceivedLow));
            }
            // Wie LMS: keine sofortige Antwort auf STMt (D-022);
            // der proaktive 5-s-Keepalive haelt die Verbindung.
            LOGD("SLIMPROTO", "STAT STMt (count %u, kein Sofort-Reply)",
                 static_cast<unsigned>(session_.stmTimerCount()));
        } else {
            LOGI("SLIMPROTO", "STAT %s (len %u) Zustand=%s", st.eventCode,
                 static_cast<unsigned>(n), playback_.stateName());
            Logger::hexDump(LogLevel::kDebug, "SLIMPROTO_RX", p,
                            n < 64 ? n : 64);
        }
        return;
    }

    if (std::memcmp(op, "SETD", 4) == 0) {
        if (session_.onSetd(p, n)) {
            LOGI("SLIMPROTO", "SETD playername: '%s'", session_.playerName());
        } else {
            LOGD("SLIMPROTO", "SETD id=%u len=%u (ignoriert)",
                 n > 0 ? p[0] : 0, static_cast<unsigned>(n));
        }
        return;
    }

    if (std::memcmp(op, "DSCO", 4) == 0) {
        const uint8_t reason = n > 0 ? p[0] : 0;
        const bool sendStop = playback_.onDsco(reason, millis());
        LOGW("SLIMPROTO", "DSCO reason=%u Zustand=%s Fehler='%s'", reason,
             playback_.stateName(), playback_.lastError());
        if (sendStop) {
            sendStrmStop();
            // Datenkanal-Abbruch: begrenzte Wiederverbindung (3d.4),
            // ausser eine Proxy-Session plant sie intern schon.
            if (playback_.state() == PlayState::kFailed) {
                maybeScheduleReconnect(true);
            }
        }
        return;
    }

    if (std::memcmp(op, "RESP", 4) == 0) {
        handleRespFrame(p, n);
        return;
    }

    if (std::memcmp(op, "META", 4) == 0) {
        if (playback_.setMetaTitleFromIcy(p, n)) {
            LOGI("PLAY", "META StreamTitle='%s'", playback_.metaTitle());
        } else {
            LOGD("PLAY", "META empfangen len=%u (kein StreamTitle)",
                 static_cast<unsigned>(n));
        }
        return;
    }

    if (std::memcmp(op, "BYE!", 4) == 0) {
        LOGI("SLIMPROTO", "BYE! vom Radio, schliesse Verbindung");
        closeClient("BYE!");
        return;
    }

    if (std::memcmp(op, "UREQ", 4) == 0) {
        LOGW("SLIMPROTO",
             "UREQ empfangen – URL-Anfragen sind nicht implementiert");
        return;
    }

    LOGW("SLIMPROTO", "Unbekannte Nachricht '%s' len=%u (ignoriert)", op,
         static_cast<unsigned>(n));
    Logger::hexDump(LogLevel::kDebug, "SLIMPROTO_RX", p, n < 64 ? n : 64);
}

void SlimProtoServer::closeClient(const char* reason) {
    const bool unexpected=reason && std::strcmp(reason,"BYE!") && std::strcmp(reason,"Protokollfehler");
    resume_.lost(millis(),session_.helo().mac,session_.initialized() && playback_.playing(),unexpected);
    output_.reset();
    if (hasClient_) {
        LOGI("TCP", "Logitech client disconnected (%s) from %s:%u",
             reason != nullptr ? reason : "?", remoteIp_.toString().c_str(),
             remotePort_);
        client_.stop();
        hasClient_ = false;
    }
    keepaliveActive_ = false;
    if (proxy_ != nullptr) {
        proxy_->stop("Player getrennt");  // 3d.2: keine verwaiste Session
    }
    playback_.onPlayerDisconnected();
    session_.onDisconnect(millis());
    parser_.reset();
}

void SlimProtoServer::poll() {
    const auto now=millis();
    const auto wait=output_.age(now);
    if(hasClient_ && !output_.poll(now,radioio::Send{client_.fd()})){
        LOGW("TIMING","slim_failed ms=%u",unsigned(wait));
        closeClient("send failed");
        return;
    }
    if(wait && !output_.pending()) LOGI("TIMING","slim_drain ms=%u",unsigned(wait));
    if (!hasClient_) {
        WiFiClient pending = server_.available();
        if (!pending) return;
        client_ = pending;
        client_.setNoDelay(true);
        hasClient_ = true;
        remoteIp_ = client_.remoteIP();
        remotePort_ = client_.remotePort();
        parser_.reset();
        session_.onTcpConnected(millis());
        lastRx_=millis();
        LOGI("TCP", "Logitech client connected from %s:%u",
             remoteIp_.toString().c_str(), remotePort_);
        return;
    }

    if (!client_.connected() && client_.available() == 0) {
        closeClient("socket closed");
        return;
    }

    pollKeepalive();
    uint8_t chunk[slimproto::kReadChunk];
    unsigned reads=0;
    while (reads++<4 && client_.available() > 0) {
        const int got = client_.read(chunk, sizeof(chunk));
        if (got <= 0) break;
        LOGD("SLIMPROTO_RX", "TCP chunk %d bytes", got);
        Logger::hexDump(LogLevel::kDebug, "SLIMPROTO_RX", chunk,
                        static_cast<size_t>(got < 128 ? got : 128));
        if (!parser_.feed(chunk, static_cast<size_t>(got))) {
            LOGE("SLIMPROTO", "Protokollfehler (error=%d overflow=%d), trenne",
                 parser_.error() ? 1 : 0, parser_.overflow() ? 1 : 0);
            closeClient("Protokollfehler");
            return;
        }
        slimproto::Frame frame;
        while (parser_.next(frame)) {
            session_.noteFrameReceived();
            lastRx_=millis();
            LOGD("SLIMPROTO", "Frame %s len=%u von %s", frame.opcode,
                 static_cast<unsigned>(frame.payloadLen),
                 remoteIp_.toString().c_str());
            handleFrame(frame);
            const auto elapsed=millis()-lastRx_;
            if(elapsed>=50) LOGI("TIMING","slim_handler ms=%u",unsigned(elapsed));
            if (!hasClient_) return;  // BYE! hat geschlossen
        }
    }
    if(output_.failed()) return; // dispose before accepting another frame
    if(radioio::rxExpired(millis(),lastRx_) && !client_.available()){
        LOGW("TIMING","slim_rx_idle ms=%u",unsigned(millis()-lastRx_));
        closeClient("rx timeout");
        return;
    }
    if(resume_.due(millis(),session_.helo().mac,session_.initialized()) && !playback_.active()){
        LOGI("PLAY","Resume after HELO");
        play();
    }
    pollPlayback();
}
