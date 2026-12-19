#pragma once

// Reiner SCPI-orientierter Befehlsparser fuer die serielle
// Diagnoseschnittstelle (Etappe 3b, Abschnitt 9). Keine Arduino-/
// Serial-Abhaengigkeit: Die Ausfuehrung von Aktionen (Play/Stop/
// Lautstaerke/URL setzen/Neustart) meldet der Parser als ScpiAction
// zurueck; das Glue in main.cpp fuehrt sie aus und gibt die Antwort
// ueber Serial aus. Host-testbar.
// Befehle (case-insensitiv, '?' = Abfrage):
//   *IDN?  *RST  SYST:ERR?  SYST:HEAP?  SYST:UPT?
//   NET:IP?  NET:RSSI?
//   PLAY:CONN?  PLAY:STAT?  PLAY:URL?  PLAY:URL "http://..."
//   PLAY:START  PLAY:STOP  PLAY:VOL 50  PLAY:VOL?
//   STAT:COUN?  STAT:LIST?  STAT:SEL <id>  STAT:SEL?  STAT:NAME?
//   STAT:URL?  STAT:FAV:LIST?  STAT:FAV:ADD <id>  STAT:FAV:DEL <id>
//   STAT:REC:LIST?
// Details/Formate: docs/SCPI_COMMANDS.md.
#include <cstdint>

#include "PlaybackController.h"
#include "RadioBrowserClient.h"
#include "StationStore.h"
#include "WifiProfile.h"
#include "StreamUrl.h"

// Vom Glue bereitzustellende Momentwerte (keine Secrets enthalten!).
struct ScpiStatus {
    const char* wifiProfile = "DEFAULT";
    bool (*stageWifi)(const wificonfig::Profile*) = nullptr;
    rb::RadioBrowserClient* browser = nullptr;
    const PlaybackController* playback = nullptr;
    const stationstore::StationStore* stations = nullptr;  // Etappe 3c
    bool playerConnected = false;
    uint8_t volume = 0;
    char ip[16] = {0};  // "0.0.0.0", wenn nicht verbunden
    int32_t rssiDbm = 0;
    uint32_t heapFree = 0;
    uint32_t heapMinFree = 0;
    uint32_t heapMaxBlock = 0;
    uint32_t uptimeSeconds = 0;
    const char* firmwareVersion = "";
    const char* deviceName = "ESP32 Radio Server";
};

enum class ScpiAction : uint8_t {
    kNone = 0,
    kPlay = 1,
    kStop = 2,
    kSetVolume = 3,
    kSetUrl = 4,
    kReset = 5,
    kSelectStation = 6,  // STAT:SEL <id>: Auswahl + Play ueber Glue
    kFavAdd = 7,         // STAT:FAV:ADD <id>
    kFavDel = 8,         // STAT:FAV:DEL <id>
    kSetMode = 9,        // PLAY:MODE AUTO|DIRECT|PROXY (Etappe 3d.2)
    kBrowserPlay = 10,
};

struct ScpiResult {
    bool ok = true;
    // Begrenzt (Etappe 3c: STAT:LIST? kann alle Sender enthalten).
    char response[1600] = {0};  // ohne Zeilenende
    ScpiAction action = ScpiAction::kNone;
    uint8_t volume = 0;                       // fuer kSetVolume
    unsigned browserIndex = 0;
    streamresolver::StreamMode streamMode =
        streamresolver::StreamMode::kAuto;  // fuer kSetMode
    char actionUrl[streamurl::kMaxUrl] = {0}; // fuer kSetUrl
    char stationId[stationstore::kMaxId] = {0};  // fuer STAT-Aktionen
    int errorCode = 0;                        // 0 = ok; sonst s. SCPI_COMMANDS
};

// Handler mit Fehlergedaechtnis fuer SYST:ERR?.
class ScpiHandler {
   public:
    // Eine Zeile verarbeiten (ohne CR/LF). Setzt out vollstaendig.
    void handle(const char* line, const ScpiStatus& status, ScpiResult& out);
    int lastErrorCode() const { return lastErrorCode_; }
    const char* lastErrorMessage() const { return lastErrorMessage_; }

   private:
    void setError(ScpiResult& out, int code, const char* message);
    void setOk(ScpiResult& out, const char* response);

    int lastErrorCode_ = 0;
    char lastErrorMessage_[96] = {0};
};
