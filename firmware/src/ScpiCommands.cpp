#include "ScpiCommands.h"
#include "RadioBrowserMenu.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace {

constexpr int kErrCommand = -100;       // unbekannter Befehl
constexpr int kErrArgument = -101;      // Argument fehlt/ungueltig
constexpr int kErrRange = -102;         // Wert ausserhalb Bereich
constexpr int kErrInvalidUrl = -1001;   // URL nicht parsebar

void copyResp(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    std::strncpy(dst, src != nullptr ? src : "", cap - 1);
    dst[cap - 1] = '\0';
}

char upperChar(char c) {
    return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
}

// Kommando-Wort (bis zum ersten Leerzeichen oder Zeilenende) in out
// kopieren, in Grossbuchstaben. Gibt die Position des Arguments zurueck
// (nullptr, wenn kein Argument). Fuehrende Leerzeichen werden ueberlesen.
const char* extractCommand(const char* line, char* out, size_t outCap) {
    if (out == nullptr || outCap == 0) return nullptr;
    out[0] = '\0';
    if (line == nullptr) return nullptr;
    while (*line == ' ' || *line == '\t') ++line;
    size_t o = 0;
    while (line[o] != '\0' && line[o] != ' ' && line[o] != '\t' &&
           line[o] != '\r' && line[o] != '\n') {
        if (o + 1 < outCap) out[o] = upperChar(line[o]);
        ++o;
    }
    if (o >= outCap) o = outCap - 1;
    out[o] = '\0';
    const char* arg = line + o;
    while (*arg == ' ' || *arg == '\t') ++arg;
    return *arg != '\0' ? arg : nullptr;
}

// Argument aus Anfuehrungszeichen befreien: "..." -> Inhalt; sonst
// unveraendert (bis zum Zeilenende, CR/LF abgeschnitten).
void unquoteArgument(const char* arg, char* out, size_t outCap) {
    out[0] = '\0';
    if (arg == nullptr || outCap == 0) return;
    if (arg[0] == '"') {
        size_t o = 0;
        for (size_t i = 1; arg[i] != '\0' && arg[i] != '"' && arg[i] != '\r' &&
             arg[i] != '\n'; ++i) {
            if (o + 1 < outCap) out[o++] = arg[i];
        }
        out[o] = '\0';
        return;
    }
    size_t len = 0;
    while (arg[len] != '\0' && arg[len] != '\r' && arg[len] != '\n') ++len;
    while (len > 0 && (arg[len - 1] == ' ' || arg[len - 1] == '\t')) --len;
    const size_t copy = len < outCap - 1 ? len : outCap - 1;
    std::memcpy(out, arg, copy);
    out[copy] = '\0';
}

// Strikte Ganzzahl aus einem Token lesen. false bei Leerheit oder
// Nicht-Ziffern (Vorzeichen nur '-' am Anfang erlaubt).
bool parseIntStrict(const char* s, long& valueOut) {
    if (s == nullptr || s[0] == '\0') return false;
    bool negative = false;
    size_t i = 0;
    if (s[i] == '-') {
        negative = true;
        ++i;
    } else if (s[i] == '+') {
        ++i;
    }
    if (s[i] == '\0') return false;
    long v = 0;
    for (; s[i] != '\0'; ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
        if (v > 1000000) return false;
    }
    valueOut = negative ? -v : v;
    return true;
}

// Text sicher an eine begrenzte Antwort anhaengen (ohne Ueberlauf).
void appendLimited(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0 || src == nullptr) return;
    size_t len = 0;
    while (dst[len] != '\0') ++len;
    while (*src != '\0' && len + 1 < cap) dst[len++] = *src++;
    dst[len] = '\0';
}

void escapeQuotesForScpi(const char* in, char* out, size_t outCap) {
    size_t o = 0;
    for (size_t i = 0; in != nullptr && in[i] != '\0' && o + 1 < outCap; ++i) {
        out[o++] = in[i] == '"' ? '\'' : in[i];
    }
    if (outCap > 0) out[o] = '\0';
}

}  // namespace

