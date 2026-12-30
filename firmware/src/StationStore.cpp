#include "StationStore.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace stationstore {
namespace {

constexpr const char* kHeader = "ESP32RADIO-STATIONS v2";
constexpr const char* kHeaderV1 = "ESP32RADIO-STATIONS v1";

struct BuiltinStation {
    const char* id;
    const char* name;
    const char* url;
    char format;
    uint8_t bitrateKbps;
};

// Eingebauter Katalog (Etappe 3c): HTTP-MP3/AAC, direkt spielbar
// (D-018). Header-verifiziert 2026-12-12 (docs/TESTED_RADIO_STATIONS.md §8);
// Groove Salad MP3 ist 3b-hardwarebewaehrt. DLF/MDR folgen per HTTP-Redirect
// (host-getestete Redirect-Folge im PlaybackController).
constexpr BuiltinStation kBuiltins[] = {
    {"soma-groovesalad-mp3", "SomaFM Groove Salad",
     "http://ice1.somafm.com/groovesalad-128-mp3", 'm', 128},
    {"soma-groovesalad-aac", "SomaFM Groove Salad (AAC)",
     "http://ice1.somafm.com/groovesalad-128-aac", 'a', 128},
    {"soma-dronezone-mp3", "SomaFM Drone Zone",
     "http://ice1.somafm.com/dronezone-128-mp3", 'm', 128},
    {"soma-lush-mp3", "SomaFM Lush",
     "http://ice1.somafm.com/lush-128-mp3", 'm', 128},
    {"soma-secretagent-mp3", "SomaFM Secret Agent",
     "http://ice1.somafm.com/secretagent-128-mp3", 'm', 128},
    {"soma-fluid-mp3", "SomaFM Fluid",
     "http://ice1.somafm.com/fluid-128-mp3", 'm', 128},
    {"soma-u80s-mp3", "SomaFM U80s",
     "http://ice1.somafm.com/u80s-128-mp3", 'm', 128},
    {"soma-missioncontrol-mp3", "SomaFM Mission Control",
     "http://ice1.somafm.com/missioncontrol-128-mp3", 'm', 128},
    {"dlf-mp3", "Deutschlandfunk",
     "http://st01.dlf.de/dlf/01/128/mp3/stream.mp3", 'm', 128},
    {"mdr-jump-mp3", "MDR Jump",
     "http://mdr-284320-0.cast.mdr.de/mdr/284320/0/mp3/high/stream.mp3", 'm',
     128},
};

void copyField(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr || src[0] == '\0') {
        dst[0] = '\0';
        return;
    }
    size_t n = 0;
    while (src[n] != '\0' && n + 1 < cap) ++n;
    std::memcpy(dst, src, n);
    dst[n] = '\0';
}

// FNV-1a (32 Bit) als 8 Hexzeichen – deterministische Custom-ID aus der URL.
void fnvHex8(const char* text, char* out, size_t outCap) {
    uint32_t h = 2166136261u;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(
             text != nullptr ? text : "");
         *p != '\0'; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    std::snprintf(out, outCap, "%08lx", static_cast<unsigned long>(h));
}

bool validIdChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_';
}

bool parseUint8(const char* text, uint8_t& out) {
    if (text == nullptr || text[0] == '\0') return false;
    long v = 0;
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') return false;
        v = v * 10 + (*p - '0');
        if (v > 1024) return false;
    }
    out = static_cast<uint8_t>(v > 255 ? 255 : v);
    return true;
}

// Feld aus "key=value" zerlegen; false, wenn der Schluessel nicht passt.
bool splitKeyValue(const char* line, const char* key, const char*& value) {
    const size_t klen = std::strlen(key);
    if (std::strncmp(line, key, klen) != 0 || line[klen] != '=') return false;
    value = line + klen + 1;
    return true;
}

