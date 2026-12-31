#ifdef ARDUINO
#include "Config.h"
#endif
#if !defined(ARDUINO) || ENABLE_WEB_FRONTEND
#include "WebPage.h"

#include <cstdio>
#include <cstring>

namespace {

// String-Senke fuer buildWebPage/htmlEscape (Host-Tests, kleine
// Aufrufe). Die Firmware nutzt sie NICHT fuer die Statusseite
// (dort schreibt die Chunked-Senke des HttpServer direkt ins
// Socket, s. WebPage.h/D-050).
class StringSink final : public PageSink {
   public:
    std::string out;
    void write(const char* data, size_t len) override {
        out.append(data, len);
    }
};

void writeU32(PageSink& sink, uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(v));
    sink.write(buf);
}

void writeI32(PageSink& sink, int32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(v));
    sink.write(buf);
}

void writeU64(PageSink& sink, uint64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%llu",
                  static_cast<unsigned long long>(v));
    sink.write(buf);
}

}  // namespace

void PageSink::write(const char* text) {
    if (text == nullptr) return;
    write(text, std::strlen(text));
}

void PageSink::writeEscaped(const char* text) {
    if (text == nullptr) return;
    for (const char* p = text; *p != '\0'; ++p) {
        switch (*p) {
            case '&': write("&amp;"); break;
            case '<': write("&lt;"); break;
            case '>': write("&gt;"); break;
            case '"': write("&quot;"); break;
            case '\'': write("&#39;"); break;
            default: writeChar(*p); break;
        }
    }
}

std::string htmlEscape(const char* text) {
    StringSink sink;
    sink.writeEscaped(text);
    return sink.out;
}

std::string buildWebPage(const WebStatus& st) {
    StringSink sink;
    buildWebPageTo(st, sink);
    return sink.out;
}

