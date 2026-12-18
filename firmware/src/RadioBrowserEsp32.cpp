#ifdef ARDUINO
#include "RadioBrowserClient.h"
#include "Config.h"
#include "StreamProxy.h"
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <cstring>

namespace rb {
namespace {
class EspTransport final : public Transport {
    void (*prepareTls_)();
    WiFiClientSecure socket_;
    uint8_t block_[256];
    int pos_ = 0, size_ = 0;
    uint32_t started_ = 0, timeout_ = 0;
 public:
    explicit EspTransport(void (*prepareTls)()) : prepareTls_(prepareTls) {}
    const char* open(const char* host, const char* request, const Options& o) override {
        if (WiFi.status()!=WL_CONNECTED) return "WiFi disconnected";
        prepareTls_();
        tlsreserve::releaseForTls();
        if (!StreamProxy::syncTimeIfNeeded(o.connectMs)) return "NTP time unavailable";
        pos_=size_=0;
        timeout_=o.readMs;
        socket_.useBuiltinCACertBundle();
        socket_.setHandshakeTimeout((o.connectMs+999)/1000);
        tlsreserve::logHeap(host);
        if (!socket_.connect(host,443,static_cast<int>(o.connectMs)))
            return "DNS or TLS connect failed";
        socket_.setTimeout(o.readMs);
        started_=millis();
        size_t len=std::strlen(request);
        return socket_.write(reinterpret_cast<const uint8_t*>(request),len)==len
            ? nullptr : "HTTP write failed";
    }
    int readByte() override {
        if (pos_<size_) return block_[pos_++];
        while (millis()-started_<timeout_) {
            int n=socket_.available();
            if (n>0) {
                size_=socket_.read(block_,n>int(sizeof(block_)) ? sizeof(block_) : n);
                if (size_<=0) return -2;
                pos_=1;
                return block_[0];
            }
            if (!socket_.connected()) return -1;
            delay(1);
        }
        return -2;
    }
    void close() override { socket_.stop(); }
};
}  // namespace

RadioBrowserClient& deviceClient(void (*prepareTls)()) {
    static EspTransport transport(prepareTls);
    static RadioBrowserClient client(transport,config::kRadioBrowser,esp_random());
    return client;
}
}  // namespace rb
#endif