// Nächstes Feld in buf (bis '|' oder Ende); gibt Position hinter '|' oder
// nullptr zurueck.
const char* nextField(const char* p, char* buf, size_t cap) {
    size_t o = 0;
    while (*p != '\0' && *p != '|') {
        if (o + 1 < cap) buf[o++] = *p;
        ++p;
    }
    buf[o] = '\0';
    return *p == '|' ? p + 1 : nullptr;
}

}  // namespace

StationStore::StationStore() { resetToDefaults(); }

void StationStore::resetToDefaults() {
    count_ = 0;
    recentCount_ = 0;
    currentId_[0] = '\0';
    dirty_ = false;
    for (auto& entry : entries_) entry = StationEntry{};
    for (const BuiltinStation& b : kBuiltins) {
        if (count_ >= kMaxStations) break;
        StationEntry& e = entries_[count_++];
        copyField(e.id, sizeof(e.id), b.id);
        copyField(e.name, sizeof(e.name), b.name);
        e.url = b.url;
        e.format = b.format;
        e.bitrateKbps = b.bitrateKbps;
        e.favorite = false;
        e.custom = false;
        e.streamMode = streamresolver::StreamMode::kAuto;
        e.expectedContentType[0] = '\0';
        e.playlistKind = streamresolver::StreamKind::kUnknown;
        // Eingebaute (SomaFM/DLF/MDR) liefern ICY-Metadaten bzw.
        // Content-Type-Header; Erwartung ist nur ein Hinweis fuer den
        // Resolver, keine harte Bedingung (*plausibel* je Sender).
        e.metadataExpected = true;
        e.logoUrl.clear();
        e.lastStatus[0] = '\0';
    }
    if (count_ > 0) copyField(currentId_, sizeof(currentId_), entries_[0].id);
}

const StationEntry* StationStore::at(size_t index) const {
    return index < count_ ? &entries_[index] : nullptr;
}

int StationStore::indexOfId(const char* id) const {
    if (id == nullptr || id[0] == '\0') return -1;
    for (size_t i = 0; i < count_; ++i) {
        if (std::strcmp(entries_[i].id, id) == 0) return static_cast<int>(i);
    }
    return -1;
}

const StationEntry* StationStore::findById(const char* id) const {
    const int idx = indexOfId(id);
    return idx >= 0 ? &entries_[idx] : nullptr;
}

bool StationStore::isFavorite(const char* id) const {
    const StationEntry* e = findById(id);
    return e != nullptr && e->favorite;
}

void StationStore::setDirectoryInfo(const char* id, const std::string& info,
                                    uint16_t rate, const char* icon) {
    const int i=indexOfId(id);
    if (i<0 || info.size()>48 || info.find_first_of("|\r\n")!=std::string::npos) return;
    auto& e=entries_[i];
    e.directoryInfo=info;
    e.directoryRate=rate;
    if (icon && *icon && e.logoUrl.empty()) e.logoUrl=icon;
    dirty_=true;
}

bool StationStore::setFavorite(const char* id, bool favorite) {
    const int idx = indexOfId(id);
    if (idx < 0) return false;
    if (entries_[idx].favorite != favorite) {
        entries_[idx].favorite = favorite;
        dirty_ = true;
    }
    return true;
}

size_t StationStore::favoriteCount() const {
    size_t n = 0;
    for (size_t i = 0; i < count_; ++i) {
        if (entries_[i].favorite) ++n;
    }
    return n;
}

const StationEntry* StationStore::favoriteAt(size_t n) const {
    for (size_t i = 0; i < count_; ++i) {
        if (!entries_[i].favorite) continue;
        if (n == 0) return &entries_[i];
        --n;
    }
    return nullptr;
}

const StationEntry* StationStore::current() const {
    return findById(currentId_);
}

bool StationStore::setCurrent(const char* id) {
    if (indexOfId(id) < 0) return false;
    if (std::strcmp(currentId_, id) != 0) {
        copyField(currentId_, sizeof(currentId_), id);
        dirty_ = true;
    }
    return true;
}

