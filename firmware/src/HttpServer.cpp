#include "HttpServer.h"
#include "RadioPresets.h"
#include "FavoriteMenu.h"
#include <Preferences.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "CometdProtocol.h"
#include "Config.h"
#include "Logger.h"
#include "StreamUrl.h"
#include "WebPage.h"

namespace {

const char* reasonPhrase(int code) {
    switch (code) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 413: return "Payload Too Large";
        case 503: return "Service Unavailable";
        default: return "Status";
    }
}

// Headerende finden (\r\n\r\n, Fallback \n\n). Gibt Index des Endes
// (erste Position nach der Trennfolge) zurueck oder npos.
size_t findHeaderEnd(const char* buf, size_t len) {
    static const char kCrlf[] = "\r\n\r\n";
    if (len >= 4) {
        for (size_t i = 0; i + 4 <= len; ++i) {
            if (std::memcmp(buf + i, kCrlf, 4) == 0) return i + 4;
        }
    }
    if (len >= 2) {
        for (size_t i = 0; i + 2 <= len; ++i) {
            if (buf[i] == '\n' && buf[i + 1] == '\n') return i + 2;
        }
    }
    return std::string::npos;
}

// Content-Length aus dem Kopf lesen (case-insensitiv), -1 wenn unklar.
long findContentLength(const char* buf, size_t headerEnd) {
    static const char kName[] = "content-length:";
    const size_t nameLen = std::strlen(kName);
    if (headerEnd < nameLen) return -1;
    for (size_t i = 0; i + nameLen <= headerEnd; ++i) {
        bool match = true;
        for (size_t j = 0; j < nameLen; ++j) {
            if (std::tolower(static_cast<unsigned char>(buf[i + j])) !=
                kName[j]) {
                match = false;
                break;
            }
        }
        if (!match) continue;
        size_t pos = i + nameLen;
        while (pos < headerEnd && (buf[pos] == ' ' || buf[pos] == '\t')) ++pos;
        long value = 0;
        bool any = false;
        while (pos < headerEnd && buf[pos] >= '0' && buf[pos] <= '9') {
            value = value * 10 + (buf[pos] - '0');
            ++pos;
            any = true;
            if (value > 100000) return -2;  // unplausibel
        }
        return any ? value : -1;
    }
    return -1;
}

std::string firstTokenPair(const std::string& req, std::string& method,
                           std::string& path) {
    const size_t eol = req.find('\n');
    std::string line = eol == std::string::npos ? req : req.substr(0, eol);
    const size_t sp1 = line.find(' ');
    if (sp1 == std::string::npos) return "";
    const size_t sp2 = line.find(' ', sp1 + 1);
    method = line.substr(0, sp1);
    path = sp2 == std::string::npos ? line.substr(sp1 + 1)
                                     : line.substr(sp1 + 1, sp2 - sp1 - 1);
    return line;
}

// --- Etappe 3c: Menue-Hilfen (SlimBrowse ueber die Senderdatenbank) ---
// Listenarten: 0 = alle Sender, 1 = Favoriten, 2 = zuletzt gespielt.
size_t kindCount(const stationstore::StationStore& store, int kind) {
    if (kind == 1) return store.favoriteCount();
    if (kind == 2) return store.recentCount();
    return store.count();
}

const stationstore::StationEntry* entryAtKind(
    const stationstore::StationStore& store, int kind, size_t n) {
    if (kind == 1) return store.favoriteAt(n);
    if (kind == 2) return store.recentAt(n);
    return store.at(n);
}

bool parseTokenLong(const std::string& token, long& valueOut) {
    if (token.empty()) return false;
    long v = 0;
    for (char c : token) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
        if (v > 100000) return false;
    }
    valueOut = v;
    return true;
}

// "key:value"-Token suchen (SqueezePlay-Paramform), "" wenn fehlt.
std::string paramFromTokens(const std::vector<std::string>& tokens,
                            const char* key) {
    const std::string prefix = std::string(key) + ":";
    for (const std::string& t : tokens) {
        if (t.compare(0, prefix.size(), prefix) == 0) {
            return t.substr(prefix.size());
        }
    }
    return "";
}

// SlimBrowse-Liste fuer eine Listenart mit Offset/Count-Ausschnitt.
std::string stationListData(const stationstore::StationStore& store, int kind,
                            long offset, long count) {
    const char* menuParam = kind == 1 ? "favorites" : (kind == 2 ? "recent" : "radio");
    // Query-Name fuer die Basis-Aktionen wie LMS: Favoriten laeuft ueber
    // "favorites", alle anderen Listen ueber "radios".
    const char* query = kind == 1 ? "favorites" : "radios";
    const char* title = kind == 1 ? "Favoriten"
                                  : (kind == 2 ? "Zuletzt gespielt"
                                               : "Internetradio");
    const size_t total = kindCount(store, kind);
    std::string items;
    if (total == 0) {
        const char* emptyText = kind == 1 ? "Keine Favoriten"
                                          : "Noch keine Sender gespielt";
        // Platzhalter als reine Textzeile (LMS-Form itemNoAction).
        items = "{\"text\":" + cometd::quoted(emptyText) +
                ",\"style\":\"itemNoAction\",\"action\":\"none\"}";
        return cometd::buildSlimBrowseData(1, 0, title, "", "", items);
    }
    const size_t off = offset > 0 ? static_cast<size_t>(offset) : 0;
    size_t want = total;
    if (count > 0 && static_cast<size_t>(count) < want) {
        want = static_cast<size_t>(count);
    }
    for (size_t i = 0; i < want && off + i < total; ++i) {
        const stationstore::StationEntry* e = entryAtKind(store, kind, off + i);
        if (e == nullptr) continue;
        if (!items.empty()) items += ',';
        items += cometd::buildStationMenuItemJson(e->name, e->id, menuParam);
    }
    const uint32_t respOffset =
        static_cast<uint32_t>(off < total ? off : total);
    return cometd::buildSlimBrowseData(
        static_cast<uint32_t>(total), respOffset, title,
        cometd::buildStationListBaseActionsJson(query, menuParam),
        "{\"windowStyle\":\"text_list\"}", items);
}

// Hauptmenue-Eintraege (komma-getrennt, ohne Klammern) fuer die direkte
// menu-Antwort UND die menustatus-Pushes – exakt die LMS-Aufteilung
// (Hardwaretest 3c, *bestaetigt* aus SqueezePlay SlimMenusApplet.lua und
// Capture Versuch 4):
// - node "home": Favoriten (LMS: go favorites/items) + Zuletzt gespielt
//   sowie das Internetradio-Item id "radios" (vom Radio ignoriert und
//   lokal gezeigt, aber wie LMS mitgesendet).
// - node "radios": Listen-Eintraege fuer das lokale Internetradio-
//   Fenster (LMS-TuneIn-Form). Ohne diese Eintraege ist das lokale
//   Fenster leer ("nichts", 3c-Hardwaretest).
constexpr uint32_t kHomeMenuItemCount = 7;
std::string homeMenuItemsJson() {
    std::string items =
        cometd::buildHomeMenuItemJson("Internetradio", "radios", "radio");
    items += ',' + cometd::buildMenuItemJson("Favoriten", "favorites", "home",
                                             100, {"favorites", "items"},
                                             "favorites", "");
    items += ',' + cometd::buildMenuItemJson("Zuletzt gespielt", "recent",
                                             "home", 110, {"radios", "items"},
                                             "recent", "");
    items += ',' + cometd::buildMenuItemJson("Radio Browser", "opmlbrowser",
                                             "radios", 7, {"radios","items"},
                                             "rb", "");
    items += ',' + cometd::buildMenuItemJson("Alle Sender",
                                             "opmlallstations", "radios", 5,
                                             {"radios", "items"}, "radio",
                                             "{\"titleStyle\":\"album\"}");
    items += ',' + cometd::buildMenuItemJson("Favoriten", "opmlfavorites",
                                             "radios", 10,
                                             {"favorites", "items"},
                                             "favorites",
                                             "{\"titleStyle\":\"album\"}");
    items += ',' + cometd::buildMenuItemJson("Zuletzt gespielt",
                                             "opmlrecent", "radios", 20,
                                             {"radios", "items"}, "recent",
                                             "{\"titleStyle\":\"album\"}");
    return items;
}

std::string homeMenuData() {
    // LMS-Form fuer menu/direct:1 (Jive.pm menuQuery): nur
    // count/offset/item_loop (kein window/base/title).
    return cometd::buildDirectMenuData(kHomeMenuItemCount,
                                       homeMenuItemsJson());
}

