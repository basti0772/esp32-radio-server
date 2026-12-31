#include "CometdProtocol.h"
#include "Utf8.h"

#include <cstring>

namespace cometd {
namespace {

// Position des Schluessels "\"key\"" finden (einfache Suche).
size_t findKey(const std::string& body, const char* key) {
    std::string pat = "\"";
    pat += key;
    pat += "\"";
    return body.find(pat);
}

// Nach dem Schluessel den ":" ueberspringen und Leerraum ueberlesen.
bool skipToValue(const std::string& body, size_t keyPos, size_t& pos) {
    size_t colon = body.find(':', keyPos);
    if (colon == std::string::npos) return false;
    pos = colon + 1;
    while (pos < body.size() &&
           (body[pos] == ' ' || body[pos] == '\t' || body[pos] == '\r' ||
            body[pos] == '\n')) {
        ++pos;
    }
    return pos < body.size();
}

// Also accept escaped UTF-16 from clients sending ASCII-only JSON.
bool appendUnicode(const std::string& body, size_t& i, std::string& out) {
    auto unit=[&](unsigned& value) {
        value=0;
        for (unsigned j=0;j<4;++j) {
            if (++i>=body.size()) return false;
            const char c=body[i];
            unsigned digit=c>='0' && c<='9' ? c-'0' :
                           c>='a' && c<='f' ? c-'a'+10 :
                           c>='A' && c<='F' ? c-'A'+10 : 16;
            if (digit>15) return false;
            value=value*16+digit;
        }
        return true;
    };
    unsigned cp;
    if (!unit(cp) || !cp) return false;
    if (cp>=0xd800 && cp<=0xdbff) {
        if (body.compare(i+1,2,"\\u")) return false;
        i+=2;
        unsigned low;
        if (!unit(low) || low<0xdc00 || low>0xdfff) return false;
        cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);
    } else if (cp>=0xdc00 && cp<=0xdfff) return false;
    if (cp<128) { out+=char(cp); return true; }
    if (cp<0x800) out+=char(0xc0|(cp>>6));
    else {
        if (cp<0x10000) out+=char(0xe0|(cp>>12));
        else {
            out+=char(0xf0|(cp>>18));
            out+=char(0x80|((cp>>12)&63));
        }
        out+=char(0x80|((cp>>6)&63));
    }
    out+=char(0x80|(cp&63));
    return true;
}

// JSON-String ab einfuehrendem '"' lesen.
bool readJsonString(const std::string& body, size_t pos,
                    std::string& out) {
    if (pos >= body.size() || body[pos] != '"') return false;
    out.clear();
    for (size_t i = pos + 1; i < body.size(); ++i) {
        const char c = body[i];
        if (c == '"') return true;
        if (c == '\\' && i + 1 < body.size()) {
            const char next = body[++i];
            switch (next) {
                case 'u': if (!appendUnicode(body,i,out)) return false; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                default: out += next; break;  // \" \\ \/ u.a. roh
            }
            continue;
        }
        out += c;
    }
    return false;  // nicht abgeschlossen
}

std::string fieldString(const std::string& body, const char* key) {
    const size_t kp = findKey(body, key);
    if (kp == std::string::npos) return "";
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return "";
    std::string value;
    return readJsonString(body, pos, value) ? value : "";
}

std::string idPrefix(const std::string& idRaw) {
    // LMS sendet immer ein id-Feld ("" wenn das Radio keins schickt,
    // Slim/Web/Cometd.pm: $msgid = $obj->{id} || ''). SqueezePlay ordnet
    // Antworten primaer ueber dieses Feld zu; fehlendes id = verworfen.
    return "\"id\":" + (idRaw.empty() ? std::string("\"\"") : idRaw) + ",";
}

bool isHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

}  // namespace

std::string jsonEscape(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 8);
    const auto* bytes = reinterpret_cast<const uint8_t*>(value.data());
    for (size_t i = 0; i < value.size(); ++i) {
        if (bytes[i] >= 0x80) {
            const size_t n = utf8::sequenceLength(bytes + i, value.size() - i);
            if (n == 0) {
                out += '?';
            } else {
                out.append(value, i, n);
                i += n - 1;
            }
            continue;
        }
        const char c = value[i];
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out += '?';
                } else {
                    out += c;
                }
                break;
        }
    }
    return out;
}

std::string quoted(const std::string& value) {
    return "\"" + jsonEscape(value) + "\"";
}