bool StationStore::recordRecent(const char* id) {
    if (indexOfId(id) < 0) return false;
    // Vorhandenen Eintrag entfernen (Dedupe), dann vorne einfuegen.
    char kept[kMaxRecent][kMaxId] = {{0}};
    size_t keptCount = 0;
    for (size_t i = 0; i < recentCount_; ++i) {
        if (std::strcmp(recentIds_[i], id) == 0) continue;
        if (keptCount < kMaxRecent - 1) {
            copyField(kept[keptCount++], kMaxId, recentIds_[i]);
        }
    }
    std::memset(recentIds_, 0, sizeof(recentIds_));
    copyField(recentIds_[0], kMaxId, id);
    recentCount_ = 1;
    for (size_t i = 0; i < keptCount && recentCount_ < kMaxRecent; ++i) {
        copyField(recentIds_[recentCount_], kMaxId, kept[i]);
        ++recentCount_;
    }
    dirty_ = true;
    return true;
}

const StationEntry* StationStore::recentAt(size_t n) const {
    if (n >= recentCount_) return nullptr;
    return findById(recentIds_[n]);
}

bool StationStore::upsertCustom(const char* name, const char* url, char format,
                                uint8_t bitrateKbps, char* idOut,
                                size_t idOutCap) {
    if (url == nullptr) return false;
    streamurl::ParsedUrl parsed;
    if (!streamurl::parseStreamUrl(url, parsed)) return false;

    char hash[9] = {0};
    fnvHex8(url, hash, sizeof(hash));
    char id[kMaxId] = "custom-";
    std::strncat(id, hash, sizeof(id) - std::strlen(id) - 1);

    char fmt = format;
    if (fmt != 'm' && fmt != 'a') fmt = streamurl::inferFormatFromUrl(url, 'm');

    const int existing = indexOfId(id);
    StationEntry* e = nullptr;
    if (existing >= 0) {
        e = &entries_[existing];
        if (!e->custom || e->url != url) return false;  // ID collision
    } else {
        size_t customs = 0;
        for (size_t i = 0; i < count_; ++i) {
            if (entries_[i].custom) ++customs;
        }
        if (count_ >= kMaxStations || customs >= kMaxCustom) return false;
        e = &entries_[count_++];
        copyField(e->id, sizeof(e->id), id);
        e->favorite = false;
        e->custom = true;
    }
    // Namen fuer den Persistenz-Text bereinigen ('|' und Zeilenenden sind
    // Trenner und duerfen nicht vorkommen).
    char cleanName[kMaxName] = {0};
    if (name != nullptr) {
        size_t o = 0;
        for (size_t i = 0; name[i] != '\0' && o + 1 < kMaxName; ++i) {
            const char c = name[i];
            if (c == '|' || c == '\n' || c == '\r') continue;
            cleanName[o++] = c;
        }
    }
    if (cleanName[0] != '\0') {
        copyField(e->name, sizeof(e->name), cleanName);
    } else if (e->name[0] == '\0') {
        copyField(e->name, sizeof(e->name), parsed.host);
    }
    const bool changed = e->url != url ||
                         std::strcmp(e->id, id) != 0 || e->format != fmt ||
                         e->bitrateKbps != bitrateKbps;
    e->url = url;
    e->format = fmt;
    e->bitrateKbps = bitrateKbps;
    if (changed || existing < 0) dirty_ = true;
    if (idOut != nullptr && idOutCap > 0) {
        std::strncpy(idOut, e->id, idOutCap - 1);
        idOut[idOutCap - 1] = '\0';
    }
    return true;
}

// Feld fuer den Persistenz-Text bereinigen ('|' und Zeilenenden sind
// Trenner). src nullptr -> leer.
void cleanPersistField(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    size_t o = 0;
    if (src != nullptr) {
        for (size_t i = 0; src[i] != '\0' && o + 1 < cap; ++i) {
            const char c = src[i];
            if (c == '|' || c == '\n' || c == '\r') continue;
            dst[o++] = c;
        }
    }
    dst[o] = '\0';
}