void ScpiHandler::setOk(ScpiResult& out, const char* response) {
    out.ok = true;
    out.errorCode = 0;
    copyResp(out.response, sizeof(out.response), response);
    lastErrorCode_ = 0;
    lastErrorMessage_[0] = '\0';
}

void ScpiHandler::setError(ScpiResult& out, int code, const char* message) {
    out.ok = false;
    out.errorCode = code;
    char escaped[96];
    escapeQuotesForScpi(message, escaped, sizeof(escaped));
    std::snprintf(out.response, sizeof(out.response), "%d,\"%s\"", code,
                  escaped);
    lastErrorCode_ = code;
    std::strncpy(lastErrorMessage_, message != nullptr ? message : "",
                 sizeof(lastErrorMessage_) - 1);
    lastErrorMessage_[sizeof(lastErrorMessage_) - 1] = '\0';
}

void ScpiHandler::handle(const char* line, const ScpiStatus& status,
                         ScpiResult& out) {
    out = ScpiResult{};
    char cmd[32];
    const char* arg = extractCommand(line, cmd, sizeof(cmd));

    if (!std::strcmp(cmd,"NET:WIFI?")) {
        if (arg) setError(out,kErrArgument,"Unexpected argument");
        else setOk(out,status.wifiProfile);
        return;
    }
    const bool resetWifi=!std::strcmp(cmd,"NET:WIFI:DEFAULT");
    if (resetWifi || !std::strcmp(cmd,"NET:WIFI")) {
        wificonfig::Profile value{};
        if (resetWifi ? arg!=nullptr : !wificonfig::parse(arg,value))
            setError(out,kErrArgument,"Invalid WiFi arguments");
        else if (!status.stageWifi || !status.stageWifi(resetWifi ? nullptr : &value))
            setError(out,-1200,"WiFi storage unavailable or trial active");
        else setOk(out,"OK");
        wificonfig::wipe(&value,sizeof(value));
        return;
    }

    if (std::strcmp(cmd, "RADIO:PLAY") == 0) {
        long index = 0;
        if (!status.browser || !parseIntStrict(arg,index) || index < 1 ||
            static_cast<unsigned>(index) > status.browser->page().count) {
            setError(out,-1100,"Invalid station index");
        } else if (!status.playerConnected) {
            setError(out,-1100,"Player disconnected");
        } else if (!rb::formatOf(status.browser->page().rows[index-1])) {
            setError(out,-1100,"Unsupported station");
        } else {
            out.action = ScpiAction::kBrowserPlay;
            out.browserIndex = static_cast<unsigned>(index-1);
            setOk(out,"OK");
        }
        return;
    }
    if (std::strncmp(cmd, "RADIO:", 6) == 0) {
        const char* error = status.browser
            ? status.browser->command(cmd, arg, out.response,
                                      status.playback && status.playback->active())
            : "Radio Browser unavailable";
        if (error) setError(out, -1100, error);
        else {
            lastErrorCode_ = 0;
            lastErrorMessage_[0] = 0;
        }
        return;
    }

    if (cmd[0] == '\0') {
        setOk(out, "");  // leere Zeile: keine Antwort
        return;
    }

    if (std::strcmp(cmd, "*IDN?") == 0) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s,ESP32RadioServer,%s,0001",
                      status.deviceName, status.firmwareVersion);
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "*RST") == 0) {
        out.action = ScpiAction::kReset;
        setOk(out, "OK");  // Glue antwortet, dann ESP.restart()
        return;
    }
    if (std::strcmp(cmd, "SYST:ERR?") == 0) {
        // Parser-/Handlerfehler haben Vorrang, sonst der laufende
        // Wiedergabefehler des PlaybackControllers.
        if (lastErrorCode_ != 0) {
            char escaped[96];
            escapeQuotesForScpi(lastErrorMessage_, escaped, sizeof(escaped));
            std::snprintf(out.response, sizeof(out.response), "%d,\"%s\"",
                          lastErrorCode_, escaped);
            out.errorCode = lastErrorCode_;
            out.ok = false;
            return;
        }
        if (status.playback != nullptr &&
            status.playback->lastErrorCode() != playerror::kNone) {
            char escaped[96];
            escapeQuotesForScpi(status.playback->lastError(), escaped,
                                sizeof(escaped));
            std::snprintf(out.response, sizeof(out.response), "%d,\"%s\"",
                          status.playback->lastErrorCode(), escaped);
            out.errorCode = status.playback->lastErrorCode();
            out.ok = false;
            return;
        }
        setOk(out, "0,\"No error\"");
        return;
    }
    if (std::strcmp(cmd, "SYST:HEAP?") == 0) {
        char buf[80];
        std::snprintf(buf, sizeof(buf), "%u,%u,%u",
                      static_cast<unsigned>(status.heapFree),
                      static_cast<unsigned>(status.heapMinFree),
                      static_cast<unsigned>(status.heapMaxBlock));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "SYST:HEAP:MIN?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.heapMinFree));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "SYST:HEAP:MAXBLOCK?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.heapMaxBlock));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "SYST:UPT?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.uptimeSeconds));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "NET:IP?") == 0) {
        setOk(out, status.ip[0] != '\0' ? status.ip : "0.0.0.0");
        return;
    }
    if (std::strcmp(cmd, "NET:RSSI?") == 0) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(status.rssiDbm));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:CONN?") == 0) {
        setOk(out, status.playerConnected ? "1" : "0");
        return;
    }
    if (std::strcmp(cmd, "PLAY:STAT?") == 0) {
        // Erweiterte 3d-Zustandsnamen (IDLE/RESOLVING/.../ERROR).
        setOk(out, status.playback != nullptr
                       ? status.playback->extendedStateName()
                       : "IDLE");
        return;
    }
    // --- Etappe 3d.2/3d.3: Streaming-Diagnose + Moduswahl ---
    if (std::strcmp(cmd, "PLAY:MODE?") == 0) {
        setOk(out, status.playback != nullptr
                       ? streamresolver::streamModeName(
                             status.playback->station().streamMode)
                       : "AUTO");
        return;
    }
    if (std::strcmp(cmd, "PLAY:MODE") == 0) {
        if (arg == nullptr) {
            setError(out, kErrArgument, "Modus fehlt (AUTO|DIRECT|PROXY)");
            return;
        }
        char token[32];
        unquoteArgument(arg, token, sizeof(token));
        streamresolver::StreamMode mode = streamresolver::StreamMode::kAuto;
        if (!streamresolver::parseStreamMode(token, mode)) {
            setError(out, kErrArgument, "Modus muss AUTO, DIRECT oder PROXY sein");
            return;
        }
        out.streamMode = mode;
        out.action = ScpiAction::kSetMode;  // Glue fuehrt aus (main.cpp)
        setOk(out, "OK");
        return;
    }
    if (std::strcmp(cmd, "PLAY:FORMAT?") == 0) {
        const char* fmt = "unknown";
        if (status.playback != nullptr) {
            if (status.playback->resolvedFormat() !=
                streamresolver::AudioFormat::kUnknown) {
                fmt = streamresolver::formatName(
                    status.playback->resolvedFormat());
            } else {
                fmt = status.playback->currentFormat() == 'a' ? "aac" : "mp3";
            }
        }
        setOk(out, fmt);
        return;
    }
    if (std::strcmp(cmd, "PLAY:BITR?") == 0) {
        char buf[16];
        const uint32_t v = status.playback != nullptr
                               ? status.playback->resolvedBitrateKbps()
                               : 0;
        std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(v));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:TITLE?") == 0) {
        setOk(out, status.playback != nullptr ? status.playback->displayTitle()
                                              : "");
        return;
    }
    if (std::strcmp(cmd, "PLAY:ARTIST?") == 0) {
        setOk(out, status.playback != nullptr ? status.playback->metaArtist()
                                              : "");
        return;
    }
    if (std::strcmp(cmd, "PLAY:BUF?") == 0) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%u,%u",
                      static_cast<unsigned>(status.playback != nullptr
                                                ? status.playback->bufferUsedBytes()
                                                : 0),
                      static_cast<unsigned>(status.playback != nullptr
                                                ? status.playback->bufferCapacityBytes()
                                                : 0));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:BUF:SIZE?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.playback != nullptr
                                                ? status.playback->bufferCapacityBytes()
                                                : 0));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:RX?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%llu",
                      status.playback != nullptr
                          ? static_cast<unsigned long long>(status.playback->rxBytes())
                          : 0ULL);
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:TX?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%llu",
                      status.playback != nullptr
                          ? static_cast<unsigned long long>(status.playback->txBytes())
                          : 0ULL);
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:RECON?") == 0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.playback != nullptr
                                                ? status.playback->reconnectAttempts()
                                                : 0));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:URL:RES?") == 0) {
        const char* url = "";
        if (status.playback != nullptr) {
            url = status.playback->resolvedUrl()[0] != '\0'
                      ? status.playback->resolvedUrl()
                      : status.playback->station().url;
        }
        setOk(out, url);
        return;
    }
    if (std::strcmp(cmd, "PLAY:URL?") == 0) {
        setOk(out, status.playback != nullptr
                       ? status.playback->station().url
                       : "");
        return;
    }
    if (std::strcmp(cmd, "PLAY:URL") == 0) {
        if (arg == nullptr) {
            setError(out, kErrArgument, "URL fehlt");
            return;
        }
        char url[streamurl::kMaxUrl];
        unquoteArgument(arg, url, sizeof(url));
        streamurl::ParsedUrl parsed;
        if (!streamurl::parseStreamUrl(url, parsed)) {
            setError(out, kErrInvalidUrl, "Invalid URL");
            return;
        }
        std::strncpy(out.actionUrl, url, sizeof(out.actionUrl) - 1);
        out.actionUrl[sizeof(out.actionUrl) - 1] = '\0';
        out.action = ScpiAction::kSetUrl;
        setOk(out, "OK");
        return;
    }
    if (std::strcmp(cmd, "PLAY:START") == 0) {
        out.action = ScpiAction::kPlay;
        setOk(out, "OK");
        return;
    }
    if (std::strcmp(cmd, "PLAY:STOP") == 0) {
        out.action = ScpiAction::kStop;
        setOk(out, "OK");
        return;
    }
    if (std::strcmp(cmd, "PLAY:VOL?") == 0) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.volume));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "PLAY:VOL") == 0) {
        if (arg == nullptr) {
            setError(out, kErrArgument, "Volume fehlt");
            return;
        }
        char token[32];
        unquoteArgument(arg, token, sizeof(token));
        long value = 0;
        if (!parseIntStrict(token, value)) {
            setError(out, kErrArgument, "Volume ist keine Zahl");
            return;
        }
        if (value < 0 || value > 100) {
            setError(out, kErrRange, "Volume ausserhalb 0..100");
            return;
        }
        out.volume = static_cast<uint8_t>(value);
        out.action = ScpiAction::kSetVolume;
        setOk(out, "OK");
        return;
    }

    // --- Etappe 3c: Senderdatenbank (STAT:*) ---
    if (std::strcmp(cmd, "STAT:COUN?") == 0) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%u",
                      static_cast<unsigned>(status.stations != nullptr
                                                ? status.stations->count()
                                                : 0));
        setOk(out, buf);
        return;
    }
    if (std::strcmp(cmd, "STAT:LIST?") == 0) {
        // Format: <id>=<name>|<format>|<bitrate>|<fav0/1> getrennt von ';'.
        out.response[0] = '\0';
        if (status.stations != nullptr) {
            for (size_t i = 0; i < status.stations->count(); ++i) {
                const stationstore::StationEntry* e = status.stations->at(i);
                if (e == nullptr) continue;
                char entry[180];
                std::snprintf(entry, sizeof(entry), "%s=%s|%c|%u|%d", e->id,
                              e->name, e->format,
                              static_cast<unsigned>(e->bitrateKbps),
                              e->favorite ? 1 : 0);
                if (i > 0) {
                    if (std::strlen(out.response) + 1 >= sizeof(out.response) - 4) {
                        appendLimited(out.response, sizeof(out.response),
                                      ";TRUNCATED");
                        break;
                    }
                    appendLimited(out.response, sizeof(out.response), ";");
                }
                appendLimited(out.response, sizeof(out.response), entry);
            }
        }
        out.ok = true;
        out.errorCode = 0;
        lastErrorCode_ = 0;
        lastErrorMessage_[0] = '\0';
        return;
    }
    if (std::strcmp(cmd, "STAT:SEL?") == 0) {
        setOk(out, status.stations != nullptr ? status.stations->currentId()
                                               : "");
        return;
    }
    if (std::strcmp(cmd, "STAT:NAME?") == 0) {
        const char* name = "";
        if (status.playback != nullptr &&
            status.playback->station().name[0] != '\0') {
            name = status.playback->station().name;
        } else if (status.stations != nullptr &&
                   status.stations->current() != nullptr) {
            name = status.stations->current()->name;
        }
        setOk(out, name);
        return;
    }
    if (std::strcmp(cmd, "STAT:URL?") == 0) {
        setOk(out, status.playback != nullptr
                       ? status.playback->station().url
                       : "");
        return;
    }
    if (std::strcmp(cmd, "STAT:FAV:LIST?") == 0) {
        out.response[0] = '\0';
        if (status.stations != nullptr) {
            for (size_t i = 0; i < status.stations->favoriteCount(); ++i) {
                const stationstore::StationEntry* e =
                    status.stations->favoriteAt(i);
                if (e == nullptr) continue;
                if (i > 0) appendLimited(out.response, sizeof(out.response), ",");
                appendLimited(out.response, sizeof(out.response), e->id);
            }
        }
        out.ok = true;
        out.errorCode = 0;
        lastErrorCode_ = 0;
        lastErrorMessage_[0] = '\0';
        return;
    }
    if (std::strcmp(cmd, "STAT:REC:LIST?") == 0) {
        out.response[0] = '\0';
        if (status.stations != nullptr) {
            for (size_t i = 0; i < status.stations->recentCount(); ++i) {
                const stationstore::StationEntry* e =
                    status.stations->recentAt(i);
                if (e == nullptr) continue;
                if (i > 0) appendLimited(out.response, sizeof(out.response), ",");
                appendLimited(out.response, sizeof(out.response), e->id);
            }
        }
        out.ok = true;
        out.errorCode = 0;
        lastErrorCode_ = 0;
        lastErrorMessage_[0] = '\0';
        return;
    }
    if (std::strcmp(cmd, "STAT:SEL") == 0 ||
        std::strcmp(cmd, "STAT:FAV:ADD") == 0 ||
        std::strcmp(cmd, "STAT:FAV:DEL") == 0) {
        if (arg == nullptr) {
            setError(out, kErrArgument, "Sender-ID fehlt");
            return;
        }
        char id[stationstore::kMaxId];
        unquoteArgument(arg, id, sizeof(id));
        if (status.stations == nullptr ||
            status.stations->findById(id) == nullptr) {
            setError(out, kErrArgument, "Unbekannte Sender-ID");
            return;
        }
        std::strncpy(out.stationId, id, sizeof(out.stationId) - 1);
        out.stationId[sizeof(out.stationId) - 1] = '\0';
        out.action = std::strcmp(cmd, "STAT:SEL") == 0
                         ? ScpiAction::kSelectStation
                         : (std::strcmp(cmd, "STAT:FAV:ADD") == 0
                                ? ScpiAction::kFavAdd
                                : ScpiAction::kFavDel);
        setOk(out, "OK");  // Glue fuehrt die Mutation aus (main.cpp)
        return;
    }

    setError(out, kErrCommand, "Command error");
}
