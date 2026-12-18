#pragma once

// ICY-Metadaten-Zustandsmaschine (Etappe 3d.3, reine Logik, host-testbar).
// Trennt Audiostrom und Metadatenbloecke (Metaint-Abstand), auch wenn ein
// Block ueber mehrere TCP-Pakete fragmentiert ist. Zwei Modi:
//  - kPassThrough: alle Bytes unveraendert weiter (das Radio parst die
//    Metadaten selbst; hart belegt im Direktpfad 3b/3c),
//  - kStrip: Metadaten werden entfernt, Titel nur im ESP32 gespeichert.
// In beiden Modi werden StreamTitle/StreamUrl beobachtet und begrenzt
// gespeichert. Aeltere Zeichencodierungen (Latin-1) werden als UTF-8
// normalisiert; gueltiges UTF-8 bleibt erhalten.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace icy {

constexpr size_t kMaxTitle = 96;
constexpr size_t kMaxArtist = 96;
constexpr size_t kMaxUrl = 256;
constexpr size_t kMaxName = 96;

// Bytes als Text normalisieren: Steuerzeichen -> Leerzeichen, mehrfache
// Leerzeichen kollabieren, gueltiges UTF-8 behalten, einzelne Bytes
// >= 0x80 (Latin-1-Annahme) in UTF-8 ueberfuehren. Ausgabe begrenzt.
void sanitizeText(const uint8_t* data, size_t len, char* out, size_t outCap);

// StreamTitle aus einem ICY-Metadatenblock lesen (NUL-Padding erlaubt).
bool parseStreamTitle(const uint8_t* data, size_t len, char* out, size_t outCap);
bool parseStreamUrl(const uint8_t* data, size_t len, char* out, size_t outCap);

// "Interpret - Titel" trennen (erstes " - "). Ohne Trenner: artist
// leer, title = Gesamtext. Beide Ausgaben begrenzt + normalisiert.
void splitArtistTitle(const char* streamTitle, char* artist, size_t artistCap,
                      char* title, size_t titleCap);

class Filter {
   public:
    enum class Mode : uint8_t { kStrip = 0, kPassThrough = 1 };

    struct Result {
        size_t consumed = 0;
        size_t produced = 0;
        bool error = false;  // derzeit immer false (defensiv tolerant)
    };

    Filter() = default;
    Filter(uint32_t metaint, Mode mode) { reset(metaint, mode); }

    void reset(uint32_t metaint, Mode mode) {
        metaint_ = metaint;
        mode_ = mode;
        audioRemaining_ = metaint;
        state_ = State::kAudio;
        metaLen_ = 0;
        metaPos_ = 0;
        metaBlocks_ = 0;
        title_[0] = '\0';
        artist_[0] = '\0';
        streamUrl_[0] = '\0';
        error_ = false;
    }
    void setMetaint(uint32_t metaint) {
        metaint_ = metaint;
        audioRemaining_ = metaint;
        state_ = metaint == 0 ? State::kAudio : State::kAudio;
        metaLen_ = 0;
        metaPos_ = 0;
    }
    void setMode(Mode mode) { mode_ = mode; }
    void setIcyName(const char* name) {
        if (name == nullptr) {
            icyName_[0] = '\0';
            return;
        }
        sanitizeText(reinterpret_cast<const uint8_t*>(name), std::strlen(name),
                     icyName_, sizeof(icyName_));
    }

    Result feed(const uint8_t* data, size_t len, uint8_t* out, size_t outCap);
    bool error() const { return error_; }

    const char* title() const { return title_; }
    const char* artist() const { return artist_; }
    const char* streamUrl() const { return streamUrl_; }
    const char* icyName() const { return icyName_; }
    uint32_t metaint() const { return metaint_; }
    uint32_t metaBlocks() const { return metaBlocks_; }

    // Anzeige-Titel wie fuer Web/SCPI: StreamTitle, sonst icy-name.
    const char* displayTitle() const {
        return title_[0] != '\0' ? title_ : icyName_;
    }

   private:
    enum class State : uint8_t { kAudio = 0, kMetaLength = 1, kMeta = 2 };
    void finishMetaBlock();

    static constexpr size_t kMaxMetaBlock = 255 * 16;  // 4080 Byte
    Mode mode_ = Mode::kStrip;
    uint32_t metaint_ = 0;
    uint32_t audioRemaining_ = 0;
    State state_ = State::kAudio;
    uint32_t metaLen_ = 0;
    uint32_t metaPos_ = 0;
    uint8_t metaBuf_[kMaxMetaBlock] = {0};
    char title_[kMaxTitle] = {0};
    char artist_[kMaxArtist] = {0};
    char streamUrl_[kMaxUrl] = {0};
    char icyName_[kMaxName] = {0};
    uint32_t metaBlocks_ = 0;
    bool error_ = false;
};

}  // namespace icy