// Browse-Fenster (offset/count) aus den request-Tokens lesen. Formen:
// [cmd,offset,count,...], [cmd,"items",offset,count,...] und
// [cmd,"playlist","play",...]. Die ersten beiden reinen Zahl-Tokens
// nach dem Kommando sind Offset/Count (key:value-Tokens zaehlen nicht).
void parseBrowseWindow(const std::vector<std::string>& tokens, long& offsetOut,
                       long& countOut) {
    offsetOut = 0;
    countOut = 0;
    int found = 0;
    for (size_t i = 1; i < tokens.size() && found < 2; ++i) {
        long v = 0;
        if (parseTokenLong(tokens[i], v)) {
            if (found == 0) {
                offsetOut = v;
            } else {
                countOut = v;
            }
            ++found;
        }
    }
}

}  // namespace

// Single HTTP loop. Keep snapshots off the ESP32 loop stack.
static presets::Slot saved[6];
static rb::Station presetRow;

void HttpServer::begin(uint16_t port) {
    Preferences prefs;
    if (prefs.begin("presets-v1",false)) {
        presetMask_=0;
        for (char key='1';key<='6';++key) {
            const char name[]={key,0};
            auto& slot=saved[key-'1'];
            if (prefs.isKey(name) && prefs.getBytes(name,&slot,sizeof(slot))==sizeof(slot) &&
                (slot.id[0] ? !slot.id[sizeof(slot.id)-1] : slot.restore(presetRow)))
                presetMask_ |= 1u<<(key-'1');
        }
        prefs.end();
    }
    server_.begin(port);
    LOGI("HTTP", "Server started (TCP %u)", port);
}

void HttpServer::closeClient(const char* reason) {
    if (hasClient_) {
        LOGD("HTTP", "client closed (%s)", reason != nullptr ? reason : "?");
        client_.stop();
        hasClient_ = false;
    }
    reqLen_ = 0;
}

void HttpServer::closeStreamClient(const char* reason, bool discardPending) {
    if (hasStream_) {
        LOGI("HTTP", "CometD streaming-Verbindung geschlossen (%s)",
             reason != nullptr ? reason : "?");
        streamClient_.stop();
        hasStream_ = false;
    }
    if (discardPending) pendingStreamEvents_.clear();
}

void HttpServer::clearSubscriptions() {
    resumePlayer_ = false;
    browseChannel_.clear();
    subServerStatus_ = false;
    subFirmwareStatus_ = false;
    subPlayerChannel_.clear();
    displayChannel_.clear();
    subPlayerIdRaw_.clear();
    playerPushKnown_ = false;
    playerPower_ = true;
    lastPushedPower_ = true;
    playerPaused_ = false;
    lastPushedPaused_ = false;
    lastPushedTitle_.clear();
    subStatusChannel_.clear();
    subStatusIdRaw_.clear();
    pendingStreamEvents_.clear();
}

bool HttpServer::requestComplete(size_t& headerEndOut,
                                 size_t& contentLengthOut) {
    headerEndOut = 0;
    contentLengthOut = 0;
    const size_t he = findHeaderEnd(reqBuf_, reqLen_);
    if (he == std::string::npos) return false;
    headerEndOut = he;
    const long cl = findContentLength(reqBuf_, he);
    if (cl < 0) {
        // Ohne/abwegige Laengenangabe: Kopf als fertig ansehen (GET-Fall).
        contentLengthOut = 0;
        return true;
    }
    contentLengthOut = static_cast<size_t>(cl);
    return reqLen_ >= he + contentLengthOut;
}

// Komplett schreiben: WiFiClient::write darf bei groesseren Bloecken
// (Menue-Antworten mit mehreren Sendern) nur einen Teil schreiben.
// Rueckgabe false, wenn die Verbindung nicht mehr schreibt.
static bool writeAllTo(WiFiClient& client, const uint8_t* data, size_t len) {
    size_t sent = 0;
    int guard = 0;
    while (sent < len && guard++ < 200) {
        const size_t n = client.write(data + sent, len - sent);
        if (n == 0) return false;
        sent += n;
    }
    return sent == len;
}

namespace {

// Chunked-Senke fuer die Statusseite: sammelt die Fragmente des
// WebPage-Builders in einem kleinen Stapelpuffer (512 Byte) und
// schreibt sie als HTTP-Chunks ins Socket. So braucht die Seite
// weder einen 16-KB-String im Heap (abort() bei fragmentiertem
// Heap, D-049) noch einen dauerhaft behaltenen Puffer (der den
// zusammenhaengenden DEFAULT-Block des TLS-Handshakes
// zerschneidet -> PSA -141, D-050).
class ChunkedPageSink final : public PageSink {
   public:
    explicit ChunkedPageSink(WiFiClient& client) : client_(client) {}
    void write(const char* data, size_t len) override {
        while (len > 0) {
            const size_t room = sizeof(buf_) - used_;
            const size_t n = len < room ? len : room;
            std::memcpy(buf_ + used_, data, n);
            used_ += n;
            data += n;
            len -= n;
            if (used_ == sizeof(buf_)) flush();
        }
    }
    void finish() { flush(); }

   private:
    void flush() {
        if (used_ == 0) return;
        char sizeLine[16];
        const int n = std::snprintf(sizeLine, sizeof(sizeLine), "%x\r\n",
                                    static_cast<unsigned>(used_));
        if (n > 0) {
            writeAllTo(client_, reinterpret_cast<const uint8_t*>(sizeLine),
                       static_cast<size_t>(n));
        }
        writeAllTo(client_, reinterpret_cast<const uint8_t*>(buf_), used_);
        writeAllTo(client_, reinterpret_cast<const uint8_t*>("\r\n"), 2);
        used_ = 0;
    }
    WiFiClient& client_;
    char buf_[512];
    size_t used_ = 0;
};

}  // namespace

void HttpServer::respond(int code, const char* contentType,
                         const std::string& body) {
    char header[256];
    const int hlen = std::snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\n"
        "Cache-Control: no-cache\r\nPragma: no-cache\r\nExpires: -1\r\n\r\n",
        code, reasonPhrase(code), contentType,
        static_cast<unsigned>(body.size()));
    if (hlen > 0) {
        writeAllTo(client_, reinterpret_cast<const uint8_t*>(header),
                   static_cast<size_t>(hlen));
    }
    if (!body.empty()) {
        writeAllTo(client_, reinterpret_cast<const uint8_t*>(body.data()),
                   body.size());
    }
    ++requestCount_;
}

void HttpServer::respondSimple(int code, const char* text) {
    respond(code, "text/plain", std::string(text != nullptr ? text : ""));
}

void HttpServer::writeChunkData(WiFiClient& client, const char* data,
                                size_t len) {
    // Null-Laenge wuerde als finaler "0"-Chunk den Stream beenden;
    // Aufrufer geben nur echte Datenbloecke weiter.
    if (len == 0) return;
    char sizeLine[16];
    const int n = std::snprintf(sizeLine, sizeof(sizeLine), "%x\r\n",
                                static_cast<unsigned>(len));
    if (n > 0) {
        writeAllTo(client, reinterpret_cast<const uint8_t*>(sizeLine),
                   static_cast<size_t>(n));
    }
    writeAllTo(client, reinterpret_cast<const uint8_t*>(data), len);
    writeAllTo(client, reinterpret_cast<const uint8_t*>("\r\n"), 2);
}

void HttpServer::respondWebPage(const WebStatus& status) {
    // Chunked-Antwort: Die Seite wird fragmentweise erzeugt und
    // sofort geschrieben (s. ChunkedPageSink oben); Laenge vorher
    // unbekannt, Verbindung bleibt fuer Keep-Alive offen.
    static const char kHeader[] =
        "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
        "Transfer-Encoding: chunked\r\nCache-Control: no-cache\r\n"
        "Pragma: no-cache\r\nExpires: -1\r\n\r\n";
    writeAllTo(client_, reinterpret_cast<const uint8_t*>(kHeader),
               sizeof(kHeader) - 1);
    {
        ChunkedPageSink sink(client_);
        buildWebPageTo(status, sink);
        sink.finish();
    }
    // Nach den Daten-Chunks (je mit abschliessendem CRLF) folgt der
    // finale 0-Chunk.
    writeAllTo(client_, reinterpret_cast<const uint8_t*>("0\r\n\r\n"), 5);
    ++requestCount_;
}

