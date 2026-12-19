#pragma once
#include <cerrno>
#include <cstdint>

namespace streamprogress {
enum class Result { running, blocked, silent, socketError };

// Eine kurze Sendepause ist normale Flusskontrolle. select() ohne
// Schreibbereitschaft liefert ebenfalls keinen Fehler (err == 0).
inline bool transient(int err) {
    return !err || err == EAGAIN || err == EWOULDBLOCK || err == EINTR ||
           err == ENOBUFS || err == ENOMEM;
}

class Monitor {
    uint32_t lastTx_ = 0;
    unsigned attempts_ = 0;
 public:
    static constexpr uint32_t timeoutMs = 20000;
    void manualStart() { attempts_ = 0; }
    void progress(uint32_t now) { lastTx_ = now; }
    uint32_t elapsed(uint32_t now) const { return now - lastTx_; }
    Result check(uint32_t now, bool pending, int err) const {
        if (!transient(err)) return Result::socketError;
        if (elapsed(now) < timeoutMs) return Result::running;
        return pending ? Result::blocked : Result::silent;
    }
    bool allowRestart(bool active) {
        if (!active || attempts_ >= 5) return false;
        ++attempts_;
        return true;
    }
};
}  // namespace streamprogress
