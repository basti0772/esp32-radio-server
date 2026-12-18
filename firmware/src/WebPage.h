#pragma once

// Reine Erzeugung der Diagnose-/Steuerungsseite (Etappe 3b, Abschnitt 8).
// Kein JavaScript, keine externen Ressourcen: Die Seite funktioniert
// vollstaendig offline aus dem ESP32 heraus. Alle Nutzereingaben
// (Sendername/-URL, META-Titel) werden HTML-escaped.
// Die Aktionen laufen ueber GET-Parameter auf "/" (action=play/stop/
// restart/set, vol=0..100) und werden vom HttpServer ausgefuehrt.
#include <cstdint>
#include <string>

#include "StationStore.h"

struct WebStatus {
    bool playerConnected = false;
    char playerName[64] = {0};
    const char* playStateName = "IDLE";
    bool playing = false;
    char stationName[64] = {0};
    char stationUrl[512] = {0};
    char stationFormat = 'm';
    uint8_t stationBitrateKbps = 0;
    const char* metaTitle = "";
    const char* lastError = "";
    // Etappe 3d.2/3d.3: Streaming-Diagnose (Zeiger auf PlaybackController-
    //owned Strings, nur waehrend buildWebPage gueltig).
    const char* metaArtist = "";
    const char* resolvedUrl = "";
    const char* streamMode = "AUTO";       // konfiguriert
    const char* effectiveMode = "DIRECT";  // tatsaechlicher Weg
    const char* resolvedFormat = "unknown";
    const char* contentType = "";
    const char* lastStatus = "";
    uint16_t resolvedBitrateKbps = 0;
    uint32_t bufferUsedBytes = 0;
    uint32_t bufferCapacityBytes = 0;
    uint64_t rxBytes = 0;
    uint64_t txBytes = 0;
    uint32_t reconnects = 0;
    uint8_t volume = 0;
    uint32_t heapFree = 0;
    uint32_t heapMinFree = 0;
    uint32_t heapMaxBlock = 0;
    int32_t rssiDbm = 0;
    char ip[16] = {0};
    uint32_t uptimeSeconds = 0;
    const char* firmwareVersion = "";
    // Etappe 3c: Senderdatenbank (nullptr = Abschnitt ausgeblendet).
    const stationstore::StationStore* stations = nullptr;
};

// Senke fuer die Seiten-Erzeugung: Die Seite wird in kleinen
// Fragmenten geschrieben, nie als ein grosser String aufgebaut.
// Fruehere Varianten scheiterten im Hardwaretest H11 (2026-12-15):
// schrittweises String-Wachstum (32-KB-Schritt -> abort() bei
// fragmentiertem Heap, D-049) und ein behaltene 16-KB-Seitenpuffer
// (zerschneidet den zusammenhaengenden MALLOC_CAP_DEFAULT-Block,
// den der TLS-Handshake fuer die CA-Bundle-Pruefung braucht ->
// PSA -141, s. D-050). Der HttpServer uebernimmt die Fragmente
// direkt in die Socket-Antwort (chunked, 512-Byte-Puffer), die
// Host-Tests in einen String.
class PageSink {
   public:
    virtual ~PageSink() = default;
    virtual void write(const char* data, size_t len) = 0;
    void write(const char* text);
    void writeEscaped(const char* text);
    void writeChar(char c) { write(&c, 1); }
};

// Komplette HTML-Seite in die Senke schreiben (mit strukturellem
// Inline-CSS, ohne Skripte).
void buildWebPageTo(const WebStatus& status, PageSink& sink);

// Komplette HTML-Seite als String bauen (Host-Tests; intern ueber
// buildWebPageTo + String-Senke).
std::string buildWebPage(const WebStatus& status);

// HTML-Escape fuer Text und Attributwerte (& < > " ').
std::string htmlEscape(const char* text);