std::string HttpServer::generateClientId() {
    // 8 Hexzeichen wie im LMS-Response-Kanal (/([0-9a-f]{8})/).
    ++handshakeCounter_;
    uint32_t v = millis() ^ (handshakeCounter_ * 2654435761u);
    if (session_ != nullptr && session_->helo().parsed) {
        const uint8_t* mac = session_->helo().mac;
        v ^= (static_cast<uint32_t>(mac[4]) << 8) | mac[5];
    }
    char buf[9];
    std::snprintf(buf, sizeof(buf), "%08lx",
                  static_cast<unsigned long>(v & 0xFFFFFFFFu));
    clientId_ = buf;
    return clientId_;
}

std::string HttpServer::playerEntryJson() {
    // Erst ab initialized() (HELO + SETD) ist die MAC gueltig. Vorher
    // (nur TCP offen) stünde hier 00:00:00:00:00:00 – ein fremder
    // "Player", auf den das Radio mit Reconnect reagiert (Hardwaretest 3a).
    if (session_ == nullptr || !session_->initialized()) return "";
    char macStr[18];
    formatMac(session_->helo().mac, macStr);
    const HeloInfo& h = session_->helo();
    std::string out = "{\"playerid\":\"";
    out += macStr;
    const bool isPlaying = slim_ != nullptr && slim_->playback().playing();
    out += "\",\"power\":1,\"isplaying\":";
    out += isPlaying ? "1" : "0";
    out += ",\"model\":\"";
    out += (h.model[0] != '\0' ? h.model : "baby");
    out += "\",\"modelname\":\"Squeezebox Radio\",\"name\":";
    out += cometd::quoted(session_->effectiveName());
    out += ",\"firmware\":\"";
    out += (h.firmware[0] != '\0' ? h.firmware : "7.7.3-r16676");
    out += "\",\"connected\":1}";
    return out;
}

std::string HttpServer::serverStatusData() {
    const uint32_t count =
        (session_ != nullptr && session_->initialized()) ? 1 : 0;
    return cometd::buildServerStatusData(count, playerEntryJson());
}

std::string HttpServer::currentPlayerTitle() {
    if (slim_ == nullptr) return "";
    const PlaybackController& pb = slim_->playback();
    // 3d.3: StreamTitle, sonst icy-name, sonst Sendername (Fallback).
    return pb.displayTitle();
}

double HttpServer::nextPlaylistTimestamp() {
    double now = static_cast<double>(millis()) / 1000.0;
    if (now <= playlistTs_) now = playlistTs_ + 0.001;
    playlistTs_ = now;
    return playlistTs_;
}

std::string HttpServer::currentPlayerStatusData(bool forcePlaying) {
    const bool conn = session_ != nullptr && session_->initialized();
    const uint8_t vol = session_ != nullptr ? session_->volume() : 25;
    // "play" schon ab START_SENT (active), nicht erst ab RESP/cont:
    // LMS meldet die Wiedergabe synchron mit der Playlist-Aktion, und
    // SqueezePlay oeffnet Now Playing nur, wenn playlist_tracks>0
    // innerhalb von 1 s nach der Antwort eintrifft (Hardwaretest 3c:
    // RESP-Warten verlor dieses Rennen).
    const bool playing =
        playerPower_ &&
        (forcePlaying || (slim_ != nullptr && slim_->playback().active()));
    // Laeuft etwas (auch per Web/SCPI gestartet), ist die Pause vorbei.
    if (playing) playerPaused_ = false;
    // waitingToPlay: Play abgesetzt, RESP/cont noch ausstehend (LMS
    // sendet das Feld beim Play; Player.lua Bug-15814-Flag).
    const bool waiting =
        playerPower_ && slim_ != nullptr &&
        slim_->playback().active() && !slim_->playback().playing();
    // playlist_timestamp bei Sender-/Playwechsel erneuern (s. Member).
    const char* stationName =
        slim_ != nullptr ? slim_->playback().station().name : "";
    const std::string title = currentPlayerTitle();
    if (stationName != tsStationName_ || playing != tsPlaying_ || title != tsTitle_) {
        tsTitle_ = title;
        tsStationName_ = stationName;
        tsPlaying_ = playing;
        nextPlaylistTimestamp();
    }
    char tsBuf[32] = {0};
    std::snprintf(tsBuf, sizeof(tsBuf), "%.5f", playlistTs_);
    const std::string playerName =
        session_ != nullptr ? session_->effectiveName() : "";
    auto data = cometd::buildPlayerStatusData(conn, vol, playing,
                                         title, playing,
                                         playerName, playerPower_, tsBuf,
                                         waiting || forcePlaying, stationName,
                                         playerPaused_ && playerPower_);
    presets::appendStatus(data,presetMask_);
    return data;
}

