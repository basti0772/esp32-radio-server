#pragma once

// Persoenliche Senderdatenbank fuer Etappe 3c (reine Logik, host-testbar):
// eingebaute Senderliste (HTTP-MP3/AAC, direkt spielbar), benutzerdefinierte
// Sender, Favoriten und eine MRU-Liste der zuletzt gespielten Sender
// (max. 10). Stabile Sender-IDs (Slug bzw. "custom-<hash>") sind die
// einzige Referenz, die Menues, Web-UI und SCPI benutzen; die Wiedergabe
// laeuft immer ueber SlimProtoServer/PlaybackController (ein Pfad).
//
// Persistenz: serialize()/deserialize() wandeln den veraenderlichen Teil
// (Favoriten, MRU, aktuellen Sender, benutzerdefinierte Sender) in einen
// begrenzten Text um. Das ESP32-Glue (main.cpp) schreibt ihn stuicksweise
// in NVS (D-031); eingebaute Sender sind Code-Konstanten (Fallback).
#include <cstddef>
#include <cstdint>
#include <string>
#if defined(ARDUINO_ARCH_ESP32)
#include <sdkconfig.h>
#endif

#include "StreamResolver.h"
#include "StreamUrl.h"

namespace stationstore {

constexpr size_t kMaxStations = 24;    // gesamt (eingebaut + benutzerdefiniert)
constexpr size_t kMaxCustom = 14;      // benutzerdefinierte Sender
constexpr size_t kMaxRecent = 10;      // MRU-Kappe ("zuletzt gespielt")
constexpr size_t kMaxId = 32;
constexpr size_t kMaxName = 64;

constexpr size_t kMaxContentType = streamresolver::kMaxContentType;
constexpr size_t kMaxLogoUrl = 256;
// S2: save 24 * 64 bytes of static DRAM. Only this transient per-station
// copy is shortened. The player error and serialized station data are unchanged.
#if defined(CONFIG_IDF_TARGET_ESP32S2)
constexpr size_t kMaxLastStatus = 32;
#else
constexpr size_t kMaxLastStatus = 96;
#endif

struct StationEntry {
    char id[kMaxId] = {0};
    char name[kMaxName] = {0};
    std::string url;
    char format = 'm';  // 'm' MP3, 'a' AAC-ADTS
    uint8_t bitrateKbps = 0;
    bool favorite = false;
    bool custom = false;
    // Etappe 3d.2: optionale Streaming-Eigenschaften. Defaults sind
    // AUTO/unbekannt, damit aeltere (v1-)Eintraege unveraendert spielen.
    streamresolver::StreamMode streamMode = streamresolver::StreamMode::kAuto;
    char expectedContentType[kMaxContentType] = {0};
    streamresolver::StreamKind playlistKind = streamresolver::StreamKind::kUnknown;
    bool metadataExpected = false;
    std::string logoUrl;
    std::string directoryInfo;
    uint16_t directoryRate = 0;
    // Letzter Stream-Status nur im RAM (kein Flash-Verschleiss durch
    // dynamische Zustandswechsel); wird nicht serialisiert.
    char lastStatus[kMaxLastStatus] = {0};
};

class StationStore {
   public:
    StationStore();

    void resetToDefaults();

    size_t count() const { return count_; }
    const StationEntry* at(size_t index) const;
    const StationEntry* findById(const char* id) const;
    int indexOfId(const char* id) const;
    // Eingebaute Sender (custom=false) zuerst, danach benutzerdefinierte.

    bool isFavorite(const char* id) const;
    bool setFavorite(const char* id, bool favorite);
    void setDirectoryInfo(const char* id, const std::string& info,
                          uint16_t rate, const char* icon);
    size_t favoriteCount() const;
    const StationEntry* favoriteAt(size_t n) const;  // n-teg Favorit in Listenfolge

    // Aktuell gewaehlter Sender (persistiert). "" = keiner.
    const char* currentId() const { return currentId_; }
    const StationEntry* current() const;
    bool setCurrent(const char* id);

    // MRU pflegen: vorhandenen Eintrag nach vorn holen, sonst vorne
    // einfuegen und auf kMaxRecent kuerzen. false = ID unbekannt.
    bool recordRecent(const char* id);
    size_t recentCount() const { return recentCount_; }
    const StationEntry* recentAt(size_t n) const;  // 0 = zuletzt gespielt

    // Benutzerdefinierten Sender per URL anlegen/aktualisieren.
    // ID = "custom-" + FNV-Hash der URL (stabil). format 0 = abgeleitet.
    // Gibt die ID zurueck (in idOut, wenn Puffer vorhanden), false bei
    // ungueltiger URL oder wenn die Kappe erreicht ist.
    bool upsertCustom(const char* name, const char* url, char format,
                      uint8_t bitrateKbps, char* idOut, size_t idOutCap);

    // Etappe 3d.2: Streaming-Eigenschaften je Sender setzen (auch fuer
    // eingebaute Sender, z. B. manueller Moduswechsel im Web/SCPI).
    // setStationStreamMode persistiert (dirty), setLastStatus nur RAM.
    bool setStationStreamMode(const char* id,
                              streamresolver::StreamMode mode);
    bool setStationStreamInfo(const char* id,
                              streamresolver::StreamMode mode,
                              const char* expectedContentType,
                              streamresolver::StreamKind playlistKind,
                              bool metadataExpected, const char* logoUrl);
    void setLastStatus(const char* id, const char* status);

    // --- Persistenz-Text (ein Eintrag je Zeile, ASCII) ---
    // ESP32RADIO-STATIONS v2 / current=<id> / fav=<id> / rec=<id>,<id>,... /
    // custom=<id>|<name>|<url>|<format>|<bitrate>|<mode>|<ct>|<kind>|<meta>|<logo>
    // v1-Zeilen (nur 5 custom-Felder) bleiben lesbar (AUTO-Defaults).
    std::string serialize() const;
    // Setzt auf Defaults zurueck und wendet die Zeilen an; unbekannte
    // Zeilen/IDs werden ueberlesen. false nur bei fehlendem Kopf.
    bool deserialize(const char* text, size_t len);

    bool dirty() const { return dirty_; }
    void clearDirty() { dirty_ = false; }
    void markDirty() { dirty_ = true; }

   private:
    StationEntry entries_[kMaxStations];
    size_t count_ = 0;
    char recentIds_[kMaxRecent][kMaxId] = {{0}};
    size_t recentCount_ = 0;
    char currentId_[kMaxId] = {0};
    bool dirty_ = false;
};

}  // namespace stationstore