void buildWebPageTo(const WebStatus& st, PageSink& page) {
    const char* selM = st.stationFormat == 'm' ? " selected" : "";
    const char* selA = st.stationFormat == 'a' ? " selected" : "";

    page.write("<!DOCTYPE html>\n<html lang=\"de\">\n<head>\n"
               "<meta charset=\"utf-8\">\n"
               "<meta name=\"viewport\" content=\"width=device-width, "
               "initial-scale=1\">\n"
               "<title>ESP32 Radio Server</title>\n"
               "<style>"
               "body{font-family:sans-serif;margin:1em;max-width:44em}"
               "table{border-collapse:collapse;margin-bottom:1em}"
               "td,th{border:1px solid #999;padding:.3em .6em;text-align:left}"
               "input[type=text]{width:32em;max-width:90%}"
               "label{display:block;margin-top:.6em}"
               "button{margin:.4em .3em .4em 0;padding:.4em 1em}"
               "</style>\n</head>\n<body>\n"
               "<h1>ESP32 Radio Server</h1>\n");

    page.write("<h2>Status</h2>\n<table>\n");
    page.write("<tr><th>Player verbunden</th><td>");
    page.write(st.playerConnected ? "ja" : "nein");
    page.write("</td></tr>\n");
    page.write("<tr><th>Playername</th><td>");
    page.writeEscaped(st.playerName[0] != '\0' ? st.playerName
                                               : "(kein Spieler)");
    page.write("</td></tr>\n");
    page.write("<tr><th>Wiedergabestatus</th><td>");
    page.writeEscaped(st.playStateName);
    page.write("</td></tr>\n");
    page.write("<tr><th>Sender</th><td>");
    page.writeEscaped(st.stationName[0] != '\0' ? st.stationName : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Stream-URL</th><td>");
    page.writeEscaped(st.stationUrl);
    page.write("</td></tr>\n");
    page.write("<tr><th>Format / Bitrate</th><td>");
    page.writeChar(st.stationFormat == 'a' ? 'a' : 'm');
    page.write(" / ");
    writeU32(page, st.stationBitrateKbps);
    page.write(" kbit/s</td></tr>\n");
    page.write("<tr><th>Aktueller Titel (META)</th><td>");
    page.writeEscaped(st.metaTitle != nullptr && st.metaTitle[0] != '\0'
                          ? st.metaTitle
                          : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Interpret</th><td>");
    page.writeEscaped(st.metaArtist != nullptr && st.metaArtist[0] != '\0'
                          ? st.metaArtist
                          : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Streaming-Modus</th><td>");
    page.writeEscaped(st.streamMode != nullptr ? st.streamMode : "AUTO");
    page.write(" (effektiv: ");
    page.writeEscaped(st.effectiveMode != nullptr ? st.effectiveMode
                                                  : "DIRECT");
    page.write(")</td></tr>\n");
    page.write("<tr><th>Aufgeloeste URL</th><td>");
    page.writeEscaped(st.resolvedUrl != nullptr && st.resolvedUrl[0] != '\0'
                          ? st.resolvedUrl
                          : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Format (aufgeloest)</th><td>");
    page.writeEscaped(st.resolvedFormat != nullptr ? st.resolvedFormat
                                                   : "unknown");
    page.write(" / ");
    writeU32(page, st.resolvedBitrateKbps);
    page.write(" kbit/s");
    if (st.contentType != nullptr && st.contentType[0] != '\0') {
        page.write(" (");
        page.writeEscaped(st.contentType);
        page.write(")");
    }
    page.write("</td></tr>\n");
    page.write("<tr><th>Puffer (Proxy)</th><td>");
    writeU32(page, st.bufferUsedBytes);
    page.write(" / ");
    writeU32(page, st.bufferCapacityBytes);
    page.write(" Byte</td></tr>\n");
    page.write("<tr><th>Empfangen / Gesendet</th><td>");
    writeU64(page, st.rxBytes);
    page.write(" / ");
    writeU64(page, st.txBytes);
    page.write(" Byte</td></tr>\n");
    page.write("<tr><th>Wiederverbindungen</th><td>");
    writeU32(page, st.reconnects);
    page.write("</td></tr>\n");
    page.write("<tr><th>Letzter Stream-Status</th><td>");
    page.writeEscaped(st.lastStatus != nullptr && st.lastStatus[0] != '\0'
                          ? st.lastStatus
                          : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Letzter Fehler</th><td>");
    page.writeEscaped(st.lastError != nullptr && st.lastError[0] != '\0'
                          ? st.lastError
                          : "-");
    page.write("</td></tr>\n");
    page.write("<tr><th>Lautstaerke</th><td>");
    writeU32(page, st.volume);
    page.write("</td></tr>\n");
    page.write("<tr><th>Freier Heap</th><td>");
    writeU32(page, st.heapFree);
    page.write(" Byte</td></tr>\n");
    page.write("<tr><th>Min. freier Heap</th><td>");
    writeU32(page, st.heapMinFree);
    page.write(" Byte</td></tr>\n");
    page.write("<tr><th>Groesster freier Block</th><td>");
    writeU32(page, st.heapMaxBlock);
    page.write(" Byte</td></tr>\n");
    page.write("<tr><th>WLAN-Signalstaerke</th><td>");
    writeI32(page, st.rssiDbm);
    page.write(" dBm</td></tr>\n");
    page.write("<tr><th>IP-Adresse</th><td>");
    page.writeEscaped(st.ip);
    page.write("</td></tr>\n");
    page.write("<tr><th>Betriebsdauer</th><td>");
    writeU32(page, st.uptimeSeconds);
    page.write(" s</td></tr>\n");
    page.write("<tr><th>Firmware</th><td>");
    page.writeEscaped(st.firmwareVersion);
    page.write("</td></tr>\n");
    page.write("</table>\n");

    page.write("<h2>Wiedergabe</h2>\n"
               "<form method=\"get\" action=\"/\">\n"
               "<label>Stream-URL "
               "<input type=\"text\" name=\"url\" value=\"");
    page.writeEscaped(st.stationUrl);
    page.write("\"></label>\n"
               "<label>Sendername "
               "<input type=\"text\" name=\"name\" value=\"");
    page.writeEscaped(st.stationName);
    page.write("\"></label>\n"
               "<label>Audioformat "
               "<select name=\"format\">"
               "<option value=\"m\"");
    page.write(selM);
    page.write(">MP3 (m)</option>"
               "<option value=\"a\"");
    page.write(selA);
    page.write(">AAC-ADTS (a)</option>"
               "</select></label>\n"
               "<label>Streaming-Modus "
               "<select name=\"mode\">"
               "<option value=\"AUTO\"");
    if (st.streamMode != nullptr && std::strcmp(st.streamMode, "AUTO") == 0) {
        page.write(" selected");
    }
    page.write(">Automatisch (HTTPS via Proxy)</option>"
               "<option value=\"DIRECT\"");
    if (st.streamMode != nullptr &&
        std::strcmp(st.streamMode, "DIRECT") == 0) {
        page.write(" selected");
    }
    page.write(">Direkt</option>"
               "<option value=\"PROXY\"");
    if (st.streamMode != nullptr &&
        std::strcmp(st.streamMode, "PROXY") == 0) {
        page.write(" selected");
    }
    page.write(">Proxy (ESP32)</option>"
               "</select></label>\n"
               "<label>Bitrate (kbit/s, 0 = unbekannt) "
               "<input type=\"number\" name=\"bitrate\" min=\"0\" max=\"1024\" "
               "value=\"");
    writeU32(page, st.stationBitrateKbps);
    page.write("\"></label>\n"
               "<button type=\"submit\" name=\"action\" value=\"set\">Sender "
               "setzen</button>"
               "<button type=\"submit\" name=\"action\" value=\"play\">Play"
               "</button>"
               "<button type=\"submit\" name=\"action\" value=\"restart\">"
               "Restart"
               "</button>"
               "<button type=\"submit\" name=\"action\" value=\"stop\">Stop"
               "</button>\n"
               "</form>\n");

    page.write("<form method=\"get\" action=\"/\">\n"
               "<label>Lautstaerke (0-100) "
               "<input type=\"range\" name=\"vol\" min=\"0\" max=\"100\" "
               "value=\"");
    writeU32(page, st.volume);
    page.write("\"> ");
    writeU32(page, st.volume);
    page.write("</label>\n"
               "<button type=\"submit\" name=\"action\" value=\"volume\">"
               "Lautstaerke setzen</button>\n"
               "</form>\n");

    // Etappe 3c: Senderliste mit Play/Favorit-Aktionen und MRU-Liste.
    if (st.stations != nullptr) {
        page.write("<h2>Senderliste</h2>\n<table>\n");
        page.write("<tr><th>Sender</th><th>Format</th><th>Bitrate</th>"
                   "<th>Favorit</th><th>Aktion</th></tr>\n");
        for (size_t i = 0; i < st.stations->count(); ++i) {
            const stationstore::StationEntry* e = st.stations->at(i);
            if (e == nullptr) continue;
            const bool isCurrent =
                std::strcmp(e->id, st.stations->currentId()) == 0;
            page.write("<tr><td>");
            page.writeEscaped(e->name);
            if (isCurrent) page.write(" <b>(aktuell)</b>");
            page.write("</td><td>");
            page.writeChar(e->format == 'a' ? 'a' : 'm');
            page.write("</td><td>");
            writeU32(page, e->bitrateKbps);
            page.write("</td><td>");
            page.write(e->favorite ? "ja" : "nein");
            page.write("</td><td>"
                       "<form method=\"get\" action=\"/\" "
                       "style=\"display:inline\">"
                       "<input type=\"hidden\" name=\"station\" value=\"");
            page.writeEscaped(e->id);
            page.write("\">"
                       "<button type=\"submit\" name=\"action\" "
                       "value=\"station\">"
                       "Play</button></form> "
                       "<form method=\"get\" action=\"/\" "
                       "style=\"display:inline\">"
                       "<input type=\"hidden\" name=\"station\" value=\"");
            page.writeEscaped(e->id);
            page.write("\">");
            if (e->favorite) {
                page.write("<button type=\"submit\" name=\"action\" "
                           "value=\"favdel\">Favorit entfernen</button>");
            } else {
                page.write("<button type=\"submit\" name=\"action\" "
                           "value=\"favadd\">Favorit hinzufuegen</button>");
            }
            page.write("</form></td></tr>\n");
        }
        page.write("</table>\n");

        page.write("<h3>Zuletzt gespielt</h3>\n");
        if (st.stations->recentCount() == 0) {
            page.write("<p>noch kein Sender gespielt</p>\n");
        } else {
            page.write("<ol>\n");
            for (size_t i = 0; i < st.stations->recentCount(); ++i) {
                const stationstore::StationEntry* e =
                    st.stations->recentAt(i);
                if (e == nullptr) continue;
                page.write("<li>");
                page.writeEscaped(e->name);
                page.write(" ");
                page.write("<form method=\"get\" action=\"/\" "
                           "style=\"display:inline\">"
                           "<input type=\"hidden\" name=\"station\" "
                           "value=\"");
                page.writeEscaped(e->id);
                page.write("\"><button type=\"submit\" name=\"action\" "
                           "value=\"station\">Play</button></form></li>\n");
            }
            page.write("</ol>\n");
        }
    }

    page.write("</body>\n</html>\n");
}

#endif
