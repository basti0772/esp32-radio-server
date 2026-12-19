#pragma once

// Serielle Protokollierung (115200 Baud), Log-Level 0=Error..3=Debug.
// Format: [<ms seit Boot>] [<TAG>] <Nachricht>. Passwoerter werden nie
// geloggt (Aufrufer-Verantwortung, WifiManager haelt sich daran).
#include <Arduino.h>
#include "Config.h"
#include <cstddef>
#include <cstdint>

enum class LogLevel : uint8_t {
    kError = 0,
    kWarn = 1,
    kInfo = 2,
    kDebug = 3,
};

class Logger {
   public:
    static void begin(unsigned long baud, LogLevel level);
    static void setLevel(LogLevel level) { level_ = level; }
    static LogLevel level() { return level_; }
    static bool enabled(LogLevel level) {
        return static_cast<uint8_t>(level) <= static_cast<uint8_t>(level_);
    }
    static void log(LogLevel level, const char* tag, const char* fmt, ...);
    // Hexdump in 16-Byte-Zeilen (nur bei aktiviertem Level ausgegeben).
    static void hexDump(LogLevel level, const char* tag, const uint8_t* data,
                        size_t len);
    static void heapInfo(const char* tag);

   private:
    static LogLevel level_;
};

#define LOGE(tag, ...) Logger::log(LogLevel::kError, tag, __VA_ARGS__)
#define LOGW(tag, ...) Logger::log(LogLevel::kWarn, tag, __VA_ARGS__)
#define LOGI(tag, ...) Logger::log(LogLevel::kInfo, tag, __VA_ARGS__)
#define LOGD(tag, ...) do { if (config::kDefaultLogLevel >= 3) \
    Logger::log(LogLevel::kDebug, tag, __VA_ARGS__); } while (0)