std::string HttpServer::dataForSlimCommand(const std::string& elementBody, bool defer) {
    const std::string command = cometd::extractSlimCommand(elementBody);
    stationstore::StationStore* store =
        slim_ != nullptr ? slim_->stationStore() : nullptr;

    if (command == "serverstatus") {
        return serverStatusData();
    }
    if (command == "firmwareupgrade") {
        return cometd::buildFirmwareStatusData();
    }
    if (command == "status") {
        return currentPlayerStatusData(false);
    }

    // Etappe 3c: Menues, Senderauswahl, Play/Stop und Lautstaerke vom
    // Radio – alles ueber denselben Pfad wie Web/SCPI (SlimProtoServer).
    std::vector<std::string> tokens;
    cometd::extractSlimTokens(elementBody, tokens);
    std::string menuParam = cometd::extractSlimParam(elementBody, "menu");
    if (menuParam.empty()) menuParam = paramFromTokens(tokens, "menu");
    std::string itemId = cometd::extractSlimParam(elementBody, "item_id");
    if (itemId.empty()) itemId = paramFromTokens(tokens, "item_id");
    if (command=="radio_favorite") {
        if (!store || !slim_->radioPeer(remoteIp_) || tokens.size()<2 ||
            cometd::extractChannel(elementBody)!="/slim/request") return "{}";
        return favorites::handle(*store,browser_,itemId,tokens[1],saveStations_);
    }
    const bool recall = command=="button";
    if (tokens.size()>1 && (recall ||
        (command=="jivefavorites" && tokens[1]=="set_preset"))) {
        if (!store || !slim_->radioPeer(remoteIp_) ||
            cometd::extractChannel(elementBody)!="/slim/request") return "{}";
        const char key=presets::keyOf(recall ? tokens[1] : paramFromTokens(tokens,"key"),recall);
        if (!key) return "{}";
        auto& slot=saved[key-'1'];
        const unsigned bit=1u<<(key-'1');
        if (recall) {
            const bool started=(presetMask_ & bit) && (slot.id[0]
                ? slim_->selectStation(slot.id)
                : slot.restore(presetRow) && slim_->playBrowserStation(presetRow));
            if (started) {
                playerPower_=true;
                playerPaused_=false;
            }
            LOGI("PRESET","Taste %c Start=%d",key,started);
            return currentPlayerStatusData(started);
        }
        presets::Slot next{};
        bool ok=false;
        const stationstore::StationEntry* local=nullptr;
        if (!itemId.empty()) {
            if (itemId.compare(0,3,"rb-")==0) {
                const auto* row=browser_ ? rb::byId(*browser_,itemId) : nullptr;
                if (row) ok=next.online(row->name,row->url,rb::formatOf(*row));
            } else local=store->findById(itemId.c_str());
        } else if (paramFromTokens(tokens,"playlist_index")=="0" &&
                   (slim_->playback().active() || playerPaused_)) {
            const auto& current=slim_->playback().station();
            if (slim_->browserStation())
                ok=next.online(current.name,current.url,current.format);
            else if (store->current() && store->current()->url==current.url)
                local=store->current();
        }
        if (local) {
            std::strcpy(next.id,local->id);
            ok=true;
        }
        if (ok && (!(presetMask_ & bit) || std::memcmp(&next,&slot,sizeof(slot)))) {
            Preferences prefs;
            const char name[]={key,0};
            ok=prefs.begin("presets-v1",false) &&
               prefs.putBytes(name,&next,sizeof(next))==sizeof(next);
            prefs.end();
            if (ok) {
                slot=next;
                presetMask_ |= bit;
            }
        }
        LOGI("PRESET","Taste %c gespeichert=%d",key,ok);
        playerPushKnown_=false;
        if (hasStream_ && !displayChannel_.empty()) {
            const std::string popup=std::string("{\"type\":\"showbriefly\",\"display\":{\"type\":\"popupplay\",\"duration\":2000,\"text\":[\"Taste ")+key+
                (ok ? " gespeichert" : " nicht gespeichert")+"\",\"\"]}}";
            pendingStreamEvents_.push_back(cometd::buildSlimDataEvent(displayChannel_,displayId_,popup));
        }
        return "{}";
    }
    long offset = 0;
    long count = 0;
    if (command == "menu" || command == "radios" || command == "favorites") {
        parseBrowseWindow(tokens, offset, count);
    }
    const int kind = menuParam == "favorites" ? 1
                     : (menuParam == "recent" ? 2 : 0);
    const bool browserList = browser_ && slim_ &&
        (menuParam == "rb" || menuParam.compare(0,3,"rb.") == 0);

    auto browserData = [&]() {
        browseChannel_.clear();
        std::string search;
        if (menuParam=="rb.search") {
            search=paramFromTokens(tokens,"search");
            if (search.empty()) search=cometd::extractSlimParam(elementBody,"search");
        }
        auto data=rb::browse(*browser_,menuParam,offset,count,
                             slim_->playback().active(),defer,search);
        browseOffset_=offset;
        browseCount_=count;
        browseRevision_=browser_->revision();
        LOGI("HTTP","Radio Browser offset=%ld count=%ld geladen=%u",offset,count,browser_->loaded());
        return data;
    };
    if (command == "menu") {
        if (browserList) return browserData();
        if (store == nullptr) return cometd::buildMenuData();
        if (!menuParam.empty()) {
            LOGI("HTTP", "Slim 'menu' menu='%s' -> Senderliste", menuParam.c_str());
            return stationListData(*store, kind, offset, count);
        }
        LOGI("HTTP", "Slim 'menu' -> Hauptmenue (Internetradio/Favoriten/Recent)");
        return homeMenuData();
    }
    if (command == "menustatus") {
        // LMS-Form (Capture Versuch 4): data ist das Array
        // ["menustatus", [items], "add", playerId]. Spieler-ID ist die
        // MAC des Radios (oder "all"); SqueezePlay verwirft Pushes mit
        // fremder/fehlender ID und haelt die Hauptmenue-Eintraege sonst
        // fuer nicht geladen (Hardwaretest 3c: Stub {} wirkte so).
        if (store == nullptr) return cometd::buildEmptyData();
        std::string playerId = "all";
        if (session_ != nullptr && session_->initialized()) {
            char macStr[18];
            formatMac(session_->helo().mac, macStr);
            playerId = macStr;
        }
        LOGI("HTTP", "Slim 'menustatus' -> Array-Push (add, %u Eintraege)",
             static_cast<unsigned>(kHomeMenuItemCount));
        return cometd::buildMenuStatusData(homeMenuItemsJson(), playerId);
    }
    if (command == "radios" || command == "favorites") {
        bool wantsPlay = false;
        bool wantsAddOrInsert = false;
        for (size_t i = 1; i < tokens.size(); ++i) {
            if (tokens[i] == "play") wantsPlay = true;
            if (tokens[i] == "add" || tokens[i] == "insert") {
                wantsAddOrInsert = true;
            }
        }
        const int listKind = command == "favorites" ? 1 : kind;
        if (wantsPlay) {
            if (store == nullptr || slim_ == nullptr || itemId.empty()) {
                LOGW("HTTP",
                     "Slim '%s playlist play' ohne item_id (Antwort leer)",
                     command.c_str());
                return cometd::buildEmptyData();
            }
            LOGI("HTTP", "Slim '%s playlist play' item_id='%s'",
                 command.c_str(), itemId.c_str());
            const bool online = itemId.compare(0,3,"rb-") == 0;
            const rb::Station* row = online && browser_
                ? rb::byId(*browser_,itemId) : nullptr;
            if (online && !row) return currentPlayerStatusData(false);
            const bool started = row ? slim_->playBrowserStation(*row)
                                     : slim_->selectStation(itemId.c_str());
            if (started) {
                playerPower_ = true;
                playerPaused_ = false;
            }
            // Wie LMS sofort den neuen Status melden; der Start laeuft
            // asynchron (RESP/cont) und wird per Playerstatus-Push
            // bestaetigt. started=false -> ehrlicher Stop-Status.
            return currentPlayerStatusData(started);
        }
        if (wantsAddOrInsert) {
            // Wiedergabeliste (add/insert) hat der ESP32-Server in 3c
            // nicht: kein Start, aktuelle Statusantwort zurueckgeben.
            LOGW("HTTP", "Slim '%s playlist add/insert' -> Stub (keine "
                         "Wiedergabeliste in 3c), Statusantwort",
                 command.c_str());
            return dataForSlimCommand("{\"request\":[[\"status\"]]}");
        }
        if (store == nullptr) return cometd::buildMenuData();
        if (browserList) return browserData();
        LOGI("HTTP", "Slim '%s' menu='%s' -> Liste", command.c_str(),
             menuParam.c_str());
        return stationListData(*store, listKind, offset, count);
    }
    if (command == "play" || command == "stop" || command == "pause" ||
        command == "mode" || command == "power") {
        if (slim_ == nullptr) return cometd::buildEmptyData();
        // Transportformen aus SqueezePlay Player.lua (*bestaetigt*):
        // ['pause','1'/'0'], ['mode','play'/'stop'], ['power','0'/'1'].
        const std::string arg =
            tokens.size() > 1 ? tokens[1] : std::string();
        if (command == "power") {
            const bool on = arg != "0";
            playerPower_ = on;
            LOGI("HTTP", "Slim 'power' vom Radio -> %s", on ? "an" : "aus");
            if (!on) {
                playerPaused_ = false;
                slim_->stopPlayback();
            }
            return currentPlayerStatusData(false);
        }
        if (command == "play" || (command == "mode" && arg != "stop") ||
            (command == "pause" && arg == "0")) {
            LOGI("HTTP", "Slim '%s' vom Radio -> Play (aktueller Sender)",
                 command.c_str());
            playerPower_ = true;
            playerPaused_ = false;
            slim_->play();
        } else {
            // Pause (*plausibel*, Player.lua ['pause','1']/['mode','stop']):
            // Ein Live-Stream kann nicht gepuffert pausieren, darum
            // Stream stoppen, aber die Playlist behalten (mode "pause"
            // im Playerstatus). Play startet dann denselben Sender
            // neu, ohne dass er im Menue erneut gewaehlt werden muss
            // (3c-Hardwaretest: Pause zeigte "Nichts", Play tot).
            LOGI("HTTP", "Slim '%s' vom Radio -> Pause (Playlist bleibt)",
                 command.c_str());
            playerPaused_ = true;
            slim_->stopPlayback();
        }
        return currentPlayerStatusData(false);
    }
    if (command == "mixer") {
        // Gemessen: ["mixer","volume",36] (Setzen vom Radio-Drehknopf).
        long volume = -1;
        for (size_t i = 1; i + 1 < tokens.size(); ++i) {
            if (tokens[i] == "volume") parseTokenLong(tokens[i + 1], volume);
        }
        if (volume < 0) {
            const std::string p =
                cometd::extractSlimParam(elementBody, "volume");
            long v = 0;
            if (parseTokenLong(p, v)) volume = v;
        }
        const uint8_t current =
            session_ != nullptr ? session_->volume() : 0;
        uint8_t effective = current;
        if (volume >= 0 && slim_ != nullptr) {
            effective = static_cast<uint8_t>(volume > 100 ? 100 : volume);
            slim_->setVolume(effective);
            LOGI("HTTP", "Slim 'mixer volume' -> %u (audg)", effective);
        }
        // LMS-Antwortform: addResult("_volume", ...) (Queries.pm).
        return "{\"_volume\":" + std::to_string(static_cast<unsigned>(effective)) + "}";
    }
    if (command == "date" || command == "displaystatus") {
        LOGD("HTTP", "Slim '%s' subscribe – Stub-Antwort {}", command.c_str());
        return cometd::buildEmptyData();
    }
    LOGW("HTTP",
         "Slim-Kommando '%s' NICHT IMPLEMENTIERT (leere Antwort)",
         command.c_str());
    return cometd::buildEmptyData();
}

