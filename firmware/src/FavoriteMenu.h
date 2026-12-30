#pragma once
#include "CometdProtocol.h"
#include "StationStore.h"
#include "RadioBrowserMenu.h"
#include "StationDisplay.h"
#include <cstring>

namespace favorites {
inline std::string message(const char* label) {
    return cometd::buildSlimBrowseData(1,0,"Favoriten","","",
        "{\"style\":\"itemNoAction\",\"action\":\"none\",\"text\":"+
        cometd::quoted(label)+"}");
}

// Only resolve trusted local IDs or playable rows of the current search.
inline std::string handle(stationstore::StationStore& store,
                          const rb::RadioBrowserClient* browser,
                          const std::string& id, const std::string& action,
                          bool (*persist)()) {
    const bool online=id.compare(0,3,"rb-")==0;
    const auto* row=online && browser ? rb::byId(*browser,id) : nullptr;
    const auto* entry=online ? nullptr : store.findById(id.c_str());
    if (row) {
        if (std::strpbrk(row->url,"|\r\n")) return message("Ungültige Adresse");
        for (size_t i=0;i<store.count();++i) {
            if (store.at(i)->url==row->url) { entry=store.at(i); break; }
        }
    }
    if (!entry && !row) return message("Sender nicht mehr verfügbar");
    const bool marked=entry && entry->favorite;
    if (action=="menu") {
        const auto go=cometd::buildActionJson(
            {"radio_favorite",marked ? "remove" : "add"},{{"item_id",id}},
            false, nullptr);
        const char* label=marked ? "Aus Favoriten entfernen" : "Zu Favoriten hinzufügen";
        return cometd::buildSlimBrowseData(1,0,"Favoriten","","",
            "{\"text\":"+cometd::quoted(label)+",\"actions\":{\"go\":"+go+"}}");
    }
    if (action!="add" && action!="remove") return message("Ungültige Aktion");
    const bool add=action=="add";
    if (add==marked) return message(marked ? "Bereits gespeichert" : "Bereits entfernt");
    if (!persist) return message("Speichern nicht verfügbar");
    const auto previous=store.serialize();
    const bool dirty=store.dirty();
    char localId[stationstore::kMaxId]={};
    if (!entry) {
        char name[stationstore::kMaxName]={};
        size_t n=std::strlen(row->name);
        if (n>=sizeof(name)) {
            n=sizeof(name)-1;
            while (n && (static_cast<unsigned char>(row->name[n])&0xc0)==0x80) --n;
        }
        std::memcpy(name,row->name,n);
        if (!store.upsertCustom(name,row->url,rb::formatOf(*row),0,localId,sizeof(localId)))
            return message("Kein freier Senderplatz");
    }
    if (row && add)
        store.setDirectoryInfo(entry ? entry->id : localId,display::directoryInfo(*row),
                               row->bitrate,display::usableIcon(row->icon) ? row->icon : "");
    if (!store.setFavorite(entry ? entry->id : localId,add) || !persist()) {
        store.deserialize(previous.data(),previous.size());
        if (dirty) store.markDirty();
        return message("Speichern fehlgeschlagen");
    }
    return message(add ? "Favorit gespeichert" : "Favorit entfernt");
}
}
