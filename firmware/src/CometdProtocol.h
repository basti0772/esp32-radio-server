#pragma once

// Reine CometD/Bayeux- und Slim-Daten-Bausteine fuer den HTTP-Server auf
// Port 9000 (Etappe 3a: Boot-Pfad; Etappe 3c: Menue-/Playback-Daten).
// Belege: docs/PROTOCOL.md §10/§16 und LMS Slim/Web/Cometd.pm (handshake-/
// connect-/subscribe-Antwortformen sowie Ergebnis-Events gelesen).
// Die Extraktion arbeitet bewusst als begrenzte String-Suche auf den vom
// Radio gemessenen Nachrichtenformen (kein vollstaendiger JSON-Parser).
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cometd {

// --- Extraktion aus einer eingehenden Nachricht (Bayeux-JSON) ---
std::string extractChannel(const std::string& body);
std::string extractClientId(const std::string& body);
std::string extractResponseChannel(const std::string& body);
std::string extractSubscription(const std::string& body);
// Kanal aus data.unsubscribe einer /slim/unsubscribe-Nachricht, "" wenn fehlt.
std::string extractUnsubscribeChannel(const std::string& body);
// Roher id-Wert (Zahl oder String, inkl. Anfuehrungszeichen), "" wenn fehlt.
std::string extractJsonIdRaw(const std::string& body);
// Erstes Argument des inneren request-Arrays, z. B. "serverstatus".
std::string extractSlimCommand(const std::string& body);
// Alle Tokens des inneren request-Arrays (Etappe 3c): Zeichenketten
// unquotiert, Zahlen als Text; z. B. ["menu","0","100","direct:1"] fuer
// ["<playerid>",["menu",0,100,"direct:1"]]. Begrenzt (16 Tokens). false,
// wenn kein inneres Array gefunden wurde.
bool extractSlimTokens(const std::string& body,
                       std::vector<std::string>& tokensOut);
// Parameterwert ("key":"value" oder Zahl) aus dem request-Teil der
// Nachricht, z. B. menu=radio; "" wenn fehlt.
std::string extractSlimParam(const std::string& body, const char* key);

// --- Antwort-Events (jeweils ein JSON-Objekt ohne umgebendes Array) ---
std::string buildHandshakeResponse(const std::string& clientId,
                                   const std::string& idRaw);
std::string buildMetaConnectResponse(const std::string& channel,
                                     const std::string& clientId,
                                     const std::string& idRaw,
                                     uint32_t intervalMs = 0);
std::string buildMetaSubscribeResponse(const std::string& channel,
                                       const std::string& clientId,
                                       const std::string& idRaw,
                                       const std::string& subscription);
// Ack fuer /slim/subscribe und /slim/request (LMS-Form).
std::string buildSlimAckResponse(const std::string& channel,
                                 const std::string& clientId,
                                 const std::string& idRaw);
// Ergebnis-Event wie LMS handleRequest: {channel, id, data, ext:{priority}}.
std::string buildSlimDataEvent(const std::string& responseChannel,
                               const std::string& idRaw,
                               const std::string& dataJson);
std::string buildErrorEvent(const std::string& error);

std::string jsonEscape(const std::string& value);
std::string quoted(const std::string& value);  // "…" mit Escape

// --- Slim-Ergebnisdaten (3a-Minimum, s. docs/TEST_REPORT.md) ---
std::string buildServerStatusData(uint32_t playerCount,
                                  const std::string& playerEntryJson);
std::string buildFirmwareStatusData();  // immer firmwareUpgrade:0, keine URL!
// Spielerstatus: mode "stop"/"play" + isplaying nach Wiedergabezustand
// (Etappe 3b; playing=false haelt das 3a-Verhalten).
std::string buildPlayerStatusData(bool playerConnected, uint8_t volume,
                                  bool playing = false);
// 3c: wie oben, zusaetzlich current_title (Sender-/META-Titel),
// remote=1 bei laufender Internetradio-Wiedergabe (LMS statusQuery-Form),
// player_name (LMS/Capture-Form; SqueezePlay Player.lua uebernimmt den
// Namen daraus – ohne Feld bleibt der lokale Name "nil"/un gesetzt) und
// bei Wiedergabe eine item_loop mit dem aktuellen Titel (LMS-Form fuer
// das Now-Playing-Fenster "Aktueller Titel"). power=false (Radio per
// Power-Taste aus, Player.lua ['power','0']) erzwingt power:0 und
// stop/keine Wiedergabe (Hardwaretest 3c, D-034). paused=true (Radio
// Pause-Taste bzw. ['mode','stop'], Player.lua ['pause','1']) haelt
// bei laufender Playlist den Eintrag: mode "pause", playlist_tracks:1
// und item_loop wie bei Wiedergabe, aber isplaying:0/rate:0 – sonst
// zeigt SlimBrowser "Nichts" und Play kann nichts fortsetzen
// (Hardwaretest 3c, *plausibel* nach Player.lua-Transportform).
std::string buildPlayerStatusData(bool playerConnected, uint8_t volume,
                                  bool playing, const std::string& currentTitle,
                                  bool remote,
                                  const std::string& playerName = "",
                                  bool power = true,
                                  const std::string& playlistTimestamp = "",
                                  bool waitingToPlay = false,
                                  const std::string& itemAlbum = "",
                                    bool paused = false,
                                    const std::string& artist = "",
                                    const std::string& icon = "");
// True, wenn eine CometD-Nachricht das playerstatus-Abo des Radios ist
// (Kanal /slim/subscribe mit Kommando "status" bzw. Response-Kanal
// /slim/playerstatus/...). NUR Subscribes duerfen den Push-Kanal
// setzen: Ein gleichzeitiges ["status"]-Request auf /slim/request
// wuerde ihn sonst ueberschreiben, und die Pushes landeten am
// Player-Objekt vorbei (Wiedergabeliste leer, Hardwaretest 3c).
// Nur fuer eine nach ESP-Neustart fortgesetzte Streaming-Sitzung.
std::string resumePlayerChannel(const std::string& client, const std::string& mac);
bool isPlayerStatusSubscription(const std::string& channel,
                                const std::string& command,
                                const std::string& response);
std::string buildMenuData();

// --- SlimBrowse-Menuebausteine (Etappe 3c, docs/PROTOCOL.md §16) ---
// Action-Objekt: {"player":0,"cmd":[...],"params":{...},"itemsParams":
// "params","nextWindow":"..."} (Felder leer = weggelassen).
std::string buildActionJson(
    const std::vector<std::string>& cmd,
    const std::vector<std::pair<std::string, std::string>>& params,
    bool itemsParams, const char* nextWindow);
// Menue-Eintrag mit Go-Aktion (LMS-Form, Jive.pm internetRadioMenu/
// mainMenu): text/id/node/weight/actions.go{cmd,params}. windowJson leer
// = kein window-Feld. Hardwaretest 3c (*bestaetigt*, SqueezePlay
// SlimMenusApplet.lua): Ein Home-Eintrag mit id "radios" wird vom Radio
// ignoriert ("shown locally") – die Senderlisten muessen deshalb als
// node="radios"-Eintraege im direkten Menue erscheinen (LMS-TuneIn-Form).
std::string buildMenuItemJson(
    const std::string& text, const std::string& id, const std::string& node,
    uint32_t weight, const std::vector<std::string>& cmd,
    const std::string& menuParam, const std::string& windowJson);
// Hauptmenue-Eintrag Internetradio wie LMS (go -> radios, menu=radio,
// window menuStyle album).
std::string buildHomeMenuItemJson(const std::string& text,
                                  const std::string& id,
                                  const std::string& menuParam);
// Abspielbarer Sendereintrag exakt in LMS/XMLBrowser-Form (Versuch 4,
// "Alle Sender"): KEINE eigenen Aktionen, sondern goAction "play" +
// params (menu/item_id/...); Ausfuehrung ueber die Basis-Aktionen
// (itemsParams "params" fuehrt die Item-Params in die Play-Aktion ein).
std::string buildStationMenuItemJson(const std::string& text,
                                     const std::string& id,
                                     const std::string& menuParam);
// Basis-Aktionen einer Senderliste als Aktions-Map (LMS/XMLBrowser-Form:
// go/play/add/add-hold/more je {player,cmd,params,itemsParams}).
// Rueckgabe ist der Inhalt von "base":{"actions":<Rueckgabe>}.
std::string buildStationListBaseActionsJson(const std::string& query,
                                            const std::string& menuParam);
// SlimBrowse-Ergebnis: count/offset/title/base/window/item_loop.
// itemsJson ist die komma-getrennte Folge der Item-Objekte (ohne Klammern).
std::string buildSlimBrowseData(uint32_t totalCount, uint32_t offset,
                                const std::string& title,
                                const std::string& baseActionsJson,
                                const std::string& windowJson,
                                const std::string& itemsJson);
// menustatus-Push exakt in LMS-Form (Versuch 4): Die Daten sind ein
// Array ["menustatus", [items...], "add", playerId] – KEIN Objekt.
// playerId leer bedeutet "all" (LMS notifyFromArray mit _clientId).
std::string buildMenuStatusData(const std::string& itemsJson,
                                const std::string& playerId);
// Direktes Hauptmenue wie LMS menuQuery (direct:1): count/offset/
// item_loop, sonst nichts (Hardwaretest 3c: window/base loesten am
// Radio "nil" als Fenstertitel aus).
std::string buildDirectMenuData(uint32_t totalCount,
                                const std::string& itemsJson);
std::string buildEmptyData();

}  // namespace cometd
