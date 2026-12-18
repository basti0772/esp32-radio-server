#pragma once

// Spieler-Sitzungsdaten und Payload-Parser fuer HELO/STAT/SETD/RESP.
// Rein C++ ohne Arduino-Abhaengigkeiten (host-testbar).
// Belege: docs/PROTOCOL.md §5/§6, docs/SLIMPROTO_PLAYBACK_SEQUENCE.md §2/§5.
#include <cstddef>
#include <cstdint>

enum class PlayerState : uint8_t {
    kNone = 0,          // keine TCP-Verbindung
    kTcpConnected = 1,  // TCP offen, HELO ausstehend
    kHeloReceived = 2,  // HELO geparst, Init gesendet/ausstehend
    kInitialized = 3,   // HELO + Init abgeschlossen, Heartbeat aktiv
    kDisconnected = 4,  // Verbindung endete (Werte bleiben zur Anzeige)
};

struct HeloInfo {
    bool parsed = false;
    uint8_t deviceId = 0;
    uint8_t revision = 0;
    uint8_t mac[6] = {0, 0, 0, 0, 0, 0};
    bool hasUuid = false;  // Layout mit UUID: Grundlaenge 36
    uint8_t uuid[16] = {0};
    uint16_t wlanChannelList = 0;  // Bit 0x8000 bitmapped, 0x4000 reconnect
    uint32_t bytesReceivedHigh = 0;
    uint32_t bytesReceivedLow = 0;
    char language[3] = {0, 0, 0};
    // Capabilities als begrenzte Kopie (gemessen 229 Zeichen).
    static constexpr size_t kCapabilitiesCap = 256;
    char capabilities[kCapabilitiesCap] = {0};
    size_t capabilitiesLen = 0;
    // Aus Capabilities abgeleitet (begrenzt, nur fuer Log/3b-Entscheidungen):
    char model[24] = {0};        // Wert von Model= (gemessen "baby")
    char firmware[32] = {0};     // Wert von Firmware=
    bool canHttps = false;       // Capability CanHTTPS vorhanden?
    bool hasMp3 = false;
    bool hasAac = false;
    bool hasOgg = false;
    bool hasFlac = false;
    bool hasWma = false;
};

struct StatInfo {
    bool parsed = false;
    bool fullLayout = false;  // payloadLen >= 51 (gemessen konstant 51)
    char eventCode[5] = {0, 0, 0, 0, 0};  // z. B. "STMt", "audg"
    uint32_t bytesReceivedHigh = 0;
    uint32_t bytesReceivedLow = 0;
    uint16_t signalStrength = 0;
    uint32_t elapsedMilliseconds = 0;
    uint32_t serverTimestamp = 0;
};

// HELO-Nutzlast auswerten (ohne Opcode/Laengenfeld).
// Layout mit UUID ab 36 Byte: id1 rev1 mac6 uuid16 wlan2 bytesH4 bytesL4
// lang2 caps...; ohne UUID (aeltere Firmware) Grundlaenge 20 Byte.
// false, wenn payloadLen < 20.
bool parseHelo(const uint8_t* payload, size_t payloadLen, HeloInfo& out);

// STAT-Nutzlast auswerten. Event-Code ab 4 Byte vorhanden; Zaehlerfelder
// nur bei >= 51 Byte (Offsets gemaess SLIMPROTO_PLAYBACK_SEQUENCE §5.1).
bool parseStat(const uint8_t* payload, size_t payloadLen, StatInfo& out);

// "aa:bb:cc:dd:ee:ff" formatieren (anonymisierte Test-MACs im Repo erlaubt).
void formatMac(const uint8_t mac[6], char out[18]);

// Eine Capability als Token suchen (komma-getrennt). Fuer "key=" wird der
// Wert (bis Komma) in valueOut kopiert.
bool capabilitiesHasToken(const char* caps, size_t capsLen, const char* token);
bool capabilitiesValue(const char* caps, size_t capsLen, const char* key,
                       char* valueOut, size_t valueCap);

// Sitzungszustand des einen unterstuetzten Logitech-Radios.
class PlayerSession {
   public:
    void resetConnection();
    void onTcpConnected(uint32_t nowMs);
    void onHelo(const HeloInfo& info, uint32_t nowMs);
    // SETD vom Client: id 0 = Name (Rest der Nutzlast). Andere IDs werden
    // nur gezaehlt. Rueckgabe: true, wenn ein neuer Name gespeichert wurde.
    bool onSetd(const uint8_t* payload, size_t payloadLen);
    void onStat(const StatInfo& info, uint32_t nowMs);
    void onDisconnect(uint32_t nowMs);

    PlayerState state() const { return state_; }
    bool connected() const {
        return state_ == PlayerState::kTcpConnected ||
               state_ == PlayerState::kHeloReceived ||
               state_ == PlayerState::kInitialized;
    }
    bool initialized() const { return state_ == PlayerState::kInitialized; }
    const HeloInfo& helo() const { return helo_; }
    const char* playerName() const { return playerName_; }
    const char* effectiveName() const {
        return playerName_[0] != '\0' ? playerName_ : "Squeezebox Radio";
    }
    uint8_t volume() const { return volume_; }
    void setVolume(uint8_t v) { volume_ = v; }
    uint32_t framesReceived() const { return framesReceived_; }
    uint32_t framesSent() const { return framesSent_; }
    uint32_t disconnects() const { return disconnects_; }
    uint32_t stmTimerCount() const { return stmTimerCount_; }
    uint32_t lastActivityMs() const { return lastActivityMs_; }
    void noteFrameReceived() { ++framesReceived_; }
    void noteFrameSent() { ++framesSent_; }

   private:
    PlayerState state_ = PlayerState::kNone;
    HeloInfo helo_;
    static constexpr size_t kNameCap = 32;
    char playerName_[kNameCap] = {0};
    uint8_t volume_ = 25;  // nur Anzeige-Default fuer 3a-Stubs, s. TEST_REPORT
    uint32_t framesReceived_ = 0;
    uint32_t framesSent_ = 0;
    uint32_t disconnects_ = 0;
    uint32_t stmTimerCount_ = 0;
    uint32_t lastActivityMs_ = 0;
};
