#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rb {
constexpr unsigned kMaxPage = 10;
constexpr unsigned kMenuSize = 50;
struct Options {
    unsigned limit = 10;
    uint32_t offset = 0;
    uint32_t connectMs = 4500;
    uint32_t readMs = 6000;
};

struct Station {
    char name[96], country[3], codec[16], url[320];
    bool hls;
    char genre[32], icon[128];
    uint16_t bitrate;
};
struct Page {
    Station rows[kMaxPage];
    unsigned count;
};

// Ein Transport liefert die rohe HTTP-Antwort. EOF = -1, Fehler < -1.
struct Transport {
    virtual const char* open(const char* host, const char* request,
                             const Options& options) = 0;
    virtual int readByte() = 0;
    virtual void close() = 0;
};

class RadioBrowserClient {
 public:
    RadioBrowserClient(Transport& io, Options options = {}, unsigned seed = 0)
        : io_(io), options_(options), mirror_(seed % 2) {}
    // cmd in Grossbuchstaben. nullptr bedeutet Erfolg. Ziel mindestens 1600 B.
    const char* command(const char* cmd, const char* arg, char (&out)[1600],
                        bool busy = false);
    const Page& page() const { return page_; }
    uint32_t offset() const { return offset_; }
    unsigned limit() const { return options_.limit; }
    uint32_t revision() const { return revision_; }
    // Die erste API-Seite bleibt separat fuer SCPI. Weitere Treffer
    // speichern nur die benoetigten Strings bis zur naechsten Suche.
    unsigned loaded() const { return page_.count + extra_.size(); }
    bool more() const { return more_; }
    const char* extend();
    const char* moveMenu(bool forward);
    const Station* at(unsigned index) const;
 private:
    struct Compact {
        std::string name, url, codec, country, genre, icon;
        bool hls;
        uint16_t bitrate;
    };
    std::vector<Compact> extra_;
    mutable Station scratch_{};
    bool more_ = false;
    const char* fetch(const char* filter, uint32_t offset, unsigned limit, Page& candidate);
    void commitPage(const Page& candidate, uint32_t offset);
    Transport& io_;
    Options options_;
    unsigned mirror_;
    Page page_{};
    uint32_t offset_ = 0;
    uint32_t revision_ = 0;
    char filter_[320]{};
};
#ifdef ARDUINO
RadioBrowserClient& deviceClient(void (*prepareTls)());
#endif
}  // namespace rb
