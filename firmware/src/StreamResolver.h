#pragma once

// Zentraler Stream-Resolver (Etappe 3d.1, reine Logik, host-testbar):
// Redirect-Folge mit Schleifenerkennung (max. kMaxRedirects), Dot-
// Segment-Normalisierung, Content-Type-/Formatklassifikation sowie
// einfache M3U-/PLS-Playlist-Auflösung (max. kMaxPlaylistBytes).
// HLS-Manifeste werden erkannt und als nicht unterstuetzt gemeldet.
// Kein Netzwerkzugriff: Das Geraete-Glue (3d.2) fuellt die Session
// mit echten Antworten (Status/Location/Header/Playlist-Text); die
// reine Session steuert Reihenfolge, Grenzen und Fehlertexte.
// Basis-URL-Logik: StreamUrl (Etappe 3b), hier wiederverwendet.
#include <cstddef>
#include <cstdint>
#include <string>

#include "StreamUrl.h"

namespace streamresolver {

constexpr size_t kMaxRedirects = 5;
constexpr size_t kMaxPlaylistBytes = 8192;
constexpr size_t kMaxContentType = 64;
constexpr size_t kMaxTitle = 96;
constexpr size_t kMaxError = 128;
constexpr size_t kMaxVisited = kMaxRedirects + 1;  // inkl. Start-URL

// Fehlercodes (positiv; 0 = ok). Sichtbar ueber Web-UI/SCPI (3d.2/3d.3).
namespace err {
constexpr int kOk = 0;
constexpr int kInvalidUrl = 2001;
constexpr int kTooManyRedirects = 2002;
constexpr int kRedirectLoop = 2003;
constexpr int kMissingLocation = 2004;
constexpr int kHttpStatus = 2005;
constexpr int kPlaylistTooLarge = 2006;
constexpr int kPlaylistEmpty = 2007;
constexpr int kHlsUnsupported = 2008;
constexpr int kUnsupported = 2009;
constexpr int kInvalidPlaylist = 2010;
}  // namespace err

enum class StreamKind : uint8_t {
    kUnknown = 0,
    kDirectAudio = 1,   // sofort spielbarer Audiostrom (MP3/AAC)
    kM3uPlaylist = 2,   // erst Playlist-Eintrag aufloesen
    kPlsPlaylist = 3,
    kHls = 4,           // erkannt, in 3d nicht unterstuetzt
};

enum class AudioFormat : uint8_t {
    kUnknown = 0,
    kMp3 = 1,        // SlimProto 'm'
    kAac = 2,        // SlimProto 'a' (AAC/ADTS, s. aacInOtherContainer)
    kUnsupported = 3,
};

const char* kindName(StreamKind kind);
const char* formatName(AudioFormat format);

// Gewuenschter Streamingmodus je Sender (Etappe 3d.2). AUTO waehlt nach
// dem aufgeloesten Ziel: HTTPS immer ueber den Proxy (das Radio kann
// kein CanHTTPS), HTTP direkt. Die effektive Wahl wird getrennt
// gespeichert, damit Web/SCPI den tatsaechlichen Weg zeigen koennen.
enum class StreamMode : uint8_t {
    kAuto = 0,
    kDirect = 1,
    kProxy = 2,
};

enum class EffectiveStreamMode : uint8_t {
    kDirect = 0,
    kHttpProxy = 1,
    kHttpsProxy = 2,
};

const char* streamModeName(StreamMode mode);
const char* effectiveStreamModeName(EffectiveStreamMode mode);
bool parseStreamMode(const char* text, StreamMode& out);
EffectiveStreamMode chooseEffectiveMode(StreamMode configured,
                                        const streamurl::ParsedUrl& finalUrl);

struct PlaylistEntry {
    streamurl::ParsedUrl url;
    char urlText[streamurl::kMaxUrl] = {0};
    char title[kMaxTitle] = {0};
};

struct ResolvedStream {
    bool ok = false;
    int errorCode = err::kOk;
    char error[kMaxError] = {0};
    streamurl::ParsedUrl finalUrl;
    char finalUrlText[streamurl::kMaxUrl] = {0};
    char contentType[kMaxContentType] = {0};  // ohne Parameter, Kleinschreibung
    StreamKind kind = StreamKind::kUnknown;
    AudioFormat format = AudioFormat::kUnknown;
    // true bei AAC in anderem Container (z. B. MP4): Das Radio kann
    // ADTS-AAC spielen, MP4-Container ist damit nicht abgedeckt (3d.2).
    bool aacInOtherContainer = false;
    bool https = false;
    uint32_t icyMetaint = 0;        // 0 = unbekannt/keine
    uint16_t icyBitrateKbps = 0;    // aus icy-br, 0 = unbekannt
    char icyName[64] = {0};         // aus icy-name, wenn vorhanden
    bool hasContentLength = false;
    uint64_t contentLength = 0;     // nur fuer Playlist-Koerper relevant
    bool chunked = false;           // Transfer-Encoding: chunked
    uint8_t redirects = 0;
    char title[kMaxTitle] = {0};    // Playlist-Titel, wenn vorhanden
};

// Eine Aufloesungs-Sequenz: begin(URL) -> onRedirect(...) *n -> finish(ct).
// Redirects werden gegen die aktuelle URL aufgeloest, dot-normalisiert
// und gegen die bereits besuchten kanonischen URLs geprueft.
class ResolverSession {
   public:
    bool begin(const char* urlText);
    // Location-Wert der aktuellen Antwort uebernehmen. false + Fehler
    // gesetzt bei Schleife, zu vielen Redirects oder ungueltigem Ziel.
    bool onRedirect(const char* location);
    // Endklassifikation anhand des Content-Type der Zielantwort.
    // icyMetaint/icyBitrateKbps duerfen 0 (unbekannt) sein.
    bool finish(const char* contentType, uint32_t icyMetaint = 0,
                uint16_t icyBitrateKbps = 0, const char* icyName = nullptr);

