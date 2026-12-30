#pragma once
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>
#include <psa/crypto.h>
#include "WifiProfile.h"

namespace api {
class Access {
    uint8_t digest[32]={};
    bool paired=false;

    static bool hash(const char* token,uint8_t* result) {
        size_t n=0;
        return psa_crypto_init()==PSA_SUCCESS &&
            psa_hash_compute(PSA_ALG_SHA_256,reinterpret_cast<const uint8_t*>(token),
                             64,result,32,&n)==PSA_SUCCESS && n==32;
    }
public:
    bool pages=false; // USB opt-in for this boot only
    void load() {
        Preferences prefs;
        paired=prefs.begin("radio-web",true) && prefs.getBytesLength("digest")==32 &&
               prefs.getBytes("digest",digest,32)==32;
    }
    bool valid(const std::string& value) const {
        if(!paired || value.size()!=71 || value.compare(0,7,"Bearer ")!=0) return false;
        uint8_t candidate[32];
        if(!hash(value.data()+7,candidate)) return false;
        volatile unsigned diff=0;
        for(unsigned i=0;i<32;++i) diff=diff | (candidate[i]^digest[i]);
        return diff==0;
    }
    bool usb(const char* line) {
        if(!strcmp(line,"WEB:PAGES ON") || !strcmp(line,"WEB:PAGES OFF")) {
            pages=!strcmp(line,"WEB:PAGES ON");
            Serial.println("OK");
            return true;
        }
        const bool pair=!strcmp(line,"WEB:PAIR");
        if(!pair && strcmp(line,"WEB:REVOKE")) return false;
        Preferences prefs;
        if(!prefs.begin("radio-web",false)) {
            Serial.println("ERROR");
            return true;
        }
        if(!pair) {
            const bool ok=prefs.clear();
            paired=pages=false;
            wificonfig::wipe(digest,sizeof digest);
            Serial.println(ok?"OK":"ERROR");
            return true;
        }
        if(WiFi.status()!=WL_CONNECTED) {
            Serial.println("ERROR");
            return true;
        }
        uint8_t randomBytes[32], next[32];
        char token[65];
        esp_fill_random(randomBytes,sizeof randomBytes);
        for(unsigned i=0;i<32;++i) snprintf(token+2*i,3,"%02x",unsigned(randomBytes[i]));
        if(hash(token,next) && prefs.putBytes("digest",next,32)==32) {
            memcpy(digest,next,32);
            paired=true;
            pages=false;
            Serial.println(token);
        } else Serial.println("ERROR");
        wificonfig::wipe(token,sizeof token);
        wificonfig::wipe(randomBytes,sizeof randomBytes);
        return true;
    }
};
inline Access access;
int dispatch(const std::string& line,std::string& reply);
}
