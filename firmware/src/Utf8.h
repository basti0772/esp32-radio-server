#pragma once
#include <cstddef>
#include <cstdint>

namespace utf8 {
inline bool isContinuation(uint8_t c) { return (c & 0xC0) == 0x80; }

// Laenge einer gueltigen UTF-8-Sequenz ab data[0], sonst 0.
inline size_t sequenceLength(const uint8_t* data, size_t len) {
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

}  // namespace utf8
