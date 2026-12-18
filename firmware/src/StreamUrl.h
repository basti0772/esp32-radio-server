#pragma once

// Reine (Arduino-freie) Hilfen fuer Etappe 3b: Stream-URL zerlegen,
// HTTP-Request-String erzeugen (so wie ihn das Radio an die Station
// senden soll), Redirect-Ziele aufloesen und Query-Parameter der
// Diagnose-Weboberflaeche lesen. Host-testbar.
// Belege: docs/SLIMPROTO_PLAYBACK_SEQUENCE.md §3.2/§5.2 (Versuch 5,
// LMS Slim/Player/Protocols/HTTP.pm::requestString).
#include <cstddef>
#include <cstdint>

namespace streamurl {

constexpr size_t kMaxHost = 128;
constexpr size_t kMaxPath = 256;
constexpr size_t kMaxUserinfo = 64;
constexpr size_t kMaxUrl = 512;
constexpr size_t kMaxRequest = 768;
constexpr size_t kMaxLocation = 512;

struct ParsedUrl {
    bool valid = false;
    bool https = false;
    char host[kMaxHost] = {0};
    uint16_t port = 80;
    bool explicitPort = false;
    char path[kMaxPath] = {0};  // inkl. Query, immer mit '/' beginnend
    char userinfo[kMaxUserinfo] = {0};  // "user:pass" (roh), nur wenn hasUserinfo
    bool hasUserinfo = false;
};

// Zerlegt "http(s)://[userinfo@]host[:port][/pfad?...]".
// false bei: falschem Schema, leerem Host, ungueltigem Port (nicht
// 1..65535 oder nicht-numerisch), Leer-/Steuerzeichen, Ueberschreitung
// der Feldgrenzen, IPv6-Klammer-Host (nur IPv4, s. Sequenz-Spezifikation §7).
// Ein '#fragment' wird abgeschnitten. Fehlender Pfad -> "/".
bool parseStreamUrl(const char* url, ParsedUrl& out);

// Kanonische URL aus ParsedUrl bauen (fuer Anzeige/Redirect-Basis).
// Rueckgabe 0 = Puffer zu klein.
size_t formatStreamUrl(const ParsedUrl& url, char* out, size_t outCap);

// 'a' (AAC), wenn die URL (case-insensitiv) "aac" enthaelt, sonst 'm';
// fallback gilt nur fuer Rueckgabewert bei nullptr/leer.
char inferFormatFromUrl(const char* url, char fallback = 'm');

// IPv4-Literal "a.b.c.d" parsen (0..255 je Oktett). Kein DNS.
bool parseIpv4Literal(const char* host, uint8_t ipOut[4]);

// Base64 (RFC 4648, mit Padding) fuer Authorization: Basic.
bool base64Encode(const uint8_t* data, size_t len, char* out, size_t outCap);

// Den woertlich vom Radio zu sendenden Request-String erzeugen (Messform,
// Sequenz-Spezifikation §3.2). false, wenn out zu klein ist.
// Host-Header ohne Port bei Standardport (80/443), sonst mit Port.
bool buildHttpRequest(const ParsedUrl& url, const char* userAgent, char* out,
                      size_t outCap, size_t& outLen);

// Redirect-Ziel (Location-Wert) gegen die Basis-URL aufloesen:
// absolut http/https, "//host/pfad", "/absolut", relativer Pfad
// (gegen das Verzeichnis der Basis) und "?query" (gleicher Pfad).
bool resolveLocation(const ParsedUrl& base, const char* location,
                     ParsedUrl& out);

// --- Query-Helfer fuer die Weboberflaeche (GET-Parameter) ---
// "%XX" dekodieren, '+' -> ' '. false bei ungueltigem %XX oder Ueberlauf.
bool urlDecodeComponent(const char* in, size_t inLen, char* out, size_t outCap,
                        size_t& outLen);
// Wert von "key=..." aus einer Query (ohne '?') dekodiert kopieren.
// false = Schluessel fehlt (out wird geleert).
bool extractQueryParam(const char* query, const char* key, char* out,
                       size_t outCap);

}  // namespace streamurl