HttpServer::CometdOutcome HttpServer::handleCometd(const std::string& body) {
    // Diagnose (nur lokales Serien-Log, in Doku redigiert): zeigt die
    // exakte Radio-Nachricht (Handshake/Connect-Batch/Subscribe).
    // Laengenbegrenzung per %.256s statt substr(): substr alloziert
    // einen String und abortierte bei fragmentiertem Heap
    // (H10-Hardwarebefund 2026-12-15, Backtrace hierher).
    LOGD("HTTP", "CometD body length=%u", static_cast<unsigned>(body.size()));

    // Das Radio sendet mehrere Bayeux-Objekte als Array-Batch in einem
    // POST (connect+subscribe bzw. 2x slim/subscribe, Versuch 3). Die
    // Objekte an oberster Ebene trennen (Strings/Escapes beruecksichtigt)
    // und jedes einzeln beantworten – wie LMS, das pro Objekt ein Event
    // in die Antwortliste schreibt.
    std::vector<std::string> elements;
    {
        int depth = 0;
        bool inString = false;
        bool escaped = false;
        size_t start = std::string::npos;
        for (size_t i = 0; i < body.size(); ++i) {
            const char c = body[i];
            if (inString) {
                if (escaped) {
                    escaped = false;
                } else if (c == '\\') {
                    escaped = true;
                } else if (c == '"') {
                    inString = false;
                }
                continue;
            }
            if (c == '"') {
                inString = true;
            } else if (c == '{') {
                if (depth == 0) start = i;
                ++depth;
            } else if (c == '}') {
                if (depth > 0) --depth;
                if (depth == 0 && start != std::string::npos) {
                    elements.push_back(body.substr(start, i - start + 1));
                    start = std::string::npos;
                }
            }
        }
    }
    if (elements.empty()) elements.push_back(body);

    CometdOutcome outcome;
    std::string events;
    for (const std::string& el : elements) {
        const std::string channel = cometd::extractChannel(el);
        std::string clientId = cometd::extractClientId(el);
        if (clientId.empty()) clientId = clientId_;
        const std::string idRaw = cometd::extractJsonIdRaw(el);

        std::string event;
        if (channel == "/meta/handshake") {
            if (clientId.empty()) clientId = generateClientId();
            clientId_ = clientId;
            // Neue CometD-Sitzung ersetzt eine alte Streaming-Sitzung.
            closeStreamClient("neuer Handshake");
            clearSubscriptions();
            LOGI("HTTP", "CometD handshake -> clientId %s", clientId.c_str());
            event = cometd::buildHandshakeResponse(clientId, idRaw);
        } else if (channel == "/meta/connect" ||
                   channel == "/meta/reconnect") {
            LOGD("HTTP", "CometD %s (id=%s)", channel.c_str(), idRaw.c_str());
            // Radio nutzt streaming (Versuch 3): LMS antwortet dann mit
            // advice.interval=5000 (RETRY_DELAY) und haelt die Verbindung
            // als chunked Streaming offen (Push-Kanal). processRequest
            // uebernimmt diese Verbindung in den Streaming-Slot.
            const bool streaming =
                el.find("connectionType") != std::string::npos &&
                el.find("streaming") != std::string::npos;
            if (streaming) outcome.streamingConnect = true;
            if (streaming && channel == "/meta/reconnect" &&
                !clientId.empty() && !subServerStatus_) {
                // Sitzung aus einem frueheren ESP-Boot fortsetzen
                // (Hardwaretest 3a): Das Radio reconnectet mit alter
                // clientId, ohne erneut /slim/subscribe zu senden.
                // clientId uebernehmen und das serverstatus-Abo
                // synthetisieren; processRequest pusht dann sofort den
                // aktuellen serverstatus (wie LMS bei bestehendem Abo).
                clientId_ = clientId;
                subServerStatus_ = true;
                resumePlayer_ = subPlayerChannel_.empty();
                subStatusChannel_ = "/" + clientId + "/slim/serverstatus";
                subStatusIdRaw_ = "1";
                lastStatusPushMs_ = millis();
                LOGI("HTTP",
                     "CometD /meta/reconnect ohne Sitzung -> clientId "
                     "uebernommen, serverstatus-Abo synthetisiert");
                event = cometd::buildMetaConnectResponse(
                    channel, clientId, idRaw, 5000);
            } else {
                event = cometd::buildMetaConnectResponse(
                    channel, clientId, idRaw, streaming ? 5000 : 0);
            }
        } else if (channel == "/meta/subscribe" ||
                   channel == "/meta/unsubscribe") {
            const std::string sub = cometd::extractSubscription(el);
            LOGD("HTTP", "CometD %s subscription='%s'", channel.c_str(),
                 sub.c_str());
            event = cometd::buildMetaSubscribeResponse(channel, clientId,
                                                       idRaw, sub);
        } else if (channel == "/meta/disconnect") {
            event = cometd::buildMetaSubscribeResponse(channel, clientId,
                                                       idRaw, "");
            clientId_.clear();
            clearSubscriptions();
            closeStreamClient("meta/disconnect vom Radio");
        } else if (channel == "/slim/subscribe" ||
                   channel == "/slim/request") {
            const std::string response = cometd::extractResponseChannel(el);
            const std::string command = cometd::extractSlimCommand(el);
            LOGI("HTTP", "CometD %s command='%s'", channel.c_str(),
                 command.c_str());
            const bool defer=hasStream_ && !response.empty();
            const std::string data = dataForSlimCommand(el,defer);
            event = cometd::buildSlimAckResponse(channel, clientId, idRaw);
            if (defer && data.empty()) {
                browseChannel_=response;
                browseId_=idRaw;
            } else if (!response.empty()) {
                const std::string dataEvent =
                    cometd::buildSlimDataEvent(response, idRaw, data);
                if (command == "serverstatus") {
                    subServerStatus_ = true;
                    subStatusChannel_ = response;
                    subStatusIdRaw_ = idRaw;
                    lastStatusPushMs_ = millis();
                } else if (command=="displaystatus" && channel=="/slim/subscribe") {
                    displayChannel_=response;
                    displayId_=idRaw;
                } else if (command == "firmwareupgrade") {
                    subFirmwareStatus_ = true;
                } else if (cometd::isPlayerStatusSubscription(channel,
                                                             command,
                                                             response)) {
                    // Etappe 3c: playerstatus-Kanal merken; pollPushes
                    // meldet Play-/Volumenwechsel hierher. Nur das
                    // Subscribe setzt den Kanal (D-034): Ein begleitendes
                    // ["status"]-Request auf /slim/request im selben
                    // Batch hat ihn frueher mit /slim/request
                    // ueberschrieben – die Pushes erreichten das
                    // Player-Objekt nie (leere Wiedergabeliste am Radio).
                    subPlayerChannel_ = response;
                    resumePlayer_ = false;
                    subPlayerIdRaw_ = idRaw;
                    lastPlaying_ =
                        slim_ != nullptr && slim_->playback().active();
                    lastPushedVolume_ =
                        session_ != nullptr ? session_->volume() : 0;
                    lastPushedPower_ = playerPower_;
                    lastPushedPaused_ = playerPaused_ && playerPower_;
                    lastPushedTitle_ = currentPlayerTitle();
                    lastPushedStation_ = slim_ ? slim_->playback().station().name : "";
                    lastPushedWaiting_ = lastPlaying_ && !slim_->playback().playing();
                    playerPushKnown_ = true;
                }
                if (hasStream_ || outcome.streamingConnect) {
                    // Wie LMS (Versuch 3): Die Daten kommen als Push auf
                    // der Streaming-Verbindung, die POST-Antwort enthaelt
                    // nur die Bestaetigung.
                    pendingStreamEvents_.push_back(dataEvent);
                } else {
                    // Fallback ohne Streaming-Slot: Daten in der Antwort.
                    event += ",";
                    event += dataEvent;
                }
            } else {
                LOGW("HTTP", "Slim-Event ohne response-Kanal");
            }
        } else if (channel == "/slim/unsubscribe") {
            // Gezielt nur den genannten Kanal aufheben (Hardwaretest 3a):
            // Das Radio hebt playerstatus/displaystatus auf, *nicht*
            // serverstatus. Ein Pauschal-Loeschen haette das
            // serverstatus-Abo (60-s-Pushes) mit entfernt.
            const std::string unsub =
                cometd::extractUnsubscribeChannel(el);
            LOGD("HTTP", "CometD /slim/unsubscribe channel='%s'",
                 unsub.c_str());
            if (unsub.find("/slim/serverstatus") != std::string::npos) {
                subServerStatus_ = false;
                if (!subStatusChannel_.empty()) {
                    std::vector<std::string> kept;
                    for (const std::string& ev : pendingStreamEvents_) {
                        if (ev.find(subStatusChannel_) == std::string::npos) {
                            kept.push_back(ev);
                        }
                    }
                    pendingStreamEvents_.swap(kept);
                }
                subStatusChannel_.clear();
                subStatusIdRaw_.clear();
            } else if (unsub.find("/slim/displaystatus/") != std::string::npos) {
                displayChannel_.clear();
            } else if (unsub.find("/slim/firmwarestatus") !=
                       std::string::npos) {
                subFirmwareStatus_ = false;
            } else if (unsub.find("/slim/playerstatus/") !=
                       std::string::npos) {
                // 3c/D-034: Das Radio hebt das playerstatus-Abo beim
                // Server-/Spielerwechsel auf – Push-Ziel dann loeschen.
                subPlayerChannel_.clear();
                resumePlayer_ = false;
                subPlayerIdRaw_.clear();
                playerPushKnown_ = false;
                lastPushedTitle_.clear();
            }
            // Andere Kanaele (z. B. displaystatus) werden nicht
            // abonniert; unbekannte/leere Felder loeschen nichts.
            event = cometd::buildSlimAckResponse(channel, clientId, idRaw);
        } else if (channel.empty()) {
            LOGW("HTTP", "CometD ohne channel-Feld");
            event = cometd::buildErrorEvent("no bayeux message found");
        } else {
            LOGD("HTTP", "CometD unbekannter Kanal '%s' -> Ack",
                 channel.c_str());
            event = cometd::buildSlimAckResponse(channel, clientId, idRaw);
        }
        if (!events.empty()) events += ",";
        events += event;
    }
    outcome.body = "[" + events + "]";
    return outcome;
}