std::string extractChannel(const std::string& body) {
    return fieldString(body, "channel");
}

std::string extractClientId(const std::string& body) {
    std::string id = fieldString(body, "clientId");
    if (!id.empty()) return id;
    // Fallback: Client-ID steht im response-Kanal "/<8hex>/slim/...".
    const std::string response = fieldString(body, "response");
    for (size_t i = 0; i + 9 < response.size(); ++i) {
        if (response[i] != '/') continue;
        bool ok = true;
        for (size_t j = 1; j <= 8; ++j) {
            if (!isHexDigit(response[i + j])) {
                ok = false;
                break;
            }
        }
        if (ok && response[i + 9] == '/') {
            return response.substr(i + 1, 8);
        }
    }
    return "";
}

std::string extractResponseChannel(const std::string& body) {
    return fieldString(body, "response");
}

std::string extractSubscription(const std::string& body) {
    const size_t kp = findKey(body, "subscription");
    if (kp == std::string::npos) return "";
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return "";
    // Wert ist String oder Array: im Array das erste Element nehmen.
    if (body[pos] == '[') {
        ++pos;
        while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\t' ||
                                     body[pos] == '\r' || body[pos] == '\n')) {
            ++pos;
        }
    }
    std::string value;
    return readJsonString(body, pos, value) ? value : "";
}

std::string extractUnsubscribeChannel(const std::string& body) {
    return fieldString(body, "unsubscribe");
}

std::string extractJsonIdRaw(const std::string& body) {
    const size_t kp = findKey(body, "id");
    if (kp == std::string::npos) return "";
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return "";
    if (body[pos] == '"') {
        std::string value;
        if (!readJsonString(body, pos, value)) return "";
        return quoted(value);
    }
    size_t end = pos;
    while (end < body.size() && body[end] != ',' && body[end] != '}' &&
           body[end] != ']' && body[end] != ' ' && body[end] != '\t') {
        ++end;
    }
    return end > pos ? body.substr(pos, end - pos) : "";
}

std::string extractSlimCommand(const std::string& body) {
    const size_t kp = findKey(body, "request");
    if (kp == std::string::npos) return "";
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return "";
    // Aeussere Array-Klammer des request-Werts ueberspringen:
    // Form gemessen: ["<playerid>", ["<command>", ...]]
    const size_t outer = body.find('[', pos);
    if (outer == std::string::npos) return "";
    const size_t inner = body.find('[', outer + 1);
    const size_t searchFrom = inner != std::string::npos ? inner : outer;
    const size_t quote = body.find('"', searchFrom);
    if (quote == std::string::npos) return "";
    std::string value;
    return readJsonString(body, quote, value) ? value : "";
}

bool extractSlimTokens(const std::string& body,
                       std::vector<std::string>& tokensOut) {
    tokensOut.clear();
    const size_t kp = findKey(body, "request");
    if (kp == std::string::npos) return false;
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return false;
    const size_t outer = body.find('[', pos);
    if (outer == std::string::npos) return false;
    const size_t inner = body.find('[', outer + 1);
    const size_t start = inner != std::string::npos ? inner : outer;
    if (inner == std::string::npos) return false;  // kein inneres Array
    size_t i = start + 1;
    while (i < body.size() && tokensOut.size() < 16) {
        const char c = body[i];
        if (c == ']') break;
        if (c == ',' || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            ++i;
            continue;
        }
        if (c == '[' || c == '{' || c == '}' || c == ':') {
            ++i;  // Klammern/Doppelpunkt des Params-Objekts ueberspringen
            continue;
        }
        if (c == '"') {
            std::string value;
            if (!readJsonString(body, i, value)) return !tokensOut.empty();
            // readJsonString kennt die Endposition nicht; zum naechsten
            // Zeichen hinter dem String springen (Escape-minimal).
            size_t j = i + 1;
            while (j < body.size()) {
                if (body[j] == '\\' && j + 1 < body.size()) {
                    j += 2;
                    continue;
                }
                if (body[j] == '"') break;
                ++j;
            }
            if (value.size() > 128) value.resize(128);
            tokensOut.push_back(value);
            i = j + 1;
            continue;
        }
        // Barer Token (Zahl/Bezeichner) bis zum naechsten Trenner.
        std::string tok;
        while (i < body.size()) {
            const char t = body[i];
            if (t == ',' || t == ']' || t == '[' || t == '{' || t == '}' ||
                t == '"' || t == ' ' || t == '\t' || t == '\r' || t == '\n') {
                break;
            }
            if (tok.size() < 128) tok += t;
            ++i;
        }
        if (!tok.empty()) tokensOut.push_back(tok);
    }
    return !tokensOut.empty();
}

