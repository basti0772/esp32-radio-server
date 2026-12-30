#pragma once
#include "WebAssets.h"
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <string>

namespace web {
inline std::string header(const std::string& req, const char* name) {
    const size_t n=std::strlen(name);
    size_t start=req.find('\n');
    while (start!=std::string::npos) {
        ++start;
        const size_t end=req.find('\n',start);
        if (end==std::string::npos || end<=start+1) break;
        if (end>start+n && req[start+n]==':' &&
            !strncasecmp(req.data()+start,name,n)) {
            size_t a=start+n+1, b=end;
            while (a<b && (req[a]==' ' || req[a]=='\t')) ++a;
            while (b>a && (req[b-1]=='\r' || req[b-1]==' ' || req[b-1]=='\t')) --b;
            return req.substr(a,b-a);
        }
        start=end;
    }
    return {};
}

inline bool gzipAccepted(const std::string& value) {
    bool wildcard=false;
    for (size_t i=0;i<value.size();) {
        const auto comma=value.find(',',i);
        const size_t end=comma==std::string::npos ? value.size() : comma;
        while (i<end && (value[i]==' ' || value[i]=='\t')) ++i;
        size_t j=i;
        while (j<end && value[j]!=';' && value[j]!=' ' && value[j]!='\t') ++j;
        const bool gzip=j-i==4 && !strncasecmp(value.data()+i,"gzip",4);
        const bool star=j-i==1 && value[i]=='*';
        while (j<end && (value[j]==' ' || value[j]=='\t')) ++j;
        bool accepted=j==end;
        if (!accepted && value[j]==';') {
            do ++j; while (j<end && (value[j]==' ' || value[j]=='\t'));
            if (end-j>=3 && !strncasecmp(value.data()+j,"q=",2)) {
                for (j+=2;j<end;++j)
                    if (value[j]>='1' && value[j]<='9') accepted=true;
            }
        }
        if (gzip) return accepted;
        if (star) wildcard=accepted;
        i=end+1;
    }
    return wildcard;
}

// Reuse the consumed request buffer for the response header. The payload
// stays in mapped flash. Advance only by the actual bytes sent.
struct Response {
    const uint8_t* data=nullptr;
    size_t length=0, head=0, offset=0;

    bool begin(const std::string& path, const std::string& req, char* buf, size_t cap) {
        const Asset* asset=nullptr;
        for (size_t i=0;i<count;++i)
            if (!std::strcmp(path=="/" ? "/index.html" : path.c_str(),assets[i].path))
                asset=&assets[i];
        if (!asset) return false;
        const bool ok=gzipAccepted(header(req,"Accept-Encoding"));
        const bool cached=ok && header(req,"If-None-Match")==asset->etag;
        const int n=std::snprintf(buf,cap,
            "HTTP/1.1 %s\r\nConnection: close\r\nCache-Control: no-cache\r\n"
            "Vary: Accept-Encoding\r\nContent-Length: %u\r\n"
            "X-Content-Type-Options: nosniff\r\n"
            "Content-Security-Policy: default-src 'self'; connect-src 'none'; "
            "frame-ancestors 'none'; base-uri 'none'; form-action 'none'\r\n"
            "%s%s%s%s%s\r\n",
            !ok ? "406 Not Acceptable" : cached ? "304 Not Modified" : "200 OK",
            ok ? unsigned(asset->size) : 0u,
            ok ? "Content-Encoding: gzip\r\nContent-Type: " : "",
            ok ? asset->mime : "", ok ? "\r\nETag: " : "",
            ok ? asset->etag : "", ok ? "\r\n" : "");
        if (n<=0 || size_t(n)>=cap) return false;
        data=asset->bytes;
        length=ok && !cached ? asset->size : 0;
        head=size_t(n);
        offset=0;
        return true;
    }
    size_t next(const char* buf, const uint8_t*& ptr) const {
        const bool headerPart=offset<head;
        const size_t left=(headerPart ? head : head+length)-offset;
        ptr=headerPart ? reinterpret_cast<const uint8_t*>(buf)+offset : data+(offset-head);
        return left>512 ? 512 : left;
    }
};
} // namespace web
