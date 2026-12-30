#include "RadioBrowserClient.h"
#include "HttpChunkedDecoder.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>

namespace rb {
namespace {
constexpr unsigned kMaxBody = 65536;
const char* const hosts[] = {"fi1.api.radio-browser.info", "de1.api.radio-browser.info"};

class Body {
    Transport& stream_;
    HttpChunkedDecoder decoder_;
    bool chunked_ = false;
    int remaining_ = -1;
    unsigned bytes_ = 0;
 public:
    explicit Body(Transport& s) : stream_(s) {}
    const char* headers() {
        char line[512];
        unsigned budget = 8192;
        for (unsigned row = 0; ; ++row) {
            unsigned n = 0;
            for (;;) {
                if (!budget--) return "HTTP header too large";
                int c = stream_.readByte();
                if (c < 0) return "HTTP header timeout or EOF";
                if (c == '\n') break;
                if (c == '\r') continue;
                if (!c || n >= sizeof(line)-1) return "Invalid HTTP header";
                line[n++] = static_cast<char>(std::tolower(c));
            }
            line[n] = 0;
            if (!row) {
                if (std::strncmp(line,"http/1.",7) || n < 12 ||
                    std::strncmp(line+8," 200",4) || (n > 12 && line[12]!=' '))
                    return "HTTP status not 200";
            } else if (!n) {
                return nullptr;
            } else if (!std::strncmp(line,"transfer-encoding:",18)) {
                if (!headerValueHasChunked(line+18)) return "Unsupported transfer encoding";
                chunked_ = true;
            } else if (!std::strncmp(line,"content-length:",15)) {
                char* end = nullptr;
                long size = std::strtol(line+15,&end,10);
                if (end == line+15 || *end || size < 0 || size > long(kMaxBody))
                    return "Invalid content length";
                remaining_ = static_cast<int>(size);
            }
        }
    }