bool StationStore::setStationStreamMode(const char* id,
                                        streamresolver::StreamMode mode) {
    const int idx = indexOfId(id);
    if (idx < 0) return false;
    if (entries_[idx].streamMode != mode) {
        entries_[idx].streamMode = mode;
        dirty_ = true;
    }
    return true;
}

bool StationStore::setStationStreamInfo(const char* id,
                                        streamresolver::StreamMode mode,
                                        const char* expectedContentType,
                                        streamresolver::StreamKind playlistKind,
                                        bool metadataExpected,
                                        const char* logoUrl) {
    const int idx = indexOfId(id);
    if (idx < 0) return false;
    StationEntry& e = entries_[idx];
    char ct[kMaxContentType] = {0};
    char logo[kMaxLogoUrl] = {0};
    cleanPersistField(ct, sizeof(ct), expectedContentType);
    cleanPersistField(logo, sizeof(logo), logoUrl);
    const bool changed = e.streamMode != mode ||
                         std::strcmp(e.expectedContentType, ct) != 0 ||
                         e.playlistKind != playlistKind ||
                         e.metadataExpected != metadataExpected ||
                         e.logoUrl != logo;
    e.streamMode = mode;
    copyField(e.expectedContentType, sizeof(e.expectedContentType), ct);
    e.playlistKind = playlistKind;
    e.metadataExpected = metadataExpected;
    e.logoUrl = logo;
    if (changed) dirty_ = true;
    return true;
}

void StationStore::setLastStatus(const char* id, const char* status) {
    const int idx = indexOfId(id);
    if (idx < 0) return;
    // Bewusst kein dirty_: dynamische Statuswechsel schreiben kein
    // Flash (3d.2). Nur der RAM-Stand fuer Web/SCPI wird fortgeschrieben.
    copyField(entries_[idx].lastStatus, sizeof(entries_[idx].lastStatus),
              status);
}

std::string StationStore::serialize() const {
    std::string out = kHeader;
    out += '\n';
    if (currentId_[0] != '\0') {
        out += "current=";
        out += currentId_;
        out += '\n';
    }
    for (size_t i = 0; i < count_; ++i) {
        if (entries_[i].favorite) {
            out += "fav=";
            out += entries_[i].id;
            out += '\n';
        }
    }
    // Etappe 3d.2: Stream-Eigenschaften fuer alle Sender mit
    // Nicht-Standardwerten (eigene Zeile -> alter Code liest die
    // custom-Zeilen darunter unveraendert; v1-Stand ohne diese Zeilen
    // gilt als AUTO-Default).
    for (size_t i = 0; i < count_; ++i) {
        const StationEntry& e = entries_[i];
        if (!e.directoryInfo.empty() || e.directoryRate) {
            out+="info="+std::string(e.id)+"|"+std::to_string(e.directoryRate)+"|"+e.directoryInfo+"\n";
        }
        const bool nonDefault =
            e.streamMode != streamresolver::StreamMode::kAuto ||
            e.expectedContentType[0] != '\0' ||
            e.playlistKind != streamresolver::StreamKind::kUnknown ||
            !e.logoUrl.empty() || (!e.custom && !e.metadataExpected);
        if (!nonDefault) continue;
        char tail[512];
        std::snprintf(tail, sizeof(tail), "|%s|%s|%d|%d|%s",
                      streamresolver::streamModeName(e.streamMode),
                      e.expectedContentType,
                      static_cast<int>(e.playlistKind),
                      e.metadataExpected ? 1 : 0, e.logoUrl.c_str());
        out += "stream=";
        out += e.id;
        out += tail;
        out += '\n';
    }
    for (size_t i = 0; i < count_; ++i) {
        const StationEntry& e = entries_[i];
        if (!e.custom) continue;
        char tail[16];
        std::snprintf(tail, sizeof(tail), "|%c|%u", e.format,
                      static_cast<unsigned>(e.bitrateKbps));
        out += "custom=";
        out += e.id;
        out += '|';
        out += e.name;
        out += '|';
        out += e.url;
        out += tail;
        out += '\n';
    }
    // MRU zuletzt (Reihenfolge wichtig: Beim Laden existieren die
    // benutzerdefinierten Sender dann bereits).
    if (recentCount_ > 0) {
        out += "rec=";
        for (size_t i = 0; i < recentCount_; ++i) {
            if (i > 0) out += ',';
            out += recentIds_[i];
        }
        out += '\n';
    }
    return out;
}

