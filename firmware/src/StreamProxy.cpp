#include "StreamProxy.h"

#include <NetworkClientSecure.h>
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <esp_random.h>
#include <time.h>

#include <cstring>
#include <new>

#include "Config.h"
#include "Logger.h"

namespace {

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

size_t findHeaderEnd(const uint8_t* buf, size_t len) {
    if (len < 4) return static_cast<size_t>(-1);
    for (size_t i = 0; i + 3 < len; ++i) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' &&
            buf[i + 3] == '\n') {
            return i + 4;
        }
    }
    if (len < 2) return static_cast<size_t>(-1);
    for (size_t i = 0; i + 1 < len; ++i) {
        if (buf[i] == '\n' && buf[i + 1] == '\n') return i + 2;
    }
    return static_cast<size_t>(-1);
}

void copyField(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr) src = "";
    std::strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

bool ipEquals(const IPAddress& a, const IPAddress& b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

bool ipIsAny(const IPAddress& a) {
    return a[0] == 0 && a[1] == 0 && a[2] == 0 && a[3] == 0;
}

// Nicht-blockierendes Schreiben ans Radio (H10-Befund D-053):
// NetworkClient::write() probiert bei nicht schreibbarem Socket
// bis zu 10x mit je 1 s select() - die Hauptschleife friert dann
// bis zu 10 s ein, wenn das Radio seinen Puffer voll hat und
// (normale Flusskontrolle) nicht liest. setTimeout() aendert an
// dieser Retry-Schleife nichts. Daher: select() mit Timeout 0,
// Nur bei Schreibbereitschaft senden. errno sofort sichern.
size_t writeRadioNonBlocking(WiFiClient& client, const uint8_t* data,
                             size_t len, int& err) {
    err = 0;
    const int fd = client.fd();
    if (fd < 0 || fd >= FD_SETSIZE) { err = EBADF; return 0; }
    if (!len) return 0;
    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(fd, &wfds);
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    const int ready = select(fd + 1, nullptr, &wfds, nullptr, &tv);
    if (ready < 0) err = errno;
    if (ready <= 0) return 0;
    const int n = lwip_send(fd, data, len, MSG_DONTWAIT);
    if (n <= 0) err = n < 0 ? errno : EPIPE;
    return n > 0 ? static_cast<size_t>(n) : 0;
}

}  // namespace

namespace tlsreserve {
namespace {
// Einzige TLS-Reserve (Resolver-Fetch und Proxy-Upstream teilen sie).
uint8_t* g_reserve = nullptr;
size_t g_reserveBytes = 0;
}  // namespace

// Heap-Messung fuer malloc/new: MALLOC_CAP_DEFAULT ist massgeblich.
// (ESP.getFreeHeap/getMaxAllocHeap nutzen MALLOC_CAP_INTERNAL und
// melden zusaetzlich einen ~53-KB-Block, den malloc nicht nutzen kann
// - in den H3-Logs irrefuehrend, daher hier explizit DEFAULT messen.)
void logHeap(const char* was) {
    LOGI("TLS", "%s (malloc-frei %u, maxblock %u)",
         was, static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DEFAULT)),
         static_cast<unsigned>(
             heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT)));
}

void acquire() {
    if (g_reserve != nullptr) return;
    // mbedTLS belegt im Handshake IN+OUT je 16 KB plus PSA-/Zertifikats-
    // Temporärbloecke. Gemessen (2026-12-14): Handshake gelingt mit
    // ~47 KB zusammenhaengendem Block, scheitert mit ~43 KB (PSA -141).
    // Feine 4-KB-Stufen: Die Reserve soll den gefundenen grossen Block
    // moeglichst vollstaendig schliessen, damit auf der Restflaeche des
    // Lochs keine Zwischen-Allokationen (Resolver-Strings) den Block
    // fuer den naechsten Hop verkleinern koennen.
    for (size_t cand = 65536; cand >= 16384; cand -= 4096) {
        g_reserve = new (std::nothrow) uint8_t[cand];
        if (g_reserve != nullptr) {
            g_reserveBytes = cand;
            break;
        }
    }
    if (g_reserve != nullptr) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Heap-Reserve belegt: %u Byte",
                      static_cast<unsigned>(g_reserveBytes));
        logHeap(buf);
    } else {
        logHeap("Heap-Reserve nicht belegbar");
    }
}

void releaseForTls() {
    if (g_reserve == nullptr) return;
    delete[] g_reserve;
    g_reserve = nullptr;
    g_reserveBytes = 0;
    logHeap("Heap-Reserve freigegeben");
}
}  // namespace tlsreserve