    int get() {
        for (;;) {
            if (chunked_ ? decoder_.done() : remaining_ == 0) return -1;
            int c = stream_.readByte();
            if (c < 0) return (c == -1 && !chunked_ && remaining_ < 0) ? -1 : -2;
            if (chunked_) {
                uint8_t in = static_cast<uint8_t>(c), out = 0;
                auto r = decoder_.feed(&in,1,&out,1);
                if (r.error || !r.consumed) return -2;
                if (!r.produced) continue;
                c = out;
            } else if (remaining_ > 0) --remaining_;
            return ++bytes_ > kMaxBody ? -2 : c;
        }
    }
};

// Ein Zeichen Vorschau, kein JSON-Baum. Unbekannte Felder werden validiert
// und verworfen. Nur vollstaendige UTF-8-Zeichen ins Ziel schreiben.
class Json {
    Body& body_;
    int c_;
    void next() { c_ = body_.get(); }
    void space() { while (c_==' ' || c_=='\t' || c_=='\r' || c_=='\n') next(); }
    bool take(int c) {
        if (c_ != c) return false;
        next();
        return true;
    }
    bool hex4(unsigned& u) {
        u = 0;
        for (int i=0; i<4; ++i) {
            if (c_ < 0 || !std::isxdigit(c_)) return false;
            u = u*16 + (c_ <= '9' ? c_-'0' : std::tolower(c_)-'a'+10);
            next();
        }
        return true;
    }
    bool codepoint(unsigned& u) {
        if (take('\\')) {
            if (take('u')) {
                if (!hex4(u)) return false;
                if (u >= 0xd800 && u <= 0xdbff) {
                    unsigned lo;
                    if (!take('\\') || !take('u') || !hex4(lo) ||
                        lo < 0xdc00 || lo > 0xdfff) return false;
                    u = 0x10000 + (u-0xd800)*1024 + (lo-0xdc00);
                }
                return u < 0xd800 || u > 0xdfff;
            }
            if (c_ <= 0 || !std::strchr("\"\\/bfnrt",c_)) return false;
            u = std::strchr("bfnrt",c_) ? ' ' : c_;
            next();
            return true;
        }
        if (c_ < 32 || (c_ >= 128 && c_ < 194) || c_ > 244) return false;
        int n = c_ < 128 ? 0 : c_ < 224 ? 1 : c_ < 240 ? 2 : 3;
        u = n ? c_ & (63 >> n) : c_;
        next();
        for (int i=0; i<n; ++i) {
            if (c_ < 128 || c_ > 191) return false;
            u = (u<<6) | (c_ & 63);
            next();
        }
        return !(n==2 && u<2048) && !(n==3 && u<65536) &&
               (u<0xd800 || u>0xdfff) && u<=0x10ffff;
    }
    bool string(char* dst=nullptr, size_t cap=0, bool clip=false) {
        if (!take('"')) return false;
        size_t used=0;
        bool full=false;
        while (!take('"')) {
            unsigned u;
            if (!codepoint(u)) return false;
            if (!dst || full) continue;
            if (u<32 || (u>=127 && u<=159)) u=' ';
            unsigned n = u<128 ? 1 : u<2048 ? 2 : u<65536 ? 3 : 4;
            if (used+n >= cap) { full=true; continue; }
            for (unsigned i=n-1; i; --i) {
                dst[used+i]=static_cast<char>(128 | (u&63));
                u >>= 6;
            }
            dst[used]=static_cast<char>(u | (n==1 ? 0 : n==2 ? 192 : n==3 ? 224 : 240));
            used+=n;
        }
        if (dst) dst[full && !clip ? 0 : used]=0;
        return true;
    }
    bool digits() {
        if (c_<'0' || c_>'9') return false;
        do next(); while (c_>='0' && c_<='9');
        return true;
    }
    bool skip(unsigned depth=0) {
        if (depth>8) return false;
        if (c_=='"') return string();
        if (c_=='[' || c_=='{') {
            bool obj=c_=='{';
            int end=obj ? '}' : ']';
            next(); space();
            if (take(end)) return true;
            do {
                space();
                if (obj) {
                    if (!string()) return false;
                    space();
                    if (!take(':')) return false;
                    space();
                }
                if (!skip(depth+1)) return false;
                space();
            } while (take(','));
            return take(end);
        }
        if (c_=='n' || c_=='t' || c_=='f') {
            const char* word=c_=='n' ? "null" : c_=='t' ? "true" : "false";
            while (*word) if (!take(*word++)) return false;
            return true;
        }
        take('-');
        if (!take('0') && !digits()) return false;
        if (take('.') && !digits()) return false;
        if (take('e') || take('E')) {
            if (!take('+')) take('-');
            return digits();
        }
        return true;
    }
    static bool usable(const char* url) {
        unsigned n = !std::strncmp(url,"https://",8) ? 8 :
                     !std::strncmp(url,"http://",7) ? 7 : 0;
        return n && url[n] && url[n]!='/' && !std::strpbrk(url," \"\\");
    }
    bool station(Station& s) {
        if (!take('{')) return false;
        char resolved[sizeof(s.url)]{};
        do {
            space();
            char key[24];
            if (!string(key,sizeof(key))) return false;
            space();
            if (!take(':')) return false;
            space();
            bool ok;
            if (!std::strcmp(key,"hls")) {
                s.hls = c_=='1' || c_=='t';
                ok=skip();
            }
            else if (!std::strcmp(key,"bitrate") && c_>='0' && c_<='9') {
                unsigned rate=0;
                do {
                    if (rate<=65535) rate=rate*10+(c_-'0');
                    next();
                } while (c_>='0' && c_<='9');
                s.bitrate=rate<=65535 ? rate : 0;
                ok=true;
            }
            else if (c_!='"') ok=skip();
            else if (!std::strcmp(key,"tags")) {
                ok=string(s.genre,sizeof(s.genre),true);
                s.genre[std::strcspn(s.genre,",|")]=0;
            }
            else if (!std::strcmp(key,"favicon")) ok=string(s.icon,sizeof(s.icon));
            else if (!std::strcmp(key,"name")) ok=string(s.name,sizeof(s.name),true);
            else if (!std::strcmp(key,"countrycode")) ok=string(s.country,sizeof(s.country));
            else if (!std::strcmp(key,"codec")) ok=string(s.codec,sizeof(s.codec),true);
            else if (!std::strcmp(key,"url")) ok=string(s.url,sizeof(s.url));
            else if (!std::strcmp(key,"url_resolved")) ok=string(resolved,sizeof(resolved));
            else ok=skip();
            if (!ok) return false;
            space();
        } while (take(','));
        if (usable(resolved)) std::strcpy(s.url,resolved);
        else if (!usable(s.url)) s.url[0]=0;
        return take('}') && s.name[0];
    }
 public:
    explicit Json(Body& body) : body_(body), c_(body.get()) {}
    bool parse(Page& page, unsigned limit) {
        space();
        if (!take('[')) return false;
        space();
        if (c_!=']') {
            do {
                space();
                if (page.count>=limit || !station(page.rows[page.count])) return false;
                ++page.count;
                space();
            } while (take(','));
        }
        if (!take(']')) return false;
        space();
        return c_==-1;
    }
};

bool filterFor(const char* cmd, const char* arg, char (&out)[320]) {
    if (!std::strcmp(cmd,"RADIO:TOP?")) {
        std::strcpy(out,"order=clickcount&reverse=true");
        return !arg;
    }
    const char* key = !std::strcmp(cmd,"RADIO:SEARCH?") ? "name" :
                      !std::strcmp(cmd,"RADIO:COUNTRY?") ? "countrycode" :
                      !std::strcmp(cmd,"RADIO:TAG?") ? "tag" :
                      !std::strcmp(cmd,"RADIO:LANGUAGE?") ? "language" : nullptr;
    if (!key || !arg) return false;
    size_t n=std::strlen(arg);
    while (n && (arg[n-1]==' ' || arg[n-1]=='\t')) --n;
    if (*arg=='"') {
        if (n<2 || arg[n-1]!='"') return false;
        ++arg; n-=2;
    }
    if (!n || n>96) return false;
    const bool country=key[0]=='c';
    if (country && n!=2) return false;
    char* p=out+std::sprintf(out,"%s=",key);
    const char* hex="0123456789ABCDEF";
    bool nonspace=false;
    for (size_t i=0;i<n;++i) {
        unsigned char c=arg[i];
        if (c<32 || c==127 || c=='"') return false;
        nonspace |= c!=' ';
        bool alpha=(c>='a' && c<='z') || (c>='A' && c<='Z');
        if (country && !alpha) return false;
        if (alpha || (c>='0' && c<='9') || std::strchr("-._~",c))
            *p++=country ? std::toupper(c) : c;
        else { *p++='%'; *p++=hex[c>>4]; *p++=hex[c&15]; }
    }
    *p=0;
    return nonspace;
}
}  // namespace

const char* RadioBrowserClient::command(const char* cmd, const char* arg,
                                       char (&out)[1600], bool busy) {
    out[0]=0;
    if (!options_.limit || options_.limit>kMaxPage || !options_.connectMs ||
        !options_.readMs || options_.connectMs>60000 || options_.readMs>60000)
        return "Invalid API options";
    if (!std::strcmp(cmd,"RADIO:INFO?")) {
        if (!arg || *arg<'1' || *arg>'9') return "Invalid station index";
        char* end=nullptr;
        unsigned long i=std::strtoul(arg,&end,10);
        if (*end || i>page_.count) return "Invalid station index";
        const Station& s=page_.rows[i-1];
        std::snprintf(out,sizeof(out),"%lu | %s | %s | %s | %s",i,s.name,s.country,
                      s.codec,s.url[0] ? s.url : "URL unavailable");
        return nullptr;
    }
    bool next=!std::strcmp(cmd,"RADIO:NEXT?");
    bool prev=!std::strcmp(cmd,"RADIO:PREV?");
    char filter[320]{};
    uint32_t offset=options_.offset;
    if (next || prev) {
        if (arg || !filter_[0]) return "No valid page request";
        if (next && (page_.count<options_.limit || offset_>UINT32_MAX-options_.limit))
            return "No next page";
        if (prev && offset_==0) return "No previous page";
        offset=next ? offset_+options_.limit :
               offset_>=options_.limit ? offset_-options_.limit : 0;
        std::strcpy(filter,filter_);
    } else if (!filterFor(cmd,arg,filter)) return "Invalid RADIO command or argument";
    if (busy) return "Stop playback before search";

    Page candidate{};
    const char* err=fetch(filter,offset,options_.limit,candidate);
    if (err) return err;
    if (next && !candidate.count) return "No next page";
    commitPage(candidate,offset);
    std::strcpy(filter_,filter);
    size_t pos=std::snprintf(out,sizeof(out),"offset=%lu count=%u",
                             static_cast<unsigned long>(offset),page_.count);
    for (unsigned i=0;i<page_.count;++i) {
        const Station& s=page_.rows[i];
        pos+=std::snprintf(out+pos,sizeof(out)-pos,"; %u [%s] %s",i+1,s.country,s.name);
    }
    return nullptr;
}

void RadioBrowserClient::commitPage(const Page& candidate, uint32_t offset) {
    extra_.clear();
    page_=candidate;
    more_=candidate.count==options_.limit;
    ++revision_;
    offset_=offset;
}

const char* RadioBrowserClient::moveMenu(bool forward) {
    if (!revision_ || (forward && (loaded()!=kMenuSize || !more_ ||
        offset_>UINT32_MAX-kMenuSize))) return "No next page";
    if (!forward && !offset_) return "No previous page";
    uint32_t start=forward ? offset_+kMenuSize :
        (offset_>=kMenuSize ? offset_-kMenuSize : 0);
    Page candidate{};
    const char* err=fetch(filter_,start,options_.limit,candidate);
    if (err) return err;
    if (!candidate.count) return "No next page";
    commitPage(candidate,start);
    return nullptr;
}

const char* RadioBrowserClient::extend() {
    if (!more_ || loaded()>=kMenuSize || offset_>UINT32_MAX-loaded())
        return "No next page";
    const unsigned left=kMenuSize-loaded();
    const unsigned limit=left<options_.limit ? left : options_.limit;
    Page block{};
    const char* err=fetch(filter_,offset_+loaded(),limit,block);
    if (err) return err;
    if (block.count) extra_.reserve(kMenuSize-page_.count);
    for (unsigned i=0;i<block.count;++i) {
        const Station& s=block.rows[i];
        extra_.push_back({s.name,s.url,s.codec,s.country,s.genre,s.icon,s.hls,s.bitrate});
    }
    more_=block.count==limit;
    return nullptr;
}

const Station* RadioBrowserClient::at(unsigned index) const {
    if (index>=loaded()) return nullptr;
    if (index<page_.count) return &page_.rows[index];
    const Compact& s=extra_[index-page_.count];
    // Strings stammen ausschliesslich aus den gleich grossen Station-Feldern.
    std::strcpy(scratch_.name,s.name.c_str());
    std::strcpy(scratch_.url,s.url.c_str());
    std::strcpy(scratch_.codec,s.codec.c_str());
    std::strcpy(scratch_.country,s.country.c_str());
    std::strcpy(scratch_.genre,s.genre.c_str());
    std::strcpy(scratch_.icon,s.icon.c_str());
    scratch_.bitrate=s.bitrate;
    scratch_.hls=s.hls;
    return &scratch_;
}

const char* RadioBrowserClient::fetch(const char* filter, uint32_t offset,
                                     unsigned limit, Page& candidate) {
    const char* error=nullptr;
    for (unsigned attempt=0;attempt<2;++attempt) {
        const char* host=hosts[mirror_];
        char request[640];
        int n=std::snprintf(request,sizeof(request),
            "GET /json/stations/search?%s&hidebroken=true&limit=%u&offset=%lu HTTP/1.1\r\n"
            "Host: %s\r\nUser-Agent: LogitechRadio-ESP32/0.8.0\r\n"
            "Accept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
            filter,limit,static_cast<unsigned long>(offset),host);
        if (n<0 || size_t(n)>=sizeof(request)) return "Request too long";
        std::memset(&candidate,0,sizeof(candidate));
        error=io_.open(host,request,options_);
        if (!error) {
            Body body(io_);
            error=body.headers();
            if (!error && !Json(body).parse(candidate,limit))
                error="Invalid or incomplete API response";
        }
        io_.close();
        if (!error) break;
        mirror_^=1;
    }
    return error;
}
}  // namespace rb
