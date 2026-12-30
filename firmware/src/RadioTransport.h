#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace radioio {
// Six normal 5 s keepalive intervals without a complete inbound frame.
inline bool rxExpired(uint32_t now,uint32_t last){ return now-last>=30000; }

// A positive send consumes that prefix, zero means retry later, negative is fatal.
// Keep only unsent bytes. Never append to a failed byte stream.
template<size_t Limit>
class Outbox {
    uint8_t* bytes_=nullptr;
    size_t pos_=0, end_=0;
    uint32_t since_=0;
    bool failed_=false;
public:
    Outbox()=default;
    Outbox(const Outbox&)=delete;
    Outbox& operator=(const Outbox&)=delete;
    ~Outbox(){ reset(); }
    void reset(){
        std::free(bytes_);
        bytes_=nullptr;
        pos_=end_=0;
        failed_=false;
    }
    bool failed() const { return failed_; }
    size_t pending() const { return end_-pos_; }
    uint32_t age(uint32_t now) const { return pending()?now-since_:0; }

    template<class Send>
    bool write(const uint8_t* data,size_t n,uint32_t now,Send send){
        if(failed_) return false;
        if(!n) return true;
        if(!pending()){
            const int sent=send(data,n);
            if(sent<0 || size_t(sent)>n){ failed_=true; return false; }
            if(size_t(sent)==n) return true;
            data+=sent;
            n-=sent;
            since_=now;
        }
        if(n>Limit-pending()){ failed_=true; return false; }
        if(pos_){
            std::memmove(bytes_,bytes_+pos_,pending());
            end_-=pos_;
            pos_=0;
        }
        auto* p=static_cast<uint8_t*>(std::realloc(bytes_,end_+n));
        if(!p){ failed_=true; return false; }
        bytes_=p;
        std::memcpy(bytes_+end_,data,n);
        end_+=n;
        return true;
    }

    template<class Send>
    bool poll(uint32_t now,Send send){
        if(failed_) return false;
        if(!pending()) return true;
        if(age(now)>=3000){ failed_=true; return false; }
        const size_t count=pending()>1024?1024:pending();
        const int sent=send(bytes_+pos_,count);
        if(sent<0 || size_t(sent)>count){ failed_=true; return false; }
        pos_+=sent;
        if(!pending()) reset();
        return true;
    }
};

// One short-lived recovery opportunity, only for the previous HELO identity.
class Resume {
    uint8_t player_[6]={};
    uint32_t lost_=0,ready_=0;
    bool armed_=false,waiting_=false;
public:
    void cancel(){ armed_=waiting_=false; }
    void lost(uint32_t now,const uint8_t* mac,bool playing,bool unexpected){
        cancel();
        if(!playing || !unexpected || (mac[0]&1)) return;
        for(unsigned i=0;i<6;++i) armed_|=mac[i]!=0;
        std::memcpy(player_,mac,6);
        lost_=now;
    }
    bool due(uint32_t now,const uint8_t* mac,bool initialized){
        if(!armed_) return false;
        if(now-lost_>=120000){ cancel(); return false; }
        if(!initialized) return false;
        if(std::memcmp(player_,mac,6)){ cancel(); return false; }
        if(!waiting_){ ready_=now; waiting_=true; }
        if(now-ready_<2000) return false;
        cancel();
        return true;
    }
};
} // namespace radioio
