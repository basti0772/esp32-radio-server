#include "RadioBrowserMenu.h"
#include "CometdProtocol.h"
#include "StreamUrl.h"
#include <cstring>

namespace rb {
namespace {
struct Choice { const char *menu, *label, *cmd, *arg; };
constexpr Choice choices[] = {
    {"rb.last", "Letzte Suche", nullptr, nullptr},
    {"rb.top", "Top-Sender", "RADIO:TOP?", nullptr},
    {"rb.de", "Deutschland", "RADIO:COUNTRY?", "DE"},
    {"rb.fr", "Frankreich", "RADIO:COUNTRY?", "FR"},
    {"rb.cm", "Kamerun", "RADIO:COUNTRY?", "CM"},
    {"rb.francais", "Französisch", "RADIO:LANGUAGE?", "french"},
    {"rb.jazz", "Jazz", "RADIO:TAG?", "jazz"}
};

std::string folder(const std::string& text, const std::string& menu) {
    return "{\"text\":"+cometd::quoted(text)+",\"actions\":{\"go\":"+
        cometd::buildActionJson({"radios","items"},{{"menu",menu}},false,nullptr)+"}}";
}
std::string note(const std::string& text) {
    return "{\"text\":"+cometd::quoted(text)+
           ",\"style\":\"itemNoAction\",\"action\":\"none\"}";
}
std::string message(const char* text) {
    return cometd::buildSlimBrowseData(1,0,"Radio Browser","","",note(text));
}
std::string idFor(uint32_t rev, unsigned i) {
    return "rb-"+std::to_string(rev)+"-"+std::to_string(i+1);
}
}  // namespace

char formatOf(const Station& s) {
    streamurl::ParsedUrl parsed;
    if (s.hls || !streamurl::parseStreamUrl(s.url,parsed) || parsed.hasUserinfo ||
        std::strstr(parsed.path,".m3u8") || std::strstr(parsed.path,".mp4")) return 0;
    if (!std::strcmp(s.codec,"MP3")) return 'm';
    if (!std::strcmp(s.codec,"AAC") || !std::strcmp(s.codec,"AAC+")) return 'a';
    return 0;
}

const Station* byId(const RadioBrowserClient& b, const std::string& id) {
    for (unsigned i=0; i<b.loaded(); ++i) {
        if (id==idFor(b.revision(),i)) {
            const Station* s=b.at(i);
            return s && formatOf(*s) ? s : nullptr;
        }
    }
    return nullptr;
}

std::string browse(RadioBrowserClient& b, const std::string& menu,
                   long offset, long count, bool busy, bool singleStep,
                   const std::string& search) {
    if (offset<0 || offset>long(kMenuSize+2)) return message("Ungültige Position");
    unsigned total=0;
    std::string items;
    // Das Fenster der Radio-Anfrage ist unabhängig von der API-Seite.
    auto append = [&](const std::string& item) {
        long i=total++;
        if (i<offset || (count>0 && i-offset>=count)) return;
        if (!items.empty()) items+=',';
        items+=item;
    };
    if (menu=="rb") {
        const auto go=cometd::buildActionJson({"radios","items"},
            {{"menu","rb.search"},{"search","__TAGGEDINPUT__"}},false,nullptr);
        append("{\"text\":\"Sender suchen\",\"input\":{\"title\":\"Sendername\"},"
               "\"actions\":{\"go\":"+go+"}}");
        for (const auto& c:choices) append(folder(c.label,c.menu));
        return cometd::buildSlimBrowseData(total,offset,"Radio Browser","","",items);
    }
    const char* cmd=nullptr;
    const char* arg=nullptr;
    std::string term;
    const std::string rev=std::to_string(b.revision());
    if (offset>0) cmd=nullptr; // Folgefenster derselben Radio-Liste
    else if (menu=="rb.search") {
        const auto first=search.find_first_not_of(' ');
        if (first==std::string::npos || search=="__TAGGEDINPUT__")
            return message("Bitte Sendernamen eingeben");
        if (search.size()>96) return message("Suchbegriff zu lang (max. 96 Byte)");
        for (unsigned char c:search)
            if (c<32 || c==127 || c=='"') return message("Ungültiges Zeichen im Sendernamen");
        term=search.substr(first,search.find_last_not_of(' ')-first+1);
        cmd="RADIO:SEARCH?";
        arg=term.c_str();
    }
    else if (menu=="rb.next."+rev) cmd="RADIO:NEXT?";
    else if (menu=="rb.prev."+rev) cmd="RADIO:PREV?";
    else {
        const Choice* selected=nullptr;
        for (const auto& c:choices) if (menu==c.menu) selected=&c;
        if (!selected) return message("Liste veraltet. Letzte Suche öffnen.");
        cmd=selected->cmd;
        arg=selected->arg;
    }
    if (cmd && offset==0) {
        if (busy) return message("Für neue Suche zuerst Pause drücken");
        char response[1600];
        const char* error=menu=="rb.next."+rev ? b.moveMenu(true) :
                          menu=="rb.prev."+rev ? b.moveMenu(false) :
                          b.command(cmd,arg,response);
        if (error && !std::strcmp(error,"DNS or TLS connect failed"))
            return message("Sichere Verbindung fehlgeschlagen (DNS/TLS)");
        if (error) return message(!std::strcmp(error,"No next page")
            ? "Keine weiteren Sender" : "Suche fehlgeschlagen. Bitte erneut versuchen.");
    }
    if (!b.revision()) return message("Zuerst eine Suche auswählen");
    if (!b.page().count) return message("Keine Treffer");
    const unsigned wanted=count>0 && count<long(kMenuSize)-offset
        ? unsigned(offset+count) : kMenuSize;
    bool fetched=cmd!=nullptr;
    while (!busy && b.loaded()<wanted && b.more()) {
        // Im Streaming-Betrieb nach jedem API-Block zur Hauptschleife.
        if (singleStep && fetched) return {};
        if (b.extend()) return message("Nachladen fehlgeschlagen. Letzte Suche öffnen.");
        fetched=true;
    }
    const auto current=std::to_string(b.revision());
    const unsigned visible=b.more() && !busy ? kMenuSize : b.loaded();
    items.reserve((b.loaded()>unsigned(offset) ? b.loaded()-offset : 0)*210);
    for (unsigned i=0; i<b.loaded(); ++i) {
        const Station& s=*b.at(i);
        if (!formatOf(s)) append(note(std::string(s.name)+" (nicht unterstützt)"));
        else append(cometd::buildStationMenuItemJson(s.name,idFor(b.revision(),i),"rb.last"));
    }
    total=visible;
    if (visible==kMenuSize && b.more()) append(folder("Weiter","rb.next."+current));
    else if (busy && b.more()) append(note("Zum Nachladen Pause drücken"));
    if (b.offset()) append(folder("Zurück","rb.prev."+current));
    return cometd::buildSlimBrowseData(total,offset,
        "Radio Browser · "+std::to_string(b.offset()+1)+"–"+
        std::to_string(b.offset()+visible),
        cometd::buildStationListBaseActionsJson("radios","rb.last"),
        "{\"windowStyle\":\"text_list\"}",items);
}
}  // namespace rb
