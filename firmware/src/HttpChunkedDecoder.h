#pragma once

// HTTP-Chunked-Transfer-Encoding (Etappe 3d.2, reine Zustandsmaschine,
// host-testbar): Rahmenzeile mit Hex-Groesse (Chunk-Extensions werden
// ignoriert), Nutzdaten, CRLF/LF, Trailer bis zur Leerzeile. Eingaben
// duerfen beliebig fragmentiert sein; ist der Ausgabepuffer voll,
// meldet feed() den noch nicht verbrauchten Rest zurueck.
#include <cstddef>
#include <cstdint>

class HttpChunkedDecoder {
   public:
    struct Result {
        size_t consumed = 0;  // aus dem Eingabepuffer verbrauchte Bytes
        size_t produced = 0;  // dekodierte Nutzdaten im Ausgabepuffer
        bool error = false;   // Protokollfehler aufgetreten
    };

    void reset() {
        state_ = State::kSize;
        remaining_ = 0;
        lineLen_ = 0;
        trailerLineLen_ = 0;
        errorStr_[0] = '\0';
    }

    Result feed(const uint8_t* data, size_t len, uint8_t* out, size_t outCap);

    bool done() const { return state_ == State::kDone; }
    bool error() const { return state_ == State::kError; }
    const char* errorText() const { return errorStr_; }

   private:
    enum class State : uint8_t {
        kSize = 0,
        kData = 1,
        kDataEnd = 2,   // erwartetes CRLF (oder LF) nach den Nutzdaten
        kTrailer = 3,
        kDone = 4,
        kError = 5,
    };

    static int hexValue(uint8_t c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    bool parseSizeLine(uint64_t& sizeOut) const;
    void fail(const char* message) {
        state_ = State::kError;
        size_t i = 0;
        if (message != nullptr) {
            for (; message[i] != '\0' && i + 1 < sizeof(errorStr_); ++i) {
                errorStr_[i] = message[i];
            }
        }
        errorStr_[i] = '\0';
    }

    State state_ = State::kSize;
    uint64_t remaining_ = 0;
    char line_[32] = {0};
    size_t lineLen_ = 0;
    size_t trailerLineLen_ = 0;
    char errorStr_[64] = {0};
};

// true, wenn ein Transfer-Encoding-Wert das Token "chunked" enthaelt
// (case-insensitiv, Komma-getrennt tolerant).
bool headerValueHasChunked(const char* value);