std::string extractSlimParam(const std::string& body, const char* key) {
    const size_t reqPos = findKey(body, "request");
    const size_t from = reqPos == std::string::npos ? 0 : reqPos;
    // Nur echte Keys ("key":) zaehlen: Das request-Array enthaelt den
    // Kommandonamen als Element (["menu",0,100,...] / ["mixer","volume",36])
    // – ein blosses "menu" dort ist KEIN Parameter (Hardwaretest 3c:
    // lieferte sonst Muellwert 1" und waehite die falsche Menue-Antwort).
    const std::string needle = "\"" + std::string(key) + "\"";
    size_t kp = std::string::npos;
    for (size_t search = from;;) {
        const size_t found = body.find(needle, search);
        if (found == std::string::npos) break;
        size_t after = found + needle.size();
        while (after < body.size() &&
               (body[after] == ' ' || body[after] == '\t')) {
            ++after;
        }
        if (after < body.size() && body[after] == ':') {
            kp = found;
            break;
        }
        search = found + needle.size();
    }
    if (kp == std::string::npos) return "";
    size_t pos = 0;
    if (!skipToValue(body, kp, pos)) return "";
    if (body[pos] == '"') {
        std::string value;
        return readJsonString(body, pos, value) ? value : "";
    }
    size_t end = pos;
    while (end < body.size() && body[end] != ',' && body[end] != '}' &&
           body[end] != ']' && body[end] != ' ' && body[end] != '\t' &&
           body[end] != '\r' && body[end] != '\n') {
        ++end;
    }
    return end > pos ? body.substr(pos, end - pos) : "";
}

std::string buildHandshakeResponse(const std::string& clientId,
                                   const std::string& idRaw) {
    return "{" + idPrefix(idRaw) +
           "\"channel\":\"/meta/handshake\","
           "\"version\":\"1.0\","
           "\"supportedConnectionTypes\":[\"long-polling\",\"streaming\"],"
           "\"clientId\":" +
           quoted(clientId) +
           ",\"successful\":true,"
           "\"advice\":{\"reconnect\":\"retry\",\"interval\":0,"
           "\"timeout\":60000}}";
}

std::string buildMetaConnectResponse(const std::string& channel,
                                     const std::string& clientId,
                                     const std::string& idRaw,
                                     uint32_t intervalMs) {
    // LMS: interval 0 bei long-polling, RETRY_DELAY (5000) bei streaming
    // (Slim/Web/Cometd.pm). Das Radio nutzt streaming (Versuch 3).
    return "{" + idPrefix(idRaw) + "\"channel\":" + quoted(channel) +
           ",\"clientId\":" + quoted(clientId) +
           ",\"successful\":true,\"advice\":{\"interval\":" +
           std::to_string(intervalMs) + "}}";
}

std::string buildMetaSubscribeResponse(const std::string& channel,
                                       const std::string& clientId,
                                       const std::string& idRaw,
                                       const std::string& subscription) {
    std::string out = "{" + idPrefix(idRaw) +
                      "\"channel\":" + quoted(channel) +
                      ",\"clientId\":" + quoted(clientId) +
                      ",\"successful\":true";
    if (!subscription.empty()) {
        out += ",\"subscription\":" + quoted(subscription);
    }
    out += "}";
    return out;
}

std::string buildSlimAckResponse(const std::string& channel,
                                 const std::string& clientId,
                                 const std::string& idRaw) {
    return "{" + idPrefix(idRaw) + "\"channel\":" + quoted(channel) +
           ",\"clientId\":" + quoted(clientId) + ",\"successful\":true}";
}

std::string buildSlimDataEvent(const std::string& responseChannel,
                               const std::string& idRaw,
                               const std::string& dataJson) {
    std::string out="{" + idPrefix(idRaw) + "\"channel\":" +
                    quoted(responseChannel) + ",\"data\":";
    out.reserve(out.size()+dataJson.size()+32);
    out+=dataJson;
    out+=",\"ext\":{\"priority\":\"\"}}";
    return out;
}