bool StreamProxy::syncTimeIfNeeded(uint32_t waitMs) {
    const time_t now = time(nullptr);
    if (now > 1672531200) return true;  // plausibel (>= 2023-01-01)
    static bool configured = false;
    static uint32_t lastAttemptMs = 0;
    const uint32_t nowMs = millis();
    if (!configured || nowMs - lastAttemptMs >= 60000) {
        configTime(0, 0, "pool.ntp.org", "time.google.com");
        configured = true;
        lastAttemptMs = nowMs;
    }
    const uint32_t deadline = nowMs + waitMs;
    while (static_cast<int32_t>(deadline - millis()) > 0) {
        if (time(nullptr) > 1672531200) return true;
        delay(100);
    }
    return time(nullptr) > 1672531200;
}

Client* StreamProxy::upstream() {
    return useSecure_ ? static_cast<Client*>(&secure_)
                      : static_cast<Client*>(&plain_);
}

void StreamProxy::closeUpstream() {
    plain_.stop();
    secure_.stop();  // gibt die mbedTLS-Recordpuffer (je 16 KB) frei
    // KEINE Reserve hier belegen: Sie wird nur kurz zwischen den
    // Resolver-Hops gehalten (TlsReserveRestore in fetchOnce). Eine
    // Dauerreserve im Leerlauf hungert malloc aus (abort() im
    // CometD-menustatus, Hardwarebefund 2026-12-14, Ursache plausibel).
}

void StreamProxy::closeRadio() { radio_.stop(); }

bool StreamProxy::ensureRingStorage() {
    // Ring-Speicher einmalig fest allozieren (config::kProxyBufferBytes,
    // erlaubte Werte 4/8/16/32 KB; Fallback absteigend, nie wachsend).
    // Lazy: erst nach dem Upstream-Connect aufgerufen - der TLS-
    // Handshake (16-KB-Recordpuffer in/out) braucht den grossen
    // zusammenhaengenden Heap-Block zuerst, sonst schlaegt er mit
    // PSA_ERROR_INSUFFICIENT_MEMORY (-141) fehl (H3-Hardwarebefund).
    if (ringStorage_ != nullptr) {
        ring_.attach(ringStorage_, ringCapacity_);
        return true;
    }
    size_t want = config::kProxyBufferBytes;
    if (want != 4096 && want != 8192 && want != 16384 && want != 32768) {
        want = 16384;
    }
    const size_t kandidaten[3] = {want, 8192, 4096};
    for (const size_t cand : kandidaten) {
        ringStorage_ = new (std::nothrow) uint8_t[cand];
        if (ringStorage_ != nullptr) {
            ringCapacity_ = cand;
            break;
        }
    }
    if (ringStorage_ == nullptr) {
        LOGE("PROXY", "Ring-Allokation fehlgeschlagen (Proxy aus)");
        ring_.attach(nullptr, 0);
        return false;
    }
    if (ringCapacity_ != want) {
        LOGW("PROXY", "Ring kleiner als konfiguriert: %u Byte",
             static_cast<unsigned>(ringCapacity_));
    }
    ring_.attach(ringStorage_, ringCapacity_);
    return true;
}

void StreamProxy::releaseRingStorage() {
    if (ringStorage_ == nullptr || state_ != State::kIdle) return;
    LOGI("PROXY", "Ringpuffer fuer TLS-Aufloesung freigegeben: %u Byte",
         static_cast<unsigned>(ringCapacity_));
    delete[] ringStorage_;
    ringStorage_ = nullptr;
    ringCapacity_ = 0;
    ring_.attach(nullptr, 0);
}

void StreamProxy::begin(uint16_t port) {
    // Ring-Speicher wird lazy in ensureRingStorage() nach dem ersten
    // erfolgreichen Upstream-Connect alloziert (s. o.). Hier nur den
    // Listener starten.
    ring_.attach(nullptr, 0);
    server_.begin(port);
    LOGI("PROXY", "Stream-Proxy lauscht auf TCP %u (genau 1 Radio, Token-Pfad)",
         port);
}

