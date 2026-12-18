#include "Logger.h"

#include <cstdarg>
#include <cstdio>

LogLevel Logger::level_ = LogLevel::kInfo;

void Logger::begin(unsigned long baud, LogLevel level) {
    level_ = level;
    Serial.begin(baud);
}

void Logger::log(LogLevel level, const char* tag, const char* fmt, ...) {
    if (!enabled(level)) return;
    char msg[384];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    Serial.printf("[%lu] [%s] %s\n", static_cast<unsigned long>(millis()),
                  tag != nullptr ? tag : "?", msg);
}

void Logger::hexDump(LogLevel level, const char* tag, const uint8_t* data,
                     size_t len) {
    if (!enabled(level) || data == nullptr || len == 0) return;
    static const char* kHex = "0123456789abcdef";
    for (size_t off = 0; off < len; off += 16) {
        char line[80];
        size_t col = 0;
        col += static_cast<size_t>(
            std::snprintf(line + col, sizeof(line) - col, "  +%04u: ",
                          static_cast<unsigned>(off)));
        const size_t row = (len - off < 16) ? (len - off) : 16;
        for (size_t i = 0; i < row; ++i) {
            const uint8_t b = data[off + i];
            line[col++] = kHex[(b >> 4) & 0xF];
            line[col++] = kHex[b & 0xF];
            line[col++] = ' ';
            if (col > sizeof(line) - 8) break;
        }
        line[col] = '\0';
        log(level, tag, "%s", line);
    }
}

void Logger::heapInfo(const char* tag) {
#if defined(ARDUINO_ARCH_ESP32)
    Logger::log(LogLevel::kInfo, tag, "Free heap: %u bytes", ESP.getFreeHeap());
    Logger::log(LogLevel::kInfo, tag, "Min free heap: %u bytes",
                ESP.getMinFreeHeap());
#else
    Logger::log(LogLevel::kInfo, tag, "Free heap: (nur ESP32)");
#endif
}