std::string buildErrorEvent(const std::string& error) {
    return "{\"successful\":false,\"error\":" + quoted(error) + "}";
}

std::string buildServerStatusData(uint32_t playerCount,
                                  const std::string& playerEntryJson) {
    std::string out = "{\"version\":\"7.999.999\",\"httpport\":9000,";
    out += "\"player count\":" + std::to_string(playerCount);
    out += ",\"players_loop\":[";
    out += playerEntryJson;
    out += "]}";
    return out;
}

std::string buildFirmwareStatusData() {
    // Bewusst ohne Firmware-URL: Das Radio darf nie zum Update gebracht
    // werden (AGENTS). LMS sendet zusaetzlich eine relative URL mit der
    // eigenen Version – fuer den ESP32 entbehrlich und riskant.
    return "{\"firmwareUpgrade\":0}";
}

std::string buildPlayerStatusData(bool playerConnected, uint8_t volume,
                                  bool playing) {
    const bool isPlaying = playerConnected && playing;
    std::string out = "{\"mode\":\"";
    out += isPlaying ? "play" : "stop";
    out += "\",\"power\":";
    out += playerConnected ? "1" : "0";
    out += ",\"isplaying\":";
    out += isPlaying ? "1" : "0";
    out += ",\"player_connected\":";
    out += playerConnected ? "1" : "0";
    out += ",\"mixer volume\":" + std::to_string(static_cast<unsigned>(volume));
    out += "}";
    return out;
}

std::string resumePlayerChannel(const std::string& client, const std::string& mac) {
    if (client.size()!=8 || mac.size()!=17 || mac=="00:00:00:00:00:00") return {};
    const char* hex="0123456789abcdefABCDEF";
    if (client.find_first_not_of(hex)!=std::string::npos) return {};
    for (size_t i=0;i<mac.size();++i) {
        if (i%3==2 ? mac[i]!=':' : !mac[i] || !std::strchr(hex,mac[i]))
            return {};
    }
    return "/"+client+"/slim/playerstatus/"+mac;
}

bool isPlayerStatusSubscription(const std::string& channel,
                                const std::string& command,
                                const std::string& response) {
    if (channel != "/slim/subscribe") return false;
    if (command == "status") return true;
    return response.find("/slim/playerstatus/") != std::string::npos;
}

