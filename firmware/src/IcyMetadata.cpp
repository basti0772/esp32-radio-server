#include "IcyMetadata.h"

#include <cstring>

namespace icy {
namespace {

bool isContinuation(uint8_t c) { return (c & 0xC0) == 0x80; }

// Laenge einer gueltigen UTF-8-Sequenz ab data[0], sonst 0.
size_t utf8SequenceLen(const uint8_t* data, size_t len) {
    if (len == 0) return 0;
    const uint8_t lead = data[0];
    if (lead >= 0xC2 && lead <= 0xDF) {
        return (len >= 2 && isContinuation(data[1])) ? 2 : 0;
    }
    if (lead >= 0xE0 && lead <= 0xEF) {
        if (len < 3 || !isContinuation(data[1]) || !isContinuation(data[2])) {
            return 0;
        }
        if (lead == 0xE0 && data[1] < 0xA0) return 0;   // overlong
        if (lead == 0xED && data[1] > 0x9F) return 0;   // Surrogat
        return 3;
    }
    if (lead >= 0xF0 && lead <= 0xF4) {
        if (len < 4 || !isContinuation(data[1]) || !isContinuation(data[2]) ||
            !isContinuation(data[3])) {
            return 0;
        }
        if (lead == 0xF0 && data[1] < 0x90) return 0;   // overlong
        if (lead == 0xF4 && data[1] > 0x8F) return 0;   // > U+10FFFF
        return 4;
    }
    return 0;
}

void appendByte(char* out, size_t cap, size_t& pos, uint8_t byte) {
    if (pos + 1 < cap) out[pos++] = static_cast<char>(byte);
    out[pos] = '\0';
}

void appendSpaceIfNeeded(char* out, size_t cap, size_t& pos, bool& lastWasSpace) {
    if (!lastWasSpace && pos > 0) {
        appendByte(out, cap, pos, ' ');
        lastWasSpace = true;
    }
}

// Feld aus einem Metadatenblock ziehen: Prefix (z. B. "StreamTitle='")
// bis zum naechsten '. Rueckgabe false, wenn Prefix fehlt/abgeschnitten.
bool extractField(const uint8_t* data, size_t len, const char* prefix,
                  char* out, size_t outCap) {
    if (out != nullptr && outCap > 0) out[0] = '\0';
    if (data == nullptr || prefix == nullptr || out == nullptr || outCap == 0) {
        return false;
    }
    const size_t prefixLen = std::strlen(prefix);
    if (len < prefixLen) return false;
    for (size_t i = 0; i + prefixLen <= len; ++i) {
        if (std::memcmp(data + i, prefix, prefixLen) != 0) continue;
        const size_t start = i + prefixLen;
        size_t end = start;
        while (end < len && data[end] != '\'' && data[end] != '\0') ++end;
        if (end >= len) return false;  // nicht abgeschlossen
        sanitizeText(data + start, end - start, out, outCap);
        return out[0] != '\0';
    }
    return false;
}

}  // namespace

void sanitizeText(const uint8_t* data, size_t len, char* out, size_t outCap) {
    if (out == nullptr || outCap == 0) return;
    out[0] = '\0';
    if (data == nullptr) return;
    size_t pos = 0;
    bool lastWasSpace = true;  // fuehrende Spaces unterdruecken
    size_t i = 0;
    while (i < len) {
        const uint8_t c = data[i];
        if (c == '\0') break;  // ICY-Padding: Rest ist Fuellung
        if (c < 0x20 || c == 0x7F) {
            appendSpaceIfNeeded(out, outCap, pos, lastWasSpace);
            ++i;
            continue;
        }
        if (c == '\t' || c == ' ') {
            appendSpaceIfNeeded(out, outCap, pos, lastWasSpace);
            ++i;
            continue;
        }
        lastWasSpace = false;
        if (c < 0x80) {
            appendByte(out, outCap, pos, c);
            ++i;
            continue;
        }
        const size_t seq = utf8SequenceLen(data + i, len - i);
        if (seq > 0) {
            for (size_t k = 0; k < seq; ++k) {
                appendByte(out, outCap, pos, data[i + k]);
            }
            i += seq;
            continue;
        }
        // Latin-1-Einzelbyte -> UTF-8 (Codepunkt 0x80..0xFF).
        appendByte(out, outCap, pos, static_cast<uint8_t>(0xC0 | (c >> 6)));
        appendByte(out, outCap, pos, static_cast<uint8_t>(0x80 | (c & 0x3F)));
        ++i;
    }
    // Endspace entfernen (hoechstens einer durch Kollaps).
    if (pos > 0 && out[pos - 1] == ' ') {
        out[--pos] = '\0';
    }
    out[pos] = '\0';
}

bool parseStreamTitle(const uint8_t* data, size_t len, char* out, size_t outCap) {
    return extractField(data, len, "StreamTitle='", out, outCap);
}

bool parseStreamUrl(const uint8_t* data, size_t len, char* out, size_t outCap) {
    return extractField(data, len, "StreamUrl='", out, outCap);
}

void splitArtistTitle(const char* streamTitle, char* artist, size_t artistCap,
                      char* title, size_t titleCap) {
    if (artist != nullptr && artistCap > 0) artist[0] = '\0';
    if (title != nullptr && titleCap > 0) title[0] = '\0';
    if (streamTitle == nullptr || streamTitle[0] == '\0') return;
    const char* sep = std::strstr(streamTitle, " - ");
    if (sep == nullptr) {
        sanitizeText(reinterpret_cast<const uint8_t*>(streamTitle),
                     std::strlen(streamTitle), title, titleCap);
        return;
    }
    const size_t artistLen = static_cast<size_t>(sep - streamTitle);
    sanitizeText(reinterpret_cast<const uint8_t*>(streamTitle), artistLen,
                 artist, artistCap);
    const char* rest = sep + 3;
    sanitizeText(reinterpret_cast<const uint8_t*>(rest), std::strlen(rest),
                 title, titleCap);
    if (title != nullptr && titleCap > 0 && title[0] == '\0' &&
        artist != nullptr && artistCap > 0) {
        // Nur "Interpret - " geliefert: als Titel behalten, artist leer.
        sanitizeText(reinterpret_cast<const uint8_t*>(streamTitle),
                     std::strlen(streamTitle), title, titleCap);
        artist[0] = '\0';
    }
}

void Filter::finishMetaBlock() {
    ++metaBlocks_;
    char rawTitle[kMaxTitle] = {0};
    if (parseStreamTitle(metaBuf_, metaPos_, rawTitle, sizeof(rawTitle))) {
        splitArtistTitle(rawTitle, artist_, sizeof(artist_), title_,
                         sizeof(title_));
    }
    char url[kMaxUrl] = {0};
    if (parseStreamUrl(metaBuf_, metaPos_, url, sizeof(url))) {
        std::strncpy(streamUrl_, url, sizeof(streamUrl_) - 1);
        streamUrl_[sizeof(streamUrl_) - 1] = '\0';
    }
    metaLen_ = 0;
    metaPos_ = 0;
}

Filter::Result Filter::feed(const uint8_t* data, size_t len, uint8_t* out,
                            size_t outCap) {
    Result result;
    if (len > 0 && data == nullptr) {
        error_ = true;
        result.error = true;
        return result;
    }
    if (outCap > 0 && out == nullptr) {
        error_ = true;
        result.error = true;
        return result;
    }
    const bool pass = mode_ == Mode::kPassThrough;
    size_t inPos = 0;
    while (inPos < len) {
        if (metaint_ == 0) {
            // Keine Metadaten im Strom: alles ist Audio.
            if (result.produced >= outCap) break;
            const size_t space = outCap - result.produced;
            const size_t avail = len - inPos;
            const size_t take = avail < space ? avail : space;
            std::memcpy(out + result.produced, data + inPos, take);
            result.produced += take;
            inPos += take;
            break;
        }
        if (state_ == State::kAudio) {
            const uint8_t c = data[inPos];
            if (result.produced >= outCap) break;  // nichts verbrauchen
            out[result.produced++] = c;
            ++inPos;
            if (audioRemaining_ > 0) --audioRemaining_;
            if (audioRemaining_ == 0) state_ = State::kMetaLength;
            continue;
        }
        if (state_ == State::kMetaLength) {
            const uint8_t c = data[inPos];
            if (pass) {
                if (result.produced >= outCap) break;
                out[result.produced++] = c;
            }
            ++inPos;
            metaLen_ = static_cast<uint32_t>(c) * 16u;
            metaPos_ = 0;
            if (metaLen_ == 0) {
                audioRemaining_ = metaint_;
                state_ = State::kAudio;
            } else {
                state_ = State::kMeta;
            }
            continue;
        }
        // State::kMeta
        if (pass && result.produced >= outCap) break;
        const uint8_t c = data[inPos];
        if (pass) out[result.produced++] = c;
        if (metaPos_ < sizeof(metaBuf_)) {
            metaBuf_[metaPos_++] = c;
        }
        ++inPos;
        if (metaPos_ >= metaLen_) {
            finishMetaBlock();
            audioRemaining_ = metaint_;
            state_ = State::kAudio;
        }
    }
    result.consumed = inPos;
    result.error = error_;
    return result;
}

}  // namespace icy
