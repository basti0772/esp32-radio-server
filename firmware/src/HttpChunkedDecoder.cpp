#include "HttpChunkedDecoder.h"

#include <cctype>
#include <cstring>

bool HttpChunkedDecoder::parseSizeLine(uint64_t& sizeOut) const {
    size_t i = 0;
    while (i < lineLen_ && (line_[i] == ' ' || line_[i] == '\t')) ++i;
    uint64_t value = 0;
    bool anyDigit = false;
    bool overflow = false;
    for (; i < lineLen_; ++i) {
        const char c = line_[i];
        if (c == ';') break;  // Chunk-Extension ignorieren
        const int hv = hexValue(static_cast<uint8_t>(c));
        if (hv < 0) {
            if (c == ' ' || c == '\t' || c == '\r') continue;
            return false;
        }
        anyDigit = true;
        if (value > (UINT64_MAX - static_cast<uint64_t>(hv)) / 16) {
            overflow = true;
        } else {
            value = value * 16 + static_cast<uint64_t>(hv);
        }
    }
    if (!anyDigit || overflow) return false;
    sizeOut = value;
    return true;
}

HttpChunkedDecoder::Result HttpChunkedDecoder::feed(const uint8_t* data,
                                                    size_t len, uint8_t* out,
                                                    size_t outCap) {
    Result result;
    if (len > 0 && data == nullptr) {
        fail("Chunked-Eingabe fehlt");
        result.error = true;
        return result;
    }
    if (outCap > 0 && out == nullptr) {
        fail("Chunked-Ausgabe fehlt");
        result.error = true;
        return result;
    }
    size_t inPos = 0;
    while (inPos < len) {
        switch (state_) {
            case State::kSize: {
                const uint8_t c = data[inPos];
                if (c == '\n') {
                    ++inPos;
                    uint64_t size = 0;
                    if (lineLen_ > 0 && line_[lineLen_ - 1] == '\r') {
                        --lineLen_;
                    }
                    if (!parseSizeLine(size)) {
                        fail("Ungueltige Chunk-Groesse");
                        result.error = true;
                        result.consumed = inPos;
                        return result;
                    }
                    lineLen_ = 0;
                    if (size == 0) {
                        state_ = State::kTrailer;
                        trailerLineLen_ = 0;
                    } else {
                        remaining_ = size;
                        state_ = State::kData;
                    }
                } else {
                    if (lineLen_ + 1 >= sizeof(line_)) {
                        fail("Chunk-Groessenzeile zu lang");
                        result.error = true;
                        result.consumed = inPos;
                        return result;
                    }
                    line_[lineLen_++] = static_cast<char>(c);
                    ++inPos;
                }
                break;
            }
            case State::kData: {
                if (result.produced >= outCap) {
                    result.consumed = inPos;
                    return result;  // Ausgabepuffer voll: Rest spaeter
                }
                const size_t availableIn = len - inPos;
                const size_t spaceOut = outCap - result.produced;
                size_t take = availableIn < spaceOut ? availableIn : spaceOut;
                if (static_cast<uint64_t>(take) > remaining_) {
                    take = static_cast<size_t>(remaining_);
                }
                if (take == 0) {
                    result.consumed = inPos;
                    return result;
                }
                std::memcpy(out + result.produced, data + inPos, take);
                result.produced += take;
                inPos += take;
                remaining_ -= take;
                if (remaining_ == 0) state_ = State::kDataEnd;
                break;
            }
            case State::kDataEnd: {
                const uint8_t c = data[inPos];
                ++inPos;
                if (c == '\n') {
                    state_ = State::kSize;
                    lineLen_ = 0;
                } else if (c != '\r') {
                    fail("Chunk ohne CRLF-Trenner");
                    result.error = true;
                    result.consumed = inPos;
                    return result;
                }
                break;
            }
            case State::kTrailer: {
                const uint8_t c = data[inPos];
                ++inPos;
                if (c == '\n') {
                    if (trailerLineLen_ == 0 ||
                        (trailerLineLen_ == 1 && false)) {
                        state_ = State::kDone;
                        result.consumed = inPos;
                        return result;
                    }
                    trailerLineLen_ = 0;
                } else if (c != '\r' || trailerLineLen_ != 0) {
                    ++trailerLineLen_;
                    if (trailerLineLen_ > 512) {
                        fail("Trailer zu lang");
                        result.error = true;
                        result.consumed = inPos;
                        return result;
                    }
                }
                break;
            }
            case State::kDone:
                result.consumed = inPos;
                return result;
            case State::kError:
                result.error = true;
                result.consumed = inPos;
                return result;
        }
    }
    result.consumed = inPos;
    result.error = error();
    return result;
}

bool headerValueHasChunked(const char* value) {
    if (value == nullptr) return false;
    const size_t len = std::strlen(value);
    const char* needle = "chunked";
    const size_t needleLen = 7;
    if (len < needleLen) return false;
    for (size_t i = 0; i + needleLen <= len; ++i) {
        bool match = true;
        for (size_t j = 0; j < needleLen; ++j) {
            if (std::tolower(static_cast<unsigned char>(value[i + j])) !=
                needle[j]) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}