bool StreamProxy::start(const streamresolver::ResolvedStream& resolved,
                        const IPAddress* expectedRadioIp) {
    stop("neue Session");
    if (!resolved.finalUrl.valid) return false;
    // Ring-Speicher: noch nicht alloziert ist ok (lazy in
    // upstreamConnect nach dem Connect); attach() unten haelt dann
    // Kapazitaet 0, bis ensureRingStorage() ihn nachzieht.
    target_ = resolved.finalUrl;
    session_.begin(resolved.finalUrlText[0] != '\0' ? resolved.finalUrlText
                                                    : "");
    useSecure_ = target_.https;
    hasExpectedRadioIp_ = expectedRadioIp != nullptr &&
                          !ipIsAny(*expectedRadioIp);
    if (hasExpectedRadioIp_) expectedRadioIp_ = *expectedRadioIp;
    ++tokenCounter_;
    // Token aus dem Hardware-Zufall (esp_random): nicht aus millis()
    // abgeleitbar/raterbar wie ein Zeitstempel.
    std::snprintf(tokenPath_, sizeof(tokenPath_), "/proxy/%08lx%08lx",
                  static_cast<unsigned long>(esp_random()),
                  static_cast<unsigned long>(esp_random()));
    ring_.attach(ringStorage_, ringCapacity_);
    ring_.resetCounters();
    chunked_.reset();
    chunkedMode_ = false;
    icy_.reset(0, icy::Filter::Mode::kStrip);
    pendingLen_ = 0;
    chunkLeftLen_ = 0;
    radioReqLen_ = 0;
    upHeadLen_ = 0;
    upRestOff_ = 0;
    upRestEnd_ = 0;
    headersSent_ = false;
    metaint_ = 0;
    reconnectCount_ = 0;
    rxBytes_ = 0;
    txBytes_ = 0;
    copyField(contentType_, sizeof(contentType_), resolved.contentType);
    copyField(icyName_, sizeof(icyName_), resolved.icyName);
    icyGenre_[0] = '\0';
    icyDescription_[0] = '\0';
    icyUrl_[0] = '\0';
    icyBitrateKbps_ = resolved.icyBitrateKbps;
    lastIcyTitle_[0] = '\0';
    stateSinceMs_ = millis();
    state_ = State::kWaitRadio;
    LOGI("PROXY", "Session gestartet -> %s:%u (Token %s)", target_.host,
         static_cast<unsigned>(target_.port), tokenPath_);
    return true;
}

void StreamProxy::stop(const char* reason) {
    closeRadio();
    closeUpstream();
    state_ = State::kIdle;
    pendingLen_ = 0;
    chunkLeftLen_ = 0;
    if (reason != nullptr) {
        LOGI("PROXY", "Session beendet (%s)", reason);
    }
}

int StreamProxy::upstreamConnect(const streamurl::ParsedUrl& target) {
    // Request bauen (GET + Host + UA + ICY + ggf. Basic-Auth).
    char req[768];
    size_t reqLen = 0;
    {
        char hostHeader[streamurl::kMaxHost + 16];
        if (target.explicitPort ||
            target.port != (target.https ? 443 : 80)) {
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
                std::snprintf(auth, sizeof(auth), "Authorization: Basic %s\r\n",
                              b64);
            }
        }
        const int n = std::snprintf(
            req, sizeof(req),
            "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\n"
            "Icy-Metadata: 1\r\n%sConnection: close\r\n\r\n",
            target.path, hostHeader, config::kStreamUserAgent, auth);
        if (n <= 0 || static_cast<size_t>(n) >= sizeof(req)) return -1;
        reqLen = static_cast<size_t>(n);
    }
    if (target.https) {
        useSecure_ = true;
        syncTimeIfNeeded(3000);
        secure_.setTimeout(static_cast<int>(config::kUpstreamTimeoutMs));
        // Zertifikatspruefung immer aktiv (eingebautes CA-Bundle);
        // niemals setInsecure() in dieser Firmware (3d.2-Auflage).
        secure_.useBuiltinCACertBundle();
        // Heap-Reserve freigeben (H3-Befund, s. tlsreserve oben).
        tlsreserve::acquire();
        tlsreserve::releaseForTls();
        const int rc = secure_.connect(target.host, target.port,
                                       static_cast<int>(config::kUpstreamTimeoutMs));
        // KEIN tlsreserve::acquire() hier (Sitzung aktiv): Das Zurück-
        // belegen erfolgt in closeUpstream() nach Freigabe der Puffer.
        if (rc != 1) {
            char errBuf[128] = {0};
            secure_.lastError(errBuf, sizeof(errBuf));
            LOGE("PROXY", "TLS-Verbindung fehlgeschlagen: %s", errBuf);
            if (containsIgnoreCase(errBuf, "cert") ||
                containsIgnoreCase(errBuf, "verify") ||
                containsIgnoreCase(errBuf, "CA ")) {
                return -2;  // Zertifikatsfehler (explizit gemeldet)
            }
            return -1;
        }
    } else {
        useSecure_ = false;
        plain_.setTimeout(static_cast<int>(config::kUpstreamTimeoutMs));
        if (plain_.connect(target.host, target.port) != 1) {
            LOGE("PROXY", "Upstream-Verbindung fehlgeschlagen: %s:%u",
                 target.host, static_cast<unsigned>(target.port));
            return -1;
        }
    }
    if (useSecure_) {
        secure_.setNoDelay(true);
    } else {
        plain_.setNoDelay(true);
    }
    // Streaming-Phase: Socket-Timeout klein setzen, damit
    // available()/read() bei einer Upstream-Pause die Hauptschleife
    // nicht bis zum 10-s-Connect-Timeout blockieren (H10-Befund
    // D-052: 10,2 s Blockade liess die Hauptschleife einfrieren,
    // das Radio schloss danach die Proxy-Verbindung). Connect und
    // TLS-Handshake liefen oben bereits mit kUpstreamTimeoutMs;
    // SO_RCVTIMEO/SNDTIMEO werden ab hier bei jedem read()/write()
    // auf den kleinen Wert nachgezogen.
    upstream()->setTimeout(static_cast<int>(config::kStreamSocketTimeoutMs));
    // Ring erst jetzt allozieren: Die TLS-Puffer des Handshakes sind
    // dann schon belegt; der Ring (16 KB) passt in den Rest des
    // grossen Heap-Blocks (vorher umgekehrt: -141 beim Handshake).
    if (!ensureRingStorage()) {
        closeUpstream();
        return -1;
    }
    Client* client = upstream();
    const size_t written =
        client->write(reinterpret_cast<const uint8_t*>(req), reqLen);
    if (written != reqLen) return -1;
    return 1;
}

