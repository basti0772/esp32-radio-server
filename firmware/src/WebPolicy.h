#pragma once
#include <string>
#include <cstdint>
#include <cstring>

namespace api {
using std::string;

inline bool allowSlim(const string& cmd,bool peer,bool session) {
    return session && (peer || cmd=="serverstatus" || cmd=="firmwareupgrade" ||
                       cmd=="status" || cmd=="displaystatus");
}

inline string lower(string s) {
    for(char& c:s) if(c>='A' && c<='Z') c+='a'-'A';
    return s;
}
inline string trim(const string& s) {
    const auto i=s.find_first_not_of(" \t");
    return i==string::npos ? "" : s.substr(i,s.find_last_not_of(" \t")-i+1);
}
inline bool asciiId(const string& s) {
    return !s.empty() && s.size()<=31 &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==string::npos;
}
inline int command(const string& line,string& id) {
    id.clear();
    if(line.size()>255) return 413;
    if(line.empty()) return 400;
    for(unsigned char c:line) if(c<32 || c>=127 || c==';') return 400;
    for(auto q:{"PLAY:START","PLAY:STOP","PLAY:VOL?","PLAY:STAT?","PLAY:CONN?","NET:IP?"})
        if(line==q) return 200;
    auto i=line.find(' ');
    if(i==string::npos) return 403;
    auto verb=line.substr(0,i), arg=line.substr(i+1);
    if(verb=="PLAY:VOL") {
        if(arg.empty() || arg.size()>3 || arg.find_first_not_of("0123456789")!=string::npos ||
           (arg.size()==3 && arg>"100")) return 422;
        return 200;
    }
    if(verb!="STAT:SEL" && verb!="STAT:FAV:ADD" && verb!="STAT:FAV:DEL") return 403;
    if(!asciiId(arg)) return 422;
    id=arg;
    return 200;
}

struct Headers {
    string host,origin,auth,type,method,fields;
    size_t length=0;
    bool hasLength=false;
    int parse(const string& req,size_t end) {
        if(req.size()>4096 || end>req.size()) return 413;
        auto pos=req.find("\r\n");
        if(pos==string::npos || req.find('\0')!=string::npos) return 400;
        for(size_t j=0;j<pos;++j) if((unsigned char)req[j]<32) return 400;
        const auto first=req.find(' ');
        if(first>=pos || pos<10 || req.find(' ',first+1)!=pos-9 ||
           (req.compare(pos-9,9," HTTP/1.1") && req.compare(pos-9,9," HTTP/1.0"))) return 400;
        pos+=2;
        while(pos+2<end) {
            auto stop=req.find("\r\n",pos);
            if(stop==string::npos || stop>=end) return 400;
            auto line=req.substr(pos,stop-pos);
            pos=stop+2;
            auto colon=line.find(':');
            if(!colon || colon==string::npos) return 400;
            auto key=lower(line.substr(0,colon)), v=trim(line.substr(colon+1));
            if(key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")!=string::npos) return 400;
            for(unsigned char c:v) if(c<32 || c==127) return 400;
            if(key=="transfer-encoding" || key=="expect") return 400;
            if(key=="content-length") {
                if(hasLength || v.empty()) return 400;
                hasLength=true;
                for(char c:v) {
                    if(c<'0'||c>'9') return 400;
                    length=10*length+c-'0';
                    if(length>4096-end) return 413;
                }
                continue;
            }
            string* dest=key=="host"?&host:key=="origin"?&origin:
                key=="authorization"?&auth:key=="content-type"?&type:
                key=="access-control-request-method"?&method:
                key=="access-control-request-headers"?&fields:nullptr;
            if(dest) {
                if(!dest->empty() || v.empty()) return 400;
                *dest=v;
            }
        }
        return pos+2==end && end+length==req.size()?200:400;
    }
    int check(const string& verb,const string& path,const string& expected,bool pages,bool& cors) const {
        cors=false;
        if(path!="/api/status" && path!="/api/scpi") return 404;
        if(host!=expected || expected=="0.0.0.0:9000") return 403;
        cors=pages && origin=="https://basti0772.github.io";
        if(!cors && origin!="http://"+host && !(origin.empty() && verb=="GET")) return 403;
        const string wanted=path=="/api/status"?"GET":"POST";
        if(verb=="OPTIONS") {
            if(method!=wanted || length || fields.empty()) return 403;
            bool bearer=false,content=false;
            size_t start=0;
            for(;;) {
                auto i=fields.find(',',start);
                auto name=lower(trim(fields.substr(start,i-start)));
                if(name=="authorization" && !bearer) bearer=true;
                else if(name=="content-type" && !content) content=true;
                else return 403;
                if(i==string::npos) break;
                start=i+1;
            }
            return bearer?204:403;
        }
        if(verb!=wanted) return 405;
        if(verb=="GET") return length?400:200;
        if(!hasLength || !length) return 400;
        if(length>255) return 413;
        auto t=lower(type);
        if(t!="text/plain" && t!="text/plain; charset=utf-8" && t!="text/plain;charset=utf-8") return 415;
        return 200;
    }
};

// Keep authentication lazy. Preflight never reads a token or calls SCPI.
template<class Verify,class Execute>
int authorize(const Headers& h,const string& verb,const string& path,
              const string& expected,bool pages,bool& cors,Verify verify,Execute execute) {
    const int code=h.check(verb,path,expected,pages,cors);
    if(code!=200) return code;
    if(!verify(h.auth)) return 401;
    return execute();
}

struct Bucket {
    uint32_t last=0,credit=5000;
    bool take(uint32_t now,uint32_t rate=1,uint32_t cap=5000) {
        uint32_t elapsed=now-last;
        last=now;
        if(elapsed>=cap || credit+elapsed*rate>=cap) credit=cap;
        else credit+=elapsed*rate;
        if(credit<1000) return false;
        credit-=1000;
        return true;
    }
};
struct Limits {
    struct Slot { uint32_t ip=0; Bucket calls; uint32_t volume[4]={}; unsigned n=0; };
    Slot slots[6];
    Bucket global{0,15000};
    bool take(uint32_t ip,uint32_t now,bool volume) {
        if(!ip || !global.take(now,3,15000)) return false;
        Slot* freeSlot=nullptr;
        for(auto& s:slots) {
            if(s.ip==ip) {
                if(!s.calls.take(now)) return false;
                if(volume) {
                    auto& t=s.volume[s.n%4];
                    if(s.n>=4 && now-t<1000) return false;
                    t=now;
                    ++s.n;
                }
                return true;
            }
            if(!s.ip || now-s.calls.last>=60000) freeSlot=&s;
        }
        if(!freeSlot) return false;
        *freeSlot=Slot{};
        freeSlot->ip=ip;
        freeSlot->calls.take(now);
        if(volume) freeSlot->volume[freeSlot->n++]=now;
        return true;
    }
};
} // namespace api
