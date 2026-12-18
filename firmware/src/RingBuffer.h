#pragma once

// Fester Ringpuffer fuer den Streaming-Proxy (Etappe 3d.2, reine Logik,
// host-testbar). Der Speicher wird vom Aufrufer bereitgestellt (ESP32:
// einmalig alloziert, 4/8/16/32 KB nach Konfiguration), damit kein
// zweiter Puffer und keine unbegrenzte Allokation entstehen. push()
// ist alles-oder-nichts; Ueber-/Unterlauf werden gezaehlt.
#include <cstddef>
#include <cstdint>

class RingBuffer {
   public:
    RingBuffer() = default;
    RingBuffer(uint8_t* storage, size_t capacity)
        : storage_(storage), capacity_(capacity) {}

    void attach(uint8_t* storage, size_t capacity) {
        storage_ = storage;
        capacity_ = capacity;
        clear();
    }

    bool push(const uint8_t* data, size_t len) {
        if (len == 0) return true;
        if (storage_ == nullptr || data == nullptr || len > free()) {
            ++overflowCount_;
            return false;
        }
        for (size_t i = 0; i < len; ++i) {
            storage_[tail_] = data[i];
            tail_ = (tail_ + 1) % capacity_;
        }
        size_ += len;
        return true;
    }

    // Kontiguen Block ab dem Lesekopf sehen (ohne zu konsumieren).
    size_t peek(uint8_t* out, size_t maxLen) const {
        if (out == nullptr || maxLen == 0 || size_ == 0 || capacity_ == 0) {
            return 0;
        }
        size_t n = size_;
        const size_t contiguous = capacity_ - head_;
        if (n > contiguous) n = contiguous;
        if (n > maxLen) n = maxLen;
        for (size_t i = 0; i < n; ++i) out[i] = storage_[head_ + i];
        return n;
    }

    size_t read(uint8_t* out, size_t maxLen) {
        if (out == nullptr || maxLen == 0 || capacity_ == 0) return 0;
        if (size_ == 0) {
            ++underflowCount_;
            return 0;
        }
        size_t n = size_ < maxLen ? size_ : maxLen;
        const size_t first = capacity_ - head_ < n ? capacity_ - head_ : n;
        for (size_t i = 0; i < first; ++i) out[i] = storage_[head_ + i];
        if (n > first) {
            const size_t second = n - first;
            for (size_t i = 0; i < second; ++i) {
                out[first + i] = storage_[i];
            }
        }
        consume(n);
        return n;
    }

    void consume(size_t len) {
        if (len > size_) len = size_;
        if (capacity_ == 0) return;
        head_ = (head_ + len) % capacity_;
        size_ -= len;
        if (size_ == 0) {
            head_ = 0;
            tail_ = 0;
        }
    }

    void clear() {
        head_ = 0;
        tail_ = 0;
        size_ = 0;
    }

    size_t size() const { return size_; }
    size_t capacity() const { return capacity_; }
    size_t free() const { return capacity_ >= size_ ? capacity_ - size_ : 0; }
    bool empty() const { return size_ == 0; }
    uint32_t overflowCount() const { return overflowCount_; }
    uint32_t underflowCount() const { return underflowCount_; }
    void resetCounters() {
        overflowCount_ = 0;
        underflowCount_ = 0;
    }

   private:
    uint8_t* storage_ = nullptr;
    size_t capacity_ = 0;
    size_t head_ = 0;
    size_t tail_ = 0;
    size_t size_ = 0;
    uint32_t overflowCount_ = 0;
    uint32_t underflowCount_ = 0;
};