std::string buildPlayerStatusData(bool playerConnected, uint8_t volume,
                                  bool playing,
                                  const std::string& currentTitle, bool remote,
                                  const std::string& playerName, bool power,
                                  const std::string& playlistTimestamp,
                                  bool waitingToPlay,
                                  const std::string& itemAlbum, bool paused,
                                  const std::string& artist, const std::string& icon) {
    // Ausgeschaalt (Power-Taste) ist immer stop, egal was laeuft.
    const bool effPlaying = playerConnected && playing && power;
    // Pause (*plausibel*, Player.lua ['pause','1']): Stream steht, aber
    // die Playlist bleibt bestehen (mode "pause" + item_loop), damit
    // Play ohne Neuwahl fortsetzen kann (3c-Hardwaretest: "Nichts").
    const bool effPaused = paused && !effPlaying && power && playerConnected;
    const bool hasPlaylistEntry = effPlaying || effPaused;
    std::string out =
        buildPlayerStatusData(playerConnected, volume, effPlaying);
    if (effPaused) {
        const std::string stop = "\"mode\":\"stop\"";
        const size_t p = out.find(stop);
        if (p != std::string::npos) {
            out.replace(p, stop.size(), "\"mode\":\"pause\"");
        }
    }
    if (!power) {
        // Basis setzt power aus playerConnected; hier auf 0 korrigieren.
        const std::string on = "\"power\":1";
        const size_t p = out.find(on);
        if (p != std::string::npos) out.replace(p, on.size(), "\"power\":0");
    }
    // Vor die schliessende Klammer anhängen (Suffix ",\"mixer volume\"…}").
    const size_t closePos = out.rfind('}');
    std::string extra;
    if (hasPlaylistEntry && !currentTitle.empty()) {
        extra += ",\"current_title\":" + quoted(currentTitle);
    }
    if (remote && hasPlaylistEntry) extra += ",\"remote\":1";
    // LMS-Form (Versuch 4): player_name wird von SqueezePlay als
    // Spielername uebernommen (Player.lua playerInfo.name). Ohne Feld
    // bleibt der lokale Name ungesetzt ("nil" im Hauptmenue, 3c-Test).
    if (!playerName.empty()) {
        extra += ",\"player_name\":" + quoted(playerName);
    }
    extra += ",\"playlist_tracks\":" +
             std::string(hasPlaylistEntry ? "1" : "0");
    const bool hasItemLoop = hasPlaylistEntry && !currentTitle.empty();
    if (hasItemLoop) {
        // Now-Playing-Eintrag wie LMS statusQuery (Capture-Form):
        // item_loop mit Stil itemplay + trackType radio und den Feldern
        // track/artist/album. Die Felder sind Pflicht: Ohne "track"
        // wertet NowPlayingApplet._extractTrackInfo den text als
        // Legacy-String aus, und _updateTrack verkettet nil fuer das
        // fehlende Album (Lua-Fehler, Fenster wird nie gezeigt –
        // Hardwaretest 3c: "Aktueller Titel" ohne Reaktion).
        extra += ",\"playlist_cur_index\":0,\"item_loop\":[{\"style\":"
                 "\"itemplay\",\"text\":" +
                 quoted(currentTitle) + ",\"track\":" +
                 quoted(currentTitle) + ",\"artist\":" + quoted(artist) +
                 ",\"album\":" + quoted(itemAlbum);
        if (!icon.empty()) extra += ",\"icon\":" + quoted(icon);
        extra += ",\"trackType\":\"radio\",\"params\":{\"playlist_index\":0}}]";
    }
    // LMS-statusQuery-Felder (Versuch-4-Capture, bestaetigt): Player.lua
    // loest notify_playerPlaylistChange nur bei sich aendernder
    // playlist_timestamp aus; ohne time/rate bricht getTrackElapsed im
    // Now-Playing-Pfad ab (rate nil bei time gesetzt); count/offset
    // gehoeren zur item_loop-Form. waitingToPlay meldet den Start ohne
    // RESP (LMS-Sendung beim Play). seq_no bewusst NICHT gesendet:
    // ohne Feld ueberspringt Player.lua die Sequenz-/Volume-Synchron-
    // pruefung, statt bei Sprüngen Volumen zu verwerfen.
    extra += ",\"playlist repeat\":0,\"playlist mode\":\"off\""
             ",\"playlist shuffle\":0,\"time\":0,\"duration\":0,\"rate\":";
    extra += effPlaying ? "1" : "0";
    extra += ",\"count\":";
    extra += hasItemLoop ? "1" : "0";
    extra += ",\"offset\":0";
    if (!playlistTimestamp.empty()) {
        extra += ",\"playlist_timestamp\":" + playlistTimestamp;
    }
    if (waitingToPlay) extra += ",\"waitingToPlay\":1";
    if (!extra.empty() && closePos != std::string::npos) {
        out.insert(closePos, extra);
    }
    return out;
}

std::string buildActionJson(
    const std::vector<std::string>& cmd,
    const std::vector<std::pair<std::string, std::string>>& params,
    bool itemsParams, const char* nextWindow) {
    std::string out = "{\"player\":0,\"cmd\":[";
    for (size_t i = 0; i < cmd.size(); ++i) {
        if (i > 0) out += ',';
        out += quoted(cmd[i]);
    }
    out += ']';
    if (!params.empty()) {
        out += ",\"params\":{";
        for (size_t i = 0; i < params.size(); ++i) {
            if (i > 0) out += ',';
            out += quoted(params[i].first) + ":" + quoted(params[i].second);
        }
        out += '}';
    }
    if (itemsParams) out += ",\"itemsParams\":\"params\"";
    if (nextWindow != nullptr && nextWindow[0] != '\0') {
        out += ",\"nextWindow\":" + quoted(nextWindow);
    }
    out += '}';
    return out;
}

std::string buildMenuItemJson(
    const std::string& text, const std::string& id, const std::string& node,
    uint32_t weight, const std::vector<std::string>& cmd,
    const std::string& menuParam, const std::string& windowJson) {
    const std::string action = buildActionJson(
        cmd, {{"menu", menuParam}}, true, nullptr);
    std::string out = "{\"text\":" + quoted(text) + ",\"id\":" + quoted(id) +
                      ",\"node\":" + quoted(node) +
                      ",\"weight\":" + std::to_string(weight) +
                      ",\"actions\":{\"go\":" + action + "}";
    if (!windowJson.empty()) out += ",\"window\":" + windowJson;
    out += "}";
    return out;
}

