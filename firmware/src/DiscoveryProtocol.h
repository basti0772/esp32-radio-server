#pragma once

// Reine UDP-Discovery-Protokollfunktionen (Etappe 3a).
// Belege: docs/PROTOCOL.md §8 (Versuche 2/3) und LMS
// Slim/Networking/Discovery.pm::gotTLVRequest (lokal gelesen).
//
// Anfrage:  'e' | TLV*   mit TLV = tag[4] | len u8 | value[len]
// Antwort:  'E' | TLV*   (nur angeforderte, unterstuetzte Tags, in
//                         Anfrage-Reihenfolge – wie LMS)
// LMS sendet NAME/JSON/VERS/UUID und laesst IPAD/JVID weg (IPAD-Hook liefert
// in dieser Konstellation undef, JVID ist nur Info). Versuch 3/4 bestaetigt:
// Radio baut die Verbindung auch ohne IPAD/JVID auf.
#include <cstddef>
#include <cstdint>

namespace discovery {

constexpr size_t kMaxTags = 8;
constexpr size_t kMaxResponse = 1450;  // LMS verwirft laengere Antworten

struct RequestInfo {
    bool valid = false;      // erstes Byte war 'e'
    bool malformed = false;  // ein TLV war abgeschnitten/inkonsistent
    char tags[kMaxTags][5] = {};  // 4 ASCII + NUL, nur vollstaendige TLVs
    size_t tagCount = 0;
};

// Anfrage zerlegen. Wertlaengen werden geprueft, Werte selbst werden nicht
// gespeichert (nur Tags). Bei fehlerhaftem TLV: malformed=true, Auswertung
// stoppt, bereits erkannte Tags bleiben nutzbar.
bool parseDiscoveryRequest(const uint8_t* data, size_t len,
                           RequestInfo& out);

// Antwort bauen: 'E' + TLVs fuer angeforderte Tags in Anfrage-Reihenfolge
// (NAME/JSON/VERS/UUID; andere Tags werden uebersprungen). Wurde kein
// unterstuetztes Tag angefragt (oder ist die Anfrage fehlerhaft/leer),
// wird der LMS-Standardsatz NAME, JSON, VERS, UUID gesendet.
// Rueckgabe: geschriebene Laenge inkl. 'E', oder 0 bei Fehler/zu kleinem Puffer.
size_t buildDiscoveryResponse(const RequestInfo& request,
                              const char* serverName, const char* jsonPort,
                              const char* version, const char* serverUuid,
                              uint8_t* out, size_t outCap);

// Server-UUID (36 Zeichen ASCII, 8-4-4-4-12) deterministisch aus der
// ESP32-MAC erzeugen. Kein Geheimnis, nur eine stabile Kennung.
void formatServerUuid(const uint8_t mac[6], char out[37]);

}  // namespace discovery