bool StreamProxy::sendRadioHeaders(PlaybackController& playback) {
    char head[1024];
    int n = std::snprintf(
        head, sizeof(head),
        "HTTP/1.1 200 OK\r\nContent-Type: %s\r\n",
        contentType_[0] != '\0' ? contentType_ : "application/octet-stream");
    if (n < 0 || static_cast<size_t>(n) >= sizeof(head)) return false;
    size_t len = static_cast<size_t>(n);
    char line[300];
    if (icyName_[0] != '\0') {
        std::snprintf(line, sizeof(line), "icy-name: %s\r\n", icyName_);
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    if (icyBitrateKbps_ > 0) {
        std::snprintf(line, sizeof(line), "icy-br: %u\r\n",
                      static_cast<unsigned>(icyBitrateKbps_));
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    if (icyGenre_[0] != '\0') {
        std::snprintf(line, sizeof(line), "icy-genre: %s\r\n", icyGenre_);
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    if (icyDescription_[0] != '\0') {
        std::snprintf(line, sizeof(line), "icy-description: %s\r\n",
                      icyDescription_);
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    if (icyUrl_[0] != '\0') {
        std::snprintf(line, sizeof(line), "icy-url: %s\r\n", icyUrl_);
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    if (metaint_ > 0) {
        std::snprintf(line, sizeof(line), "icy-metaint: %lu\r\n",
                      static_cast<unsigned long>(metaint_));
        std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    }
    std::snprintf(line, sizeof(line),
                  "Cache-Control: no-cache\r\nConnection: close\r\n\r\n");
    std::strncat(head, line, sizeof(head) - std::strlen(head) - 1);
    len = std::strlen(head);
    const size_t written =
        radio_.write(reinterpret_cast<const uint8_t*>(head), len);
    if (written != len) return false;
    headersSent_ = true;
    playback.markBuffering();
    return true;
}

void StreamProxy::failSession(PlaybackController& playback, const char* message,
                              int code, bool retryable) {
    LOGE("PROXY", "%s", message);
    playback.fail(message, code);
    playback.setLastStatus(message);
    closeUpstream();
    closeRadio();
    state_ = State::kIdle;
    if (retryable) {
        playback.scheduleReconnect(millis(), true);
    }
    syncStats(playback);
}

void StreamProxy::syncStats(PlaybackController& playback) {
    playback.setBufferStats(bufferUsed(), bufferCapacity(), rxBytes_, txBytes_,
                            reconnectCount_);
}

// Nur waehrend der Datenphase, separater Stackframe vom TLS-Handshake.
// Reste zwischen zwei Aufrufen bleiben in pending_ und chunkLeft_.
__attribute__((noinline)) bool StreamProxy::pollStream(PlaybackController& playback) {
    uint8_t inBuf_[kIoBytes], decoded_[kIoBytes];
    uint8_t icyOut_[kIoBytes], txBuf_[kIoBytes];
    for (int iter = 0; iter < 8; ++iter) {
        // Ring -> Radio: nur die tatsaechlich geschriebenen Bytes
        // konsumieren (peek statt read) - ein Teilschreiben darf
        // keine Audiodaten verlieren.
        if (ring_.size() > 0) {
            const size_t want = ring_.size() < sizeof(txBuf_)
                                    ? ring_.size()
                                    : sizeof(txBuf_);
            const size_t n = ring_.peek(txBuf_, want);
            if (n > 0) {
                // Nicht-blockierend (D-053): radio_.write() wuerde
                // bei vollem Radio-Puffer bis zu ~10 s blockieren.
                const size_t w = writeRadioNonBlocking(
                    radio_, txBuf_, n, writeError_);
                txBytes_ += w;
                if (w > 0) {
                    ring_.consume(w);
                    progress_.progress(millis());
                }
                if (w > 0 && w != n) {
                    LOGW("PROXY", "Radio-Schreiben unvollstaendig (%u/%u)", w,
                         n);
                }
                // Fehler und Zeitlimit zentral nach dem Pumpen pruefen.
                if (w == 0) break;
            }
        }
        // Dekodiert -> ICY-Filter -> Ring (nur mit freiem Platz).
        if (pendingLen_ > 0) {
            size_t outCap = ring_.free();
            if (outCap > sizeof(icyOut_)) outCap = sizeof(icyOut_);
            if (outCap == 0) break;
            // txBuf_ darf nicht als icyOut dienen (Ring-Lesen oben);
            // icyOut_ ist eigenstaendig.
            const icy::Filter::Result res =
                icy_.feed(pending_, pendingLen_, icyOut_, outCap);
            if (res.produced > 0) {
                if (!ring_.push(icyOut_, res.produced)) {
                    LOGW("PROXY", "Ring-Ueberlauf verworfen (%u Byte)",
                         static_cast<unsigned>(res.produced));
                }
            }
            if (res.consumed > 0) {
                std::memmove(pending_, pending_ + res.consumed,
                             pendingLen_ - res.consumed);
                pendingLen_ -= res.consumed;
            }
            if (std::strcmp(lastIcyTitle_, icy_.title()) != 0) {
                copyField(lastIcyTitle_, sizeof(lastIcyTitle_), icy_.title());
                playback.setIcyMetadata(icy_.title(), icy_.artist(),
                                        icy_.streamUrl());
            }
            if (pendingLen_ > 0 && res.consumed == 0) break;
            continue;
        }
        // Kopfsegment-Rest (Chunked) scheibenweise nachspeisen, falls
        // der Rest groesser war als der IO-Puffer.
        if (chunkedMode_ && chunkLeftLen_ == 0 &&
            upRestOff_ < upRestEnd_) {
            const size_t keep = upRestEnd_ - upRestOff_ < sizeof(chunkLeft_)
                                    ? upRestEnd_ - upRestOff_
                                    : sizeof(chunkLeft_);
            std::memcpy(chunkLeft_, header_ + upRestOff_, keep);
            chunkLeftLen_ = keep;
            upRestOff_ += keep;
        }
        // Chunked-Rest -> dekodieren.
        if (chunkedMode_ && chunkLeftLen_ > 0) {
            const HttpChunkedDecoder::Result res =
                chunked_.feed(chunkLeft_, chunkLeftLen_, decoded_,
                              sizeof(decoded_));
            if (res.error) {
                LOGE("PROXY", "Chunked-Fehler: %s", chunked_.errorText());
                return false;
            }
            if (res.produced > 0) {
                std::memcpy(pending_, decoded_, res.produced);
                pendingLen_ = res.produced;
            }
            if (res.consumed > 0) {
                std::memmove(chunkLeft_, chunkLeft_ + res.consumed,
                             chunkLeftLen_ - res.consumed);
                chunkLeftLen_ -= res.consumed;
            }
            if (res.consumed == 0 && res.produced == 0) break;
            continue;
        }
        // Puffer voll -> nicht nachlesen (Rueckstau zum Upstream).
        if (ring_.free() < 256) break;
        Client* client = upstream();
        const int avail = client->available();
        if (avail <= 0) {
            if (!client->connected()) return false;  // Upstream weg
            break;
        }
        const size_t want = static_cast<size_t>(avail) < sizeof(inBuf_)
                                ? static_cast<size_t>(avail)
                                : sizeof(inBuf_);
        const int got = client->read(inBuf_, want);
        if (got <= 0) {
            if (!client->connected()) return false;
            break;
        }
        rxBytes_ += static_cast<uint64_t>(got);
        if (chunkedMode_) {
            const HttpChunkedDecoder::Result res =
                chunked_.feed(inBuf_, static_cast<size_t>(got), decoded_,
                              sizeof(decoded_));
            if (res.error) {
                LOGE("PROXY", "Chunked-Fehler: %s", chunked_.errorText());
                return false;
            }
            if (res.produced > 0) {
                std::memcpy(pending_, decoded_, res.produced);
                pendingLen_ = res.produced;
            }
            const size_t rest = static_cast<size_t>(got) - res.consumed;
            if (rest > 0) {
                // Rest passt (got <= 1024, decoded voll => consumed klein,
                // Rest <= 1024); defensiv begrenzen.
                const size_t keep = rest < sizeof(chunkLeft_)
                                        ? rest
                                        : sizeof(chunkLeft_);
                std::memcpy(chunkLeft_, inBuf_ + res.consumed, keep);
                chunkLeftLen_ = keep;
            }
        } else {
            const size_t n = static_cast<size_t>(got) < sizeof(pending_)
                                 ? static_cast<size_t>(got)
                                 : sizeof(pending_);
            std::memcpy(pending_, inBuf_, n);
            pendingLen_ = n;
        }
    }
    return true;
}

void StreamProxy::poll(PlaybackController& playback) {
    const uint32_t now = millis();
    switch (state_) {
        case State::kIdle:
            break;
        case State::kWaitRadio: {
            WiFiClient pending = server_.available();
            if (pending && hasExpectedRadioIp_ &&
                !ipEquals(pending.remoteIP(), expectedRadioIp_)) {
                // Nur das per SlimProto verbundene Radio darf sich an
                // den Proxy haengen; fremde LAN-Clients sofort abweisen
                // (Session laeuft fuer die echte Verbindung weiter).
                LOGW("PROXY", "Proxy-Verbindung von fremder IP verworfen");
                pending.stop();
                pending = WiFiClient();
            }
            if (pending) {
                radio_ = pending;
                radio_.setNoDelay(true);
                // Hinweis: Ein Timeout wuerde die Core-Schreib-
                // Retry-Schleife (10x1 s) nicht begrenzen - dafuer
                // schreibt pollStream() nicht-blockierend (D-053).
                radioReqLen_ = 0;
                stateSinceMs_ = now;
                state_ = State::kReadRadioReq;
            } else if (now - stateSinceMs_ > 15000) {
                failSession(playback,
                            "Radio verbindet sich nicht mit dem Proxy",
                            playerror::kProxy, true);
            }
            break;
        }
        case State::kReadRadioReq: {
            if (!radio_.connected() && radio_.available() == 0) {
                failSession(playback, "Radio-Verbindung zum Proxy verloren",
                            playerror::kProxy, true);
                break;
            }
            while (radio_.available() > 0 &&
                   radioReqLen_ < sizeof(header_) - 1) {
                const int r = radio_.read(&header_[radioReqLen_],
                                          sizeof(header_) - 1 - radioReqLen_);
                if (r <= 0) break;
                radioReqLen_ += static_cast<size_t>(r);
            }
            header_[radioReqLen_] = '\0';
            if (findHeaderEnd(header_, radioReqLen_) !=
                static_cast<size_t>(-1)) {
                // Strikt: Requestzeile muss exakt "GET <token> " (oder
                // "?") sein - das Token in Kopfzeilen genuegt nicht.
                const char* reqText =
                    reinterpret_cast<const char*>(header_);
                const size_t tokLen = std::strlen(tokenPath_);
                const bool tokenOk =
                    std::strncmp(reqText, "GET ", 4) == 0 &&
                    std::strncmp(reqText + 4, tokenPath_, tokLen) == 0 &&
                    (reqText[4 + tokLen] == ' ' ||
                     reqText[4 + tokLen] == '?');
                if (!tokenOk) {
                    static const char k404[] =
                        "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
                    radio_.write(reinterpret_cast<const uint8_t*>(k404),
                                 sizeof(k404) - 1);
                    failSession(playback,
                                "Proxy-Token ungueltig (falscher Client)",
                                playerror::kProxy, false);
                    break;
                }
                stateSinceMs_ = now;
                state_ = State::kConnectUp;
            } else if (now - stateSinceMs_ > config::kUpstreamTimeoutMs) {
                failSession(playback, "Radio-Request an Proxy unvollstaendig",
                            playerror::kProxy, true);
            }
            break;
        }
        case State::kConnectUp: {
            const int rc = upstreamConnect(target_);
            if (rc == -2) {
                // Explizit, nicht retryfaehig, kein Insecure-Fallback.
                failSession(
                    playback,
                    "TLS-Zertifikat nicht akzeptiert (Pruefung aktiv)",
                    playerror::kCertificate, false);
                break;
            }
            if (rc != 1) {
                failSession(playback, "Upstream-Verbindung fehlgeschlagen",
                            playerror::kProxy, true);
                break;
            }
            upHeadLen_ = 0;
            upRestOff_ = 0;
            upRestEnd_ = 0;
            stateSinceMs_ = now;
            state_ = State::kReadUpHeaders;
            break;
        }
        case State::kReadUpHeaders: {
            Client* client = upstream();
            while (client->available() > 0 &&
                   upHeadLen_ < sizeof(header_)) {
                const int r = client->read(&header_[upHeadLen_],
                                           sizeof(header_) - upHeadLen_);
                if (r <= 0) break;
                upHeadLen_ += static_cast<size_t>(r);
                rxBytes_ += static_cast<uint64_t>(r);
            }
            const size_t headEnd = findHeaderEnd(header_, upHeadLen_);
            if (headEnd == static_cast<size_t>(-1)) {
                if (upHeadLen_ >= sizeof(header_)) {
                    failSession(playback, "Upstream-Kopf zu gross",
                                playerror::kProxy, true);
                } else if (now - stateSinceMs_ > config::kUpstreamTimeoutMs) {
                    failSession(playback, "Upstream-Kopf Timeout",
                                playerror::kProxy, true);
                } else if (!client->connected() && client->available() == 0) {
                    failSession(playback, "Upstream vor Kopf getrennt",
                                playerror::kProxy, true);
                }
                break;
            }
            int status = 0;
            if (!streamresolver::parseHttpStatusLine(
                    reinterpret_cast<const char*>(header_), upHeadLen_,
                    status)) {
                failSession(playback, "Upstream-Antwort ohne HTTP-Status",
                            playerror::kProxy, true);
                break;
            }
            char loc[streamurl::kMaxLocation] = {0};
            if (streamresolver::isRedirectStatus(status)) {
                streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd, "Location",
                    loc, sizeof(loc));
                closeUpstream();
                if (loc[0] == '\0' || !session_.onRedirect(loc)) {
                    failSession(playback, "Proxy-Redirect fehlgeschlagen",
                                playerror::kRedirect, false);
                    break;
                }
                target_ = session_.current();
                LOGI("PROXY", "Upstream-Redirect -> %s:%u", target_.host,
                     static_cast<unsigned>(target_.port));
                stateSinceMs_ = now;
                state_ = State::kConnectUp;
                break;
            }
            if (status < 200 || status >= 300) {
                char msg[96];
                std::snprintf(msg, sizeof(msg), "HTTP %d vom Sender (Proxy)",
                              status);
                failSession(playback, msg, playerror::kHttpStatus, true);
                break;
            }
            char ct[64] = {0};
            streamresolver::extractHeaderValue(
                reinterpret_cast<const char*>(header_), headEnd,
                "Content-Type", ct, sizeof(ct));
            copyField(contentType_, sizeof(contentType_), ct);
            char tok[64] = {0};
            metaint_ = 0;
            if (streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd,
                    "icy-metaint", tok, sizeof(tok))) {
                uint32_t v = 0;
                if (streamresolver::parseUintField(tok, v)) metaint_ = v;
            }
            if (streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd, "icy-name",
                    tok, sizeof(tok))) {
                copyField(icyName_, sizeof(icyName_), tok);
            }
            if (streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd, "icy-br",
                    tok, sizeof(tok))) {
                uint32_t v = 0;
                if (streamresolver::parseUintField(tok, v) && v <= 65535) {
                    icyBitrateKbps_ = static_cast<uint16_t>(v);
                }
            }
            if (streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd,
                    "icy-genre", tok, sizeof(tok))) {
                copyField(icyGenre_, sizeof(icyGenre_), tok);
            }
            if (streamresolver::extractHeaderValue(
                    reinterpret_cast<const char*>(header_), headEnd,
                    "icy-description", tok, sizeof(tok))) {
                copyField(icyDescription_, sizeof(icyDescription_), tok);
            }
            {
                char urlTok[sizeof(icyUrl_)] = {0};
                if (streamresolver::extractHeaderValue(
                        reinterpret_cast<const char*>(header_), headEnd,
                        "icy-url", urlTok, sizeof(urlTok))) {
                    copyField(icyUrl_, sizeof(icyUrl_), urlTok);
                }
            }
            char te[64] = {0};
            streamresolver::extractHeaderValue(
                reinterpret_cast<const char*>(header_), headEnd,
                "Transfer-Encoding", te, sizeof(te));
            chunkedMode_ = headerValueHasChunked(te);
            chunked_.reset();
            icy_.reset(metaint_, metaint_ > 0 ? icy::Filter::Mode::kPassThrough
                                              : icy::Filter::Mode::kStrip);
            icy_.setIcyName(icyName_);
            // Kopf-Rest (Audio im selben Segment) in die Pipeline legen.
            // Nicht-Chunked passt immer in pending_ (Rest <= 2048er
            // Kopfpuffer); Chunked wird scheibenweise aus header_
            // nachgespeist (kein Truncaten bei Rest > IO-Puffer).
            const size_t rest = upHeadLen_ - headEnd;
            if (rest > 0) {
                if (chunkedMode_) {
                    upRestOff_ = headEnd;
                    upRestEnd_ = upHeadLen_;
                    chunkLeftLen_ = 0;
                } else {
                    const size_t keep = rest < sizeof(pending_)
                                            ? rest
                                            : sizeof(pending_);
                    std::memcpy(pending_, header_ + headEnd, keep);
                    pendingLen_ = keep;
                }
            }
            if (!headersSent_) {
                if (!sendRadioHeaders(playback)) {
                    failSession(playback, "Proxy-Kopf ans Radio fehlgeschlagen",
                                playerror::kProxy, true);
                    break;
                }
            }
            stateSinceMs_ = now;
            writeError_ = 0;
            progress_.progress(millis());
            state_ = State::kStream;
            break;
        }
        case State::kStream: {
            if (!radio_.connected()) {
                LOGI("PROXY", "Radio hat Proxy-Verbindung geschlossen");
                // Wiedergabestatus wahrheitsgemaess beenden: Ohne
                // fail() bliebe der Zustand veraltet auf PLAYING
                // stehen, obwohl kein Audio mehr fliesst (D-052).
                // Kein Reconnect: Das Radio hat die Verbindung
                // geschlossen; ein ESP32-seitiger Neustart wuerde
                // gegen seinen Willen wiedergeben.
                playback.fail("Radio hat Proxy-Verbindung geschlossen",
                              playerror::kProxy);
                playback.setLastStatus(
                    "Radio hat Proxy-Verbindung geschlossen");
                stop("Radio getrennt");
                break;
            }
            const bool upstreamOk = pollStream(playback);
            const uint32_t checked = millis();
            const auto result = progress_.check(checked, ring_.size() != 0, writeError_);
            if (result != streamprogress::Result::running) {
                const bool retry = progress_.allowRestart(playback.active());
                LOGW("PROXY", "TX-Pause %lu ms, Puffer=%u errno=%d Neustart=%d",
                     static_cast<unsigned long>(progress_.elapsed(checked)),
                     static_cast<unsigned>(ring_.size()), writeError_, int(retry));
                const char* reason = result == streamprogress::Result::socketError
                    ? "Proxy: Radio-Socketfehler"
                    : result == streamprogress::Result::blocked
                        ? "Proxy: Radio-Schreiben blockiert" : "Proxy: kein Audio";
                failSession(playback, reason, playerror::kProxy, retry);
                break;
            }
            if (!upstreamOk) {
                // Upstream verloren/Chunked-Fehler: begrenzter Reconnect.
                if (reconnectCount_ < kMaxReconnects && headersSent_) {
                    uint32_t delayMs = 1000u << reconnectCount_;
                    if (delayMs > 30000u) delayMs = 30000u;
                    ++reconnectCount_;
                    nextReconnectMs_ = now + delayMs;
                    closeUpstream();
                    chunkLeftLen_ = 0;
                    pendingLen_ = 0;
                    upRestOff_ = upRestEnd_;  // alten Kopf-Rest verwerfen
                    playback.setLastStatus(
                        "Upstream verloren, Wiederverbindung geplant");
                    state_ = State::kReconnectWait;
                } else {
                    failSession(playback,
                                headersSent_ ? "Proxy-Stream erschoepft"
                                             : "Proxy-Upstream verloren",
                                playerror::kProxy, true);
                }
            }
            break;
        }
        case State::kReconnectWait: {
            if (static_cast<int32_t>(now - nextReconnectMs_) >= 0) {
                stateSinceMs_ = now;
                state_ = State::kConnectUp;
            }
            break;
        }
        case State::kError:
            break;
    }
    if (state_ != State::kIdle) syncStats(playback);
}