std::string buildHomeMenuItemJson(const std::string& text,
                                  const std::string& id,
                                  const std::string& menuParam) {
    return buildMenuItemJson(text, id, "home", 20, {"radios"}, menuParam,
                             "{\"menuStyle\":\"album\"}");
}

std::string buildStationMenuItemJson(const std::string& text,
                                     const std::string& id,
                                     const std::string& menuParam) {
    // LMS/XMLBrowser-Form fuer abspielbare Eintraege (Capture "Alle
    // Sender"): goAction "play", Stil itemplay, Typ audio, params mit
    // item_id; keine eigenen Aktionen (Basis fuehrt die Play-Aktion aus).
    return "{\"text\":" + quoted(text) +
           ",\"goAction\":\"play\",\"style\":\"itemplay\",\"type\":\"audio\""
           ",\"params\":{\"menu\":" +
           quoted(menuParam) + ",\"item_id\":" + quoted(id) +
           ",\"isContextMenu\":1,\"touchToPlay\":" + quoted(id) +
           ",\"touchToPlaySingle\":1}}";
}

std::string buildStationListBaseActionsJson(const std::string& query,
                                            const std::string& menuParam) {
    const std::vector<std::pair<std::string, std::string>> params = {
        {"menu", menuParam}};
    const std::string go = buildActionJson({query, "items"}, params, true,
                                           nullptr);
    const std::string play = buildActionJson(
        {query, "playlist", "play"}, params, true, "nowPlaying");
    const std::string add = buildActionJson({query, "playlist", "add"},
                                            params, true, nullptr);
    const std::string addHold = buildActionJson(
        {query, "playlist", "insert"}, params, true, nullptr);
    // "more" (Kontextmenue) wie LMS mit window.isContextMenu.
    std::string more = buildActionJson({"radio_favorite", "menu"}, params, true,
                                       nullptr);
    const size_t closePos = more.rfind('}');
    if (closePos != std::string::npos) {
        more.insert(closePos, ",\"window\":{\"isContextMenu\":1}");
    }
    std::string actions = "{\"go\":" + go + ",\"play\":" + play + ",\"add\":" + add +
           ",\"add-hold\":" + addHold + ",\"more\":" + more;
    for (char key='1'; key<='6'; ++key) {
        actions += std::string(",\"set-preset-") + key +
            "\":{\"player\":0,\"cmd\":[\"jivefavorites\",\"set_preset\",\"key:" +
            key + "\"],\"itemsParams\":\"params\"}";
    }
    return actions + "}";
}

std::string buildSlimBrowseData(uint32_t totalCount, uint32_t offset,
                                const std::string& title,
                                const std::string& baseActionsJson,
                                const std::string& windowJson,
                                const std::string& itemsJson) {
    std::string out = "{\"count\":" + std::to_string(totalCount);
    out += ",\"offset\":" + std::to_string(offset);
    if (!title.empty()) out += ",\"title\":" + quoted(title);
    if (!baseActionsJson.empty()) {
        out += ",\"base\":{\"actions\":" + baseActionsJson + "}";
    } else {
        out += ",\"base\":{}";
    }
    if (!windowJson.empty()) out += ",\"window\":" + windowJson;
    out.reserve(out.size()+itemsJson.size()+20);
    out += ",\"item_loop\":[";
    out += itemsJson;
    out += "]}";
    return out;
}

std::string buildMenuStatusData(const std::string& itemsJson,
                                const std::string& playerId) {
    // LMS notifyFromArray-Form (Capture Versuch 4): Das data-Feld ist
    // ein Array, kein Objekt: ["menustatus", [items], "add", playerId].
    // SqueezePlay erwartet data[2]=Items, data[3]=Direktive ("add"/
    // "remove"), data[4]=Spieler-ID (oder "all").
    return "[\"menustatus\",[" + itemsJson + "],\"add\"," +
           quoted(playerId.empty() ? "all" : playerId) + "]";
}

std::string buildDirectMenuData(uint32_t totalCount,
                                const std::string& itemsJson) {
    return "{\"count\":" + std::to_string(totalCount) +
           ",\"offset\":0,\"item_loop\":[" + itemsJson + "]}";
}

std::string buildMenuData() { return "{\"base\":{},\"item_loop\":[]}"; }

std::string buildEmptyData() { return "{}"; }

}  // namespace cometd