std::string HttpServer::handleJsonRpc(const std::string& body) {
    // Diagnose (nur lokales Serien-Log): zeigt, welchen JSON-RPC-Befehl das
    // Radio beim Server-Kontakt sendet. Inhalte werden in Doku redigiert.
    LOGI("HTTP", "JSON-RPC body: %.256s", body.c_str());
    const std::string idRaw = cometd::extractJsonIdRaw(body);
    const std::string idPart = idRaw.empty() ? "1" : idRaw;
    std::string result;
    if (body.find("serverstatus") != std::string::npos) {
        result = serverStatusData();
        LOGI("HTTP", "JSON-RPC serverstatus");
    } else {
        LOGW("HTTP", "JSON-RPC sonstiges Kommando NICHT IMPLEMENTIERT");
        result = cometd::buildEmptyData();
    }
    return "{\"id\":" + idPart + ",\"result\":" + result + ",\"error\":null}";
}

void HttpServer::processRequest() {
    try {
        processRequestImpl();
    } catch (...) {
        // std::bad_alloc aus String-Aufbauten (CometD/JSON-RPC/Parse)
        // bei fragmentiertem Heap: Verbindung degradiert schliessen
        // statt abort() (H10-Befund D-054, Backtrace in
        // pushServerStatusNow). Kein Reply-Versuch mehr noetig -
        // das Radio verbindet sich bei Bedarf neu.
        LOGW("HTTP", "Anfrage abgebrochen: Speicher knapp (bad_alloc)");
        closeClient("speicher knapp");
    }
}