bool StationStore::deserialize(const char* text, size_t len) {
    resetToDefaults();
    if (text == nullptr) return false;
    const std::string body(text, len);
    // v1- und v2-Kopf akzeptieren: v1 = nur Basis-Felder (AUTO-
    // Defaults fuer 3d-Felder), v2 = zusaetzlich stream=-Zeilen.
    if (body.compare(0, std::strlen(kHeader), kHeader) != 0 &&
        body.compare(0, std::strlen(kHeaderV1), kHeaderV1) != 0) {
        return false;
    }

    // current=/fav=-Verweise koennen auf benutzerdefinierte Sender zeigen,
    // die erst spaeter in den Zeilen kommen: bis zum Ende sammeln und dann
    // anwenden.
    std::string pendingCurrent;
    std::string pendingFavs[kMaxStations];
    size_t pendingFavCount = 0;

    // Zwei Durchlaeufe ueber body: Pass 0 sammelt current/fav und legt
    // custom-Sender an (rec braucht sie), Pass 1 wendet stream=-Zeilen
    // direkt an. Bewusst ohne Pending-Zwischenspeicher: Ein Array mit
    // 24 Pending-Eintraegen (~9 KB) sprengte 2026-12-13 im Hardwaretest
    // den loopTask-Stack (Panic in deserialize beim NVS-Load, Host-
    // Tests sehen das nicht). body liegt bereits im RAM - der zweite
    // Durchlauf kostet nur Rechenzeit beim Boot.
    for (int pass = 0; pass < 2; ++pass) {
    size_t pos = 0;
    while (pos < body.size()) {
        const size_t eol = body.find('\n', pos);
        const size_t lineEnd = eol == std::string::npos ? body.size() : eol;
        std::string line = body.substr(pos, lineEnd - pos);
        pos = eol == std::string::npos ? body.size() : eol + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const char* value = nullptr;
        if (pass == 1) {
            // Nur stream=-Zeilen: Jetzt existieren alle Sender
            // (auch custom=), also direkt anwenden statt sammeln.
            if (splitKeyValue(line.c_str(),"info",value)) {
                char id[kMaxId]={}, rate[8]={};
                const char* p=nextField(value,id,sizeof(id));
                if (p) p=nextField(p,rate,sizeof(rate));
                if (p) setDirectoryInfo(id,p,static_cast<uint16_t>(std::atoi(rate)),nullptr);
            } else if (splitKeyValue(line.c_str(), "stream", value)) {
                // stream=<id>|<mode>|<ct>|<kindInt>|<meta01>|<logo>
                char id[kMaxId] = {0};
                char modeTok[16] = {0};
                char ct[kMaxContentType] = {0};
                char kindTok[8] = {0};
                char metaTok[8] = {0};
                char logo[kMaxLogoUrl] = {0};
                const char* p = nextField(value, id, sizeof(id));
                if (p != nullptr) p = nextField(p, modeTok, sizeof(modeTok));
                if (p != nullptr) p = nextField(p, ct, sizeof(ct));
                if (p != nullptr) p = nextField(p, kindTok, sizeof(kindTok));
                if (p != nullptr) p = nextField(p, metaTok, sizeof(metaTok));
                if (p != nullptr) nextField(p, logo, sizeof(logo));
                if (id[0] != '\0') {
                    streamresolver::StreamMode mode =
                        streamresolver::StreamMode::kAuto;
                    streamresolver::parseStreamMode(modeTok, mode);
                    long kindNum = 0;
                    if (kindTok[0] != '\0') kindNum = std::atol(kindTok);
                    streamresolver::StreamKind kind =
                        streamresolver::StreamKind::kUnknown;
                    if (kindNum >= 0 && kindNum <= 4) {
                        kind = static_cast<streamresolver::StreamKind>(kindNum);
                    }
                    setStationStreamInfo(id, mode,
                                         ct[0] != '\0' ? ct : nullptr, kind,
                                         metaTok[0] == '1',
                                         logo[0] != '\0' ? logo : nullptr);
                }
            }
            continue;
        }
        if (splitKeyValue(line.c_str(), "current", value)) {
            pendingCurrent = value;
        } else if (splitKeyValue(line.c_str(), "fav", value)) {
            if (pendingFavCount < kMaxStations) {
                pendingFavs[pendingFavCount++] = value;
            }
        } else if (splitKeyValue(line.c_str(), "rec", value)) {
            // Komma-Liste in MRU-Reihenfolge: Eintraege rueckwaerts als
            // "zuletzt gespielt" vormerken (recordRecent schiebt nach vorn).
            std::string ids[2 * kMaxRecent];
            size_t nIds = 0;
            const char* p = value;
            while (*p != '\0' && nIds < 2 * kMaxRecent) {
                char tok[kMaxId] = {0};
                size_t o = 0;
                while (*p != '\0' && *p != ',') {
                    if (o + 1 < kMaxId) tok[o++] = *p;
                    ++p;
                }
                tok[o] = '\0';
                if (*p == ',') ++p;
                if (tok[0] != '\0') ids[nIds++] = tok;
            }
            recentCount_ = 0;
            std::memset(recentIds_, 0, sizeof(recentIds_));
            for (size_t i = nIds; i-- > 0;) {
                if (indexOfId(ids[i].c_str()) >= 0) recordRecent(ids[i].c_str());
            }
        } else if (splitKeyValue(line.c_str(), "stream", value)) {
            // Pass 1 (s. o.) wendet stream=-Zeilen nach allen
            // custom=-Zeilen direkt an - in Pass 0 nichts tun.
        } else if (splitKeyValue(line.c_str(), "custom", value)) {
            char id[kMaxId] = {0};
            char name[kMaxName] = {0};
            char url[streamurl::kMaxUrl] = {0};
            char fmtTok[8] = {0};
            char brTok[8] = {0};
            const char* p = nextField(value, id, sizeof(id));
            if (p != nullptr) p = nextField(p, name, sizeof(name));
            if (p != nullptr) p = nextField(p, url, sizeof(url));
            if (p != nullptr) p = nextField(p, fmtTok, sizeof(fmtTok));
            if (p != nullptr) nextField(p, brTok, sizeof(brTok));
            bool idOk = id[0] != '\0';
            for (const char* q = id; idOk && *q != '\0'; ++q) {
                if (!validIdChar(*q)) idOk = false;
            }
            uint8_t br = 0;
            if (idOk && url[0] != '\0' && parseUint8(brTok, br)) {
                const char fmt = (fmtTok[0] == 'a') ? 'a' : 'm';
                char generated[kMaxId] = {0};
                if (upsertCustom(name, url, fmt, br, generated, sizeof(generated)) &&
                    std::strcmp(generated, id) == 0) {
                    // ID aus der URL abgeleitet – passt zur gespeicherten.
                }
            }
        }
        // Unbekannte Zeilen werden ignoriert (Vorwaertskompatibilitaet).
    }
    }  // for pass
    if (!pendingCurrent.empty()) setCurrent(pendingCurrent.c_str());
    for (size_t i = 0; i < pendingFavCount; ++i) {
        setFavorite(pendingFavs[i].c_str(), true);
    }
    dirty_ = false;  // frisch geladener Stand ist nicht "geaendert"
    return true;
}

}  // namespace stationstore
