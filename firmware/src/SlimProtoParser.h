#pragma once

// Reine (Arduino-freie) SlimProto-Framing- und strm-/aude-/audg-Builder.
// Host-testbar (firmware/test/host). Belege: docs/PROTOCOL.md §2/§5/§6/§7 und
// docs/SLIMPROTO_PLAYBACK_SEQUENCE.md §1/§3 (LMS 9.1.1, Versuche 4/5).
//
// Client -> Server: opcode[4] | u32BE payload_len | payload
// Server -> Client: u16BE (payload_len+4) | opcode[4] | payload
#include <cstddef>
#include <cstdint>

namespace slimproto {

// Groesste akzeptierte Client-Nutzlast pro Frame. Gemessen: HELO 265 B,
// STAT 51 B, RESP <= 729 B (Versuch 5). 4096 B gibt Reserve fuer RESP-Koepfe;
// BODY-Frames im Proxy-Betrieb gehoeren nicht zu Etappe 3a (kein Playback).
constexpr size_t kMaxPayload = 4096;
// Vor jedem Lesen sind alle fertigen Frames abgearbeitet. Platz fuer einen
// unvollstaendigen Frame plus den naechsten TCP-Leseblock reicht.
constexpr size_t kReadChunk = 512;
constexpr size_t kBufferSize = 8 + kMaxPayload + kReadChunk;

struct Frame {
    char opcode[5] = {0, 0, 0, 0, 0};  // 4 ASCII + NUL
    const uint8_t* payload = nullptr;  // gueltig bis zum naechsten feed()
    size_t payloadLen = 0;
};

// Eingangs-Parser fuer den Client->Server-Strom. TCP kennt keine
// Nachrichtengrenzen: Fragmente und mehrere Frames pro Chunk sind zulaessig.
// Vertrag: Ein zurueckgegebenes Frame muss verarbeitet sein, bevor erneut
// feed() aufgerufen wird (Payload zeigt in den internen Puffer).
class Parser {
   public:
    void reset();

    // Neue Bytes einhaengen. false = Protokollfehler (Laenge zu gross oder
    // Pufferueberlauf); dann muss der Aufrufer die Verbindung schliessen.
    bool feed(const uint8_t* data, size_t len);

    // Naechstes vollstaendiges Frame lesen (sofort konsumiert).
    // false = noch nicht genug Bytes oder Fehler (siehe error()).
    bool next(Frame& out);

    bool error() const { return error_; }
    bool overflow() const { return overflow_; }
    size_t buffered() const { return tail_ - head_; }

   private:
    uint8_t buf_[kBufferSize];
    size_t head_ = 0;
    size_t tail_ = 0;
    bool error_ = false;
    bool overflow_ = false;
};

// Server->Client-Frame bauen: u16BE(Len+4) | opcode | payload.
// false, wenn payloadLen > 65531 oder out zu klein ist.
bool buildServerFrame(const char opcode[4], const uint8_t* payload,
                      size_t payloadLen, uint8_t* out, size_t outCap,
                      size_t& outLen);

// ---- strm-Header (24 Byte, festes Layout, SLIMPROTO_PLAYBACK_SEQUENCE §3)
void buildStrm24(uint8_t out[24], char command, char autostart, char format,
                 char pcmSampleSize, char pcmSampleRate, char pcmChannels,
                 char pcmEndianness, uint8_t threshold,
                 uint8_t transitionPeriod, char transitionType,
                 uint8_t flags, uint8_t outputThreshold, uint32_t replayGain,
                 uint16_t serverPort, const uint8_t serverIp[4]);

// Keepalive-Antwort auf STAT/STMt: 't','0','m','?'..., alles sonst 0.
void buildStrmKeepalive24(uint8_t out[24]);
// Stop: wie Keepalive, aber Kommando 'q' (eigentlich fuer Etappe 3b).
void buildStrmStop24(uint8_t out[24]);

// ---- Kleine Server-Payloads
// aude: 2 Byte [enabled, enabled] (LMS audio_outputs_enable, pack 'CC').
bool buildAude(bool enabled, uint8_t out[2]);
// audg: pack 'NNCCNN' = oldGainL, oldGainR (u32BE 16.16), digitalVolumeControl,
// preamp, newGainL, newGainR. Gaine in 16.16-Festkomma (0x00010000 = 0 dB).
bool buildAudg(uint32_t oldGain, uint32_t newGain, uint8_t digitalVolumeControl,
               uint8_t preamp, uint8_t out[18]);
// setd-Anfrage "playername": 1 Byte firmwareid 0 (LMS getPlayerSetting).
bool buildSetdPlayernameRequest(uint8_t out[1]);
// cont (Etappe 3b vorbereitet, in 3a nicht gesendet):
// u32BE metaint | u16BE loop | u8 guid_count | guids...
bool buildCont(uint32_t metaint, uint16_t loopCount, uint8_t guidCount,
               uint8_t out[7]);

// HTTP-Statuscode aus einer RESP-Nutzlast (roher Antwortkopf) extrahieren.
// 0, wenn nicht als "HTTP/... <code>" parsebar.
uint16_t parseHttpStatusCode(const uint8_t* data, size_t len);

// --- Etappe 3b: RESP-Kopf, META-Titel, Direkt-Start, Lautstaerke ---

// Geparster HTTP-Antwortkopf aus einer RESP-Nutzlast (Sequenz §5.2).
struct RespInfo {
    uint16_t status = 0;              // 0 = nicht parsebar
    uint32_t icyMetaint = 0;          // 0, wenn Header fehlt/unparsebar
    bool hasMetaint = false;
    char contentType[64] = {0};
    char location[512] = {0};         // nur bei 3xx relevant
    bool hasLocation = false;
    char icyName[64] = {0};
    char icyBr[16] = {0};
};

// Status + Header (case-insensitiv) aus dem RESP-Kopf lesen. true, wenn
// ein HTTP-Statuscode gefunden wurde (auch bei sonst leeren Headern).
bool parseRespHeaders(const uint8_t* data, size_t len, RespInfo& out);

// ICY-Titel aus einer META-Nutzlast: StreamTitle='...';  (NUL-aufgefuellt).
// false, wenn kein StreamTitle-Muster gefunden wird.
bool parseIcyStreamTitle(const uint8_t* data, size_t len, char* out,
                         size_t outCap);

// Direkt-Start-Frame 'strm s' (24-Byte-Header + Request-String) nach
// Sequenz-Spezifikation §3/§3.3: Autostart '3', MP3: format 'm', Feld3 '?',
// threshold 48, output 1; AAC: format 'a', Feld3 '2' (ADTS), threshold 20,
// output 0. Nur 'm'/'a' werden akzeptiert (Etappe 3b). false bei anderem
// Format, nullptr oder zu kleinem Puffer.
bool buildStreamStartCommand(char format, const uint8_t serverIp[4],
                             uint16_t serverPort, const char* request,
                             uint8_t* out, size_t outCap, size_t& outLen);

// UI-Lautstaerke 0..100 -> Gain 16.16 wie LMS (Squeezebox2.pm: linear
// -50 dB bei 0 bis 0 dB bei 100, Stufe 0 = mute/Gain 0; dBToFixed mit
// 8-Bit-Genauigkeit ab -30 dB). Eigene Implementierung der Mapping-Fakten.
uint32_t volumeToGain1616(uint8_t volume);

}  // namespace slimproto