void HttpServer::processRequestImpl() {
    const std::string req(reqBuf_, reqLen_);
    std::string method;
    std::string path;
    firstTokenPair(req, method, path);
    if (method.empty() || path.empty()) {
        LOGW("HTTP", "Anfrage ohne Request-Line (remote %s)",
             remoteIp_.toString().c_str());
        respondSimple(400, "Bad Request\n");
        closeClient("bad request");
        return;
    }

    const size_t he = findHeaderEnd(reqBuf_, reqLen_);
    std::string body;
    if (he != std::string::npos && he < reqLen_) {
        body = req.substr(he);
    }
    const std::string pathOnly = path.substr(0, path.find('?'));
    LOGI("HTTP", "%s %s from %s (body %u bytes)", method.c_str(),
         pathOnly.c_str(), remoteIp_.toString().c_str(),
         static_cast<unsigned>(body.size()));

    // Keep-Alive wie LMS: Das Radio sendet Handshake und Connect/Subscribe
    // nacheinander auf derselben TCP-Verbindung (Versuch 3). Schliessen
    // nach jeder Antwort verwirft SqueezePlay die Sitzung. Ausnahme:
    // /meta/connect (streaming) wird zur dauerhaft offenen
    // Chunked-Streaming-Verbindung (Push-Kanal, LMS-Verhalten).
    bool keepAlive = false;
    bool streamingConverted = false;
    if (config::kWebUiEnabled && method == "GET" && pathOnly == "/") {
        // Diagnose-/Steuerungsseite (Etappe 3b). Aktionen ueber
        // GET-Parameter (Formulare in WebPage): action=play|stop|
        // restart|set|volume, url=, name=, format=m|a, bitrate=, vol=.
        const char* query = "";
        const size_t qpos = path.find('?');
        if (qpos != std::string::npos) query = path.c_str() + qpos + 1;
        char actionBuf[16] = {0};
        char urlBuf[streamurl::kMaxUrl] = {0};
        char nameBuf[64] = {0};
        char formatBuf[8] = {0};
        char bitrateBuf[8] = {0};
        char volBuf[8] = {0};
        const bool hasAction =
            streamurl::extractQueryParam(query, "action", actionBuf,
                                         sizeof(actionBuf));
        const bool hasUrl = streamurl::extractQueryParam(
                                query, "url", urlBuf, sizeof(urlBuf)) &&
                            urlBuf[0] != '\0';
        const bool hasName = streamurl::extractQueryParam(
                                 query, "name", nameBuf, sizeof(nameBuf)) &&
                             nameBuf[0] != '\0';
        const bool hasFormat = streamurl::extractQueryParam(
                                   query, "format", formatBuf,
                                   sizeof(formatBuf)) &&
                               formatBuf[0] != '\0';
        const bool hasBitrate = streamurl::extractQueryParam(
                                    query, "bitrate", bitrateBuf,
                                    sizeof(bitrateBuf)) &&
                                bitrateBuf[0] != '\0';
        const bool hasVol = streamurl::extractQueryParam(query, "vol", volBuf,
                                                         sizeof(volBuf)) &&
                            volBuf[0] != '\0';
        char stationBuf[stationstore::kMaxId] = {0};
        const bool hasStation = streamurl::extractQueryParam(
                                    query, "station", stationBuf,
                                    sizeof(stationBuf)) &&
                                stationBuf[0] != '\0';
        char modeBuf[16] = {0};
        const bool hasMode = streamurl::extractQueryParam(
                                 query, "mode", modeBuf, sizeof(modeBuf)) &&
                             modeBuf[0] != '\0';

        if (slim_ != nullptr) {
            const bool wantsConfigure =
                hasAction &&
                (std::strcmp(actionBuf, "set") == 0 ||
                 std::strcmp(actionBuf, "play") == 0 ||
                 std::strcmp(actionBuf, "restart") == 0);
            if (wantsConfigure && (hasUrl || hasName || hasFormat || hasBitrate)) {
                char formatChar = 0;
                if (hasFormat) {
                    formatChar = (formatBuf[0] == 'a') ? 'a' : 'm';
                }
                uint8_t bitrate = slim_->playback().station().bitrateKbps;
                if (hasBitrate) {
                    const long v = std::strtol(bitrateBuf, nullptr, 10);
                    bitrate = static_cast<uint8_t>(v < 0 ? 0 : (v > 1024 ? 1024 : v));
                }
                const bool configured =
                    slim_->configureStation(hasName ? nameBuf : nullptr,
                                            hasUrl ? urlBuf : nullptr,
                                            formatChar, bitrate);
                if (configured && hasUrl &&
                    slim_->stationStore() != nullptr) {
                    // URL-Eingabe als benutzerdefinierten Sender merken
                    // (persistiert, in allen Listen sichtbar – 3c).
                    char customId[stationstore::kMaxId] = {0};
                    if (slim_->stationStore()->upsertCustom(
                            hasName ? nameBuf : nullptr, urlBuf, formatChar,
                            bitrate, customId, sizeof(customId))) {
                        slim_->stationStore()->setCurrent(customId);
                    }
                }
            }
            // Etappe 3d.2: manueller Streamingmodus (Web-Testauswahl).
            // Wirkt vor Play/Restart unten; wird am Sender persistiert.
            if (hasMode) {
                streamresolver::StreamMode parsedMode =
                    streamresolver::StreamMode::kAuto;
                if (streamresolver::parseStreamMode(modeBuf, parsedMode)) {
                    slim_->setStreamMode(parsedMode);
                } else {
                    LOGW("HTTP", "Ungueltiger Streamingmodus '%s' ignoriert",
                         modeBuf);
                }
            }
            // Etappe 3c: Senderliste – Play/Favorit ueber die Datenbank.
            if (hasStation && hasAction &&
                slim_->stationStore() != nullptr) {
                stationstore::StationStore* store = slim_->stationStore();
                if (std::strcmp(actionBuf, "station") == 0) {
                    slim_->selectStation(stationBuf);
                } else if (std::strcmp(actionBuf, "favadd") == 0) {
                    store->setFavorite(stationBuf, true);
                } else if (std::strcmp(actionBuf, "favdel") == 0) {
                    store->setFavorite(stationBuf, false);
                }
            }
            if (hasAction) {
                if (std::strcmp(actionBuf, "play") == 0) {
                    slim_->play();
                } else if (std::strcmp(actionBuf, "restart") == 0) {
                    slim_->restartPlayback();
                } else if (std::strcmp(actionBuf, "stop") == 0) {
                    slim_->stopPlayback();
                }
            }
            if (hasVol) {
                long v = std::strtol(volBuf, nullptr, 10);
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                slim_->setVolume(static_cast<uint8_t>(v));
            }
        } else if (hasAction || hasVol) {
            LOGW("HTTP", "Steuerungsaktion ohne SlimProtoServer (ignoriert)");
        }

        WebStatus st;
        st.playerConnected = session_ != nullptr && session_->initialized();
        if (session_ != nullptr && st.playerConnected) {
            std::strncpy(st.playerName, session_->effectiveName(),
                         sizeof(st.playerName) - 1);
        }
        if (slim_ != nullptr) {
            const PlaybackController& pb = slim_->playback();
            st.playStateName = pb.extendedStateName();
            st.playing = pb.playing();
            std::strncpy(st.stationName, pb.station().name,
                         sizeof(st.stationName) - 1);
            std::strncpy(st.stationUrl, pb.station().url,
                         sizeof(st.stationUrl) - 1);
            st.stationFormat = pb.station().format;
            st.stationBitrateKbps = pb.station().bitrateKbps;
            st.metaTitle = pb.metaTitle();
            st.lastError = pb.lastError();
            // Etappe 3d.2/3d.3: Streaming-Diagnose fuer die Web-Seite.
            st.metaArtist = pb.metaArtist();
            st.resolvedUrl = pb.resolvedUrl();
            st.streamMode =
                streamresolver::streamModeName(pb.station().streamMode);
            st.effectiveMode =
                streamresolver::effectiveStreamModeName(pb.effectiveMode());
            st.resolvedFormat =
                streamresolver::formatName(pb.resolvedFormat());
            st.contentType = pb.contentType();
            st.lastStatus = pb.lastStatus();
            st.resolvedBitrateKbps = pb.resolvedBitrateKbps();
            st.bufferUsedBytes = pb.bufferUsedBytes();
            st.bufferCapacityBytes = pb.bufferCapacityBytes();
            st.rxBytes = pb.rxBytes();
            st.txBytes = pb.txBytes();
            st.reconnects = pb.reconnectAttempts();
        }
        st.stations = slim_ != nullptr ? slim_->stationStore() : nullptr;
        st.volume = session_ != nullptr ? session_->volume() : 0;
        st.heapFree = ESP.getFreeHeap();
        st.heapMinFree = ESP.getMinFreeHeap();
        st.heapMaxBlock = ESP.getMaxAllocHeap();
        st.rssiDbm = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
        {
            const String ipStr = WiFi.localIP().toString();
            std::strncpy(st.ip, ipStr.c_str(), sizeof(st.ip) - 1);
        }
        st.uptimeSeconds = millis() / 1000;
        st.firmwareVersion = config::kFirmwareVersion;
        // Seite fragmentweise ins Socket schreiben (chunked): kein
        // grosser Heap-String und kein behaltener Puffer noetig -
        // weder abort() bei fragmentiertem Heap (D-049) noch ein
        // zerschnittener TLS-Handshake-Block (D-050).
        respondWebPage(st);
        keepAlive = true;
    } else if (method == "POST" && pathOnly == "/cometd") {
        const CometdOutcome outcome = handleCometd(body);
        LOGD("HTTP", "CometD response: %.512s", outcome.body.c_str());
        if (outcome.streamingConnect) {
            // Diese Verbindung wird der Streaming-Slot: Chunked-Header
            // senden, die Acks als ersten Chunk schicken und die
            // Verbindung offen halten (kein Idle-Timeout). Eine etwaige
            // alte Streaming-Verbindung wird ersetzt; Abonnements und
            // ausstehende Pushes gehoeren zur Sitzung und bleiben.
            closeStreamClient("neue Streaming-Verbindung", false);
            static const char kChunkedHeader[] =
                "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n"
                "Content-Type: application/json\r\n"
                "Cache-Control: no-cache\r\nPragma: no-cache\r\n"
                "Expires: -1\r\n\r\n";
            writeAllTo(client_, reinterpret_cast<const uint8_t*>(kChunkedHeader),
                       sizeof(kChunkedHeader) - 1);
            writeChunk(client_, outcome.body);
            ++requestCount_;
            streamClient_ = client_;
            streamClient_.setNoDelay(true);
            hasStream_ = true;
            hasClient_ = false;  // Besitz auf Streaming-Slot uebertragen
            reqLen_ = 0;
            streamingConverted = true;
            LOGI("HTTP",
                 "CometD streaming-Verbindung aktiv (chunked, offen)");
        } else {
            respond(200, "application/json", outcome.body);
            keepAlive = true;
        }
        // Daten-Pushes (z. B. serverstatus nach slim/subscribe) laufen
        // ueber die Streaming-Verbindung, wie bei LMS.
        const size_t flushed = flushPendingStreamEvents();
        if (outcome.streamingConnect && flushed == 0 && hasStream_ &&
            subServerStatus_) {
            // Streaming-Reconnect mit bestehendem Abonnement: Das Radio
            // sendet /slim/subscribe nicht erneut (Hardwaretest 3a), also
            // sofort den aktuellen serverstatus pushen (setzt zugleich
            // den 60-s-Refresh-Timer zurueck).
            pushServerStatusNow(millis());
        }
    } else if (method == "POST" && pathOnly == "/jsonrpc.js") {
        respond(200, "application/json", handleJsonRpc(body));
        keepAlive = true;
    } else {
        LOGW("HTTP", "Pfad NICHT IMPLEMENTIERT: %s %s", method.c_str(),
             pathOnly.c_str());
        respondSimple(404, "Not Found (ESP32 Radio Server)\n");
    }
    if (streamingConverted) {
        // Verbindung gehoert jetzt dem Streaming-Slot; nichts schliessen.
    } else if (keepAlive) {
        reqLen_ = 0;
        lastActivityMs_ = millis();
        LOGD("HTTP", "keep-alive (naechste Anfrage auf dieser Verbindung)");
    } else {
        closeClient("antwort gesendet");
    }
}

void HttpServer::poll() {
    pollStreamClient();
    pollBrowser();
    pollRequestClient();
    pollPushes();
}

void HttpServer::pollBrowser() {
    if (browseChannel_.empty()) return;
    if (!hasStream_ || !browser_ || !slim_ || browser_->revision()!=browseRevision_) {
        browseChannel_.clear();
        return;
    }
    try {
        auto data=rb::browse(*browser_,"rb.last",browseOffset_,browseCount_,
                             slim_->playback().active(),true);
        if (data.empty()) return;
        LOGI("HTTP","Radio Browser geladen=%u JSON=%u",browser_->loaded(),
             static_cast<unsigned>(data.size()));
        writeEventChunk(streamClient_,cometd::buildSlimDataEvent(browseChannel_,browseId_,data));
    } catch (...) {
        LOGW("HTTP","Radio Browser: Speicher knapp");
    }
    browseChannel_.clear();
}

void HttpServer::pollStreamClient() {
    if (!hasStream_) return;
    if (!streamClient_.connected()) {
        LOGI("HTTP", "CometD streaming client disconnected");
        // Nur der Transport ist weg; die Slim-Abonnements gehoeren zur
        // CometD-Sitzung (clientId) und bleiben erhalten. Das Radio
        // reconnectet mit /meta/reconnect und sendet /slim/subscribe
        // nicht erneut (Hardwaretest 3a, ~70-s-Zyklen ohne Pushes).
        closeStreamClient("client disconnected", false);
    }
}