    // Transportinfo der Zielantwort uebernehmen (Proxy-Glue).
    void setTransportInfo(bool chunked, bool hasContentLength,
                          uint64_t contentLength) {
        result_.chunked = chunked;
        result_.hasContentLength = hasContentLength;
        result_.contentLength = contentLength;
    }

    const ResolvedStream& result() const { return result_; }
    const streamurl::ParsedUrl& current() const { return result_.finalUrl; }
    uint8_t redirects() const { return result_.redirects; }
    int errorCode() const { return result_.errorCode; }
    const char* errorText() const { return result_.error; }

   private:
    bool fail(int code, const char* message);
    bool rememberCurrent();  // kanonischen Schluessel der aktuellen URL merken

    ResolvedStream result_;
    // Nur die tatsaechlich besuchten, bereits normalisierten Ziele halten.
    std::string visited_[kMaxVisited];
    size_t visitedCount_ = 0;
    bool begun_ = false;
};

// true fuer 301, 302, 303, 307, 308.
bool isRedirectStatus(int status);

// Pfad in einem StreamUrl::ParsedUrl dot-normalisieren ("/a/../b" -> "/b",
// "./" entfernen). Wirkt nur auf den Pfadanteil vor '?'.
void normalizePathDots(streamurl::ParsedUrl& url);

// Content-Type (mit Parametern erlaubt) allein klassifizieren.
// aacInOtherContainer (optional) meldet AAC in fremdem Container.
AudioFormat formatFromContentType(const char* contentType,
                                  bool* aacInOtherContainer = nullptr);
// Art aus Content-Type und URL-Pfad (Endung .m3u8/.m3u/.pls als Fallback).
StreamKind kindFromContentTypeAndPath(const char* contentType, const char* path);

// Playlist-Parser (reiner Text, Laenge muss <= kMaxPlaylistBytes sein).
// Rueckgabe: err-Code (0 = ok, Eintrag gefuellt). Relative Eintraege
// werden gegen base aufgeloest. HLS-M3U (#EXT-X-) -> kHlsUnsupported.
int parseM3uPlaylist(const char* text, size_t len,
                     const streamurl::ParsedUrl& base, PlaylistEntry& out);
int parsePlsPlaylist(const char* text, size_t len,
                     const streamurl::ParsedUrl& base, PlaylistEntry& out);
// Art aus dem Playlist-Koerper erkennen und passenden Parser rufen.
int parsePlaylistBody(const char* text, size_t len,
                      const streamurl::ParsedUrl& base, PlaylistEntry& out,
                      StreamKind* kindOut = nullptr);

// Header-Wert aus einem Antwortkopf ziehen (Name case-insensitiv,
// Zeilenanfang nach '\n'). false = nicht gefunden oder Puffer zu klein.
bool extractHeaderValue(const char* headers, size_t headersLen,
                        const char* name, char* out, size_t outCap);
// Dezimalzahl aus einem Feldtext lesen (fuehrende Spaces erlaubt).
bool parseUintField(const char* text, uint32_t& out);
bool parseUint64Field(const char* text, uint64_t& out);
// HTTP-Statuscode aus der ersten Zeile eines Antwortkopfs lesen.
bool parseHttpStatusLine(const char* text, size_t len, int& statusOut);

}  // namespace streamresolver