void HttpServer::pollPushes() {
    if (!hasStream_) return;
    const uint32_t nowMs = millis();
    // Erst initialized() (HELO+SETD) zaehlt als "Player verbunden":
    // blosses TCP (connected) mit noch leerer HELO-MAC darf keinen
    // serverstatus-Push mit Phantom-Player ausloesen (Hardwaretest 3a).
    const bool conn = session_ != nullptr && session_->initialized();
    if (playerConnKnown_ && conn != lastPlayerConnected_) {
        LOGI("HTTP", "Player-Statuswechsel (verbunden=%d) -> Push",
             conn ? 1 : 0);
        if (subServerStatus_) pushServerStatusNow(nowMs);
    }
    lastPlayerConnected_ = conn;
    playerConnKnown_ = true;
    if (subServerStatus_ &&
        nowMs - lastStatusPushMs_ >= config::kCometdStreamingRefreshMs) {
        pushServerStatusNow(nowMs);
    }
    // Etappe 3c: Play-/Volumenwechsel an den playerstatus-Kanal pushen,
    // damit das Radio Now-Playing und Lautstaerke aktuell zeigt.
    if (resumePlayer_ && conn) {
        // HELO kann nach dem HTTP-Reconnect eintreffen. Ein echtes Abo
        // hat Vorrang. Keine erfundene Request-ID an den Client senden.
        char mac[18];
        formatMac(session_->helo().mac,mac);
        try {
            subPlayerChannel_=cometd::resumePlayerChannel(clientId_,mac);
            subPlayerIdRaw_.clear();
            playerPushKnown_=false;
            resumePlayer_=false;
            LOGI("HTTP","playerstatus nach Reconnect aktiv=%d",!subPlayerChannel_.empty());
        } catch (...) { return; }
    }
    if (!subPlayerChannel_.empty()) {
        // active() statt playing(): START_SENT zaehlt schon als "play"
        // (s. currentPlayerStatusData) – kein Stop-Flackern beim Wechsel.
        const bool playingNow =
            playerPower_ && slim_ != nullptr && slim_->playback().active();
        const bool pausedNow =
            playerPower_ && playerPaused_ && !playingNow;
        const uint8_t volNow = session_ != nullptr ? session_->volume() : 0;
        // Auch Titelwechsel (ICY-META) pushen, sonst zeigt Now Playing
        // den ganzen Sender ueber nur den Sendernamen.
        try {
            const std::string titleNow = currentPlayerTitle();
            const char* stationNow = slim_ ? slim_->playback().station().name : "";
            const bool waitingNow = playingNow && !slim_->playback().playing();
            if (!playerPushKnown_ || lastPushedStation_ != stationNow ||
                waitingNow != lastPushedWaiting_ ||
                playingNow != lastPlaying_ || pausedNow != lastPushedPaused_ ||
                volNow != lastPushedVolume_ ||
                playerPower_ != lastPushedPower_ || titleNow != lastPushedTitle_) {
                const std::string event = cometd::buildSlimDataEvent(
                    subPlayerChannel_, subPlayerIdRaw_,
                    currentPlayerStatusData(false));
                writeEventChunk(streamClient_, event);
                lastPlaying_ = playingNow;
                lastPushedVolume_ = volNow;
                lastPushedPower_ = playerPower_;
                // currentPlayerStatusData kann playerPaused_ bei Wiedergabe
                // geloescht haben; Push-Stand entsprechend nachfuehren.
                lastPushedPaused_ = playerPaused_ && playerPower_ && !playingNow;
                lastPushedTitle_ = titleNow;
                lastPushedStation_ = stationNow;
                lastPushedWaiting_ = waitingNow;
                playerPushKnown_ = true;
                LOGI("HTTP", "playerstatus gesendet play=%d waiting=%d Sender=%.63s",
                     playingNow, waitingNow, stationNow);
            }
        } catch (...) {
            // bad_alloc bei fragmentiertem Heap (D-054): Push
            // auslassen; Push-Stand bleibt unveraendert, der
            // naechste Poll versucht es erneut.
            LOGW("HTTP", "CometD playerstatus uebersprungen (Speicher knapp)");
        }
    }
}

void HttpServer::pushServerStatusNow(uint32_t nowMs) {
    try {
        const std::string event = cometd::buildSlimDataEvent(
            subStatusChannel_, subStatusIdRaw_, serverStatusData());
        writeEventChunk(streamClient_, event);
        lastStatusPushMs_ = nowMs;
        LOGD("HTTP", "CometD Push serverstatus: %.256s", event.c_str());
    } catch (...) {
        // bad_alloc bei fragmentiertem Heap (H10-Befund D-054):
        // Push auslassen statt abort(); der naechste Push-Zyklus
        // (Timer/erneutes Subscribe) versucht es erneut.
        LOGW("HTTP", "CometD serverstatus uebersprungen (Speicher knapp)");
    }
}

void HttpServer::writeEventChunk(WiFiClient& client,
                                 const std::string& event) {
    // Chunk-Rahmen fuer "[" + event + "]" aus drei Teilen schreiben;
    // keine Allokation, kein operator+ (s. HttpServer.h).
    char sizeLine[16];
    const int n = std::snprintf(sizeLine, sizeof(sizeLine), "%x\r\n",
                                static_cast<unsigned>(event.size() + 2));
    if (n > 0) {
        writeAllTo(client, reinterpret_cast<const uint8_t*>(sizeLine),
                   static_cast<size_t>(n));
    }
    writeAllTo(client, reinterpret_cast<const uint8_t*>("["), 1);
    if (!event.empty()) {
        writeAllTo(client, reinterpret_cast<const uint8_t*>(event.data()),
                   event.size());
    }
    writeAllTo(client, reinterpret_cast<const uint8_t*>("]\r\n"), 3);
}

void HttpServer::writeChunk(WiFiClient& client, const std::string& payload) {
    if (!payload.empty()) {
        writeChunkData(client, payload.data(), payload.size());
    }
}

size_t HttpServer::flushPendingStreamEvents() {
    if (!hasStream_) return 0;
    const size_t count = pendingStreamEvents_.size();
    for (const std::string& event : pendingStreamEvents_) {
        writeEventChunk(streamClient_, event);
        LOGD("HTTP", "CometD Push: %.256s", event.c_str());
    }
    pendingStreamEvents_.clear();
    return count;
}

void HttpServer::pollRequestClient() {
    if (!hasClient_) {
        WiFiClient pending = server_.available();
        if (!pending) return;
        client_ = pending;
        client_.setNoDelay(true);
        hasClient_ = true;
        reqLen_ = 0;
        remoteIp_ = client_.remoteIP();
        clientSinceMs_ = lastActivityMs_ = millis();
        LOGD("HTTP", "client connected from %s",
             remoteIp_.toString().c_str());
        return;
    }

    const uint32_t nowMs = millis();
    if (!client_.connected() && client_.available() == 0) {
        closeClient("client disconnected");
        return;
    }
    if (nowMs - lastActivityMs_ > config::kHttpRequestIdleTimeoutMs) {
        LOGW("HTTP", "client timeout (%u ms) – schliesse",
             static_cast<unsigned>(config::kHttpRequestIdleTimeoutMs));
        closeClient("timeout");
        return;
    }

    while (client_.available() > 0 && reqLen_ < kRequestCap) {
        const size_t want = kRequestCap - reqLen_;
        const size_t chunk = want < 512 ? want : 512;
        const int got =
            client_.read(reinterpret_cast<uint8_t*>(reqBuf_ + reqLen_), chunk);
        if (got <= 0) break;
        reqLen_ += static_cast<size_t>(got);
        lastActivityMs_ = nowMs;
    }

    size_t headerEnd = 0;
    size_t contentLength = 0;
    if (requestComplete(headerEnd, contentLength)) {
        // Nur Header + gemeldete Body-Laenge als Anfrage werten.
        reqLen_ = headerEnd + contentLength;
        processRequest();
        return;
    }
    if (reqLen_ >= kRequestCap) {
        LOGE("HTTP", "Anfrage groesser als Puffer (%u) – 413",
             static_cast<unsigned>(kRequestCap));
        respondSimple(413, "Payload Too Large\n");
        closeClient("puffer voll");
    }
}
