// ESP32 Radio Server – Etappe 4d
// Ziel: Das Logitech Squeezebox Radio findet diesen Server per UDP-Discovery,
// baut eine SlimProto-TCP-Verbindung auf (HELO/Init/Heartbeat wie 3a) und
// spielt Internetradio im Direkt-Streaming (das Radio holt den Stream
// selbst; der ESP32 steuert nur, s. docs/STREAMING_ARCHITECTURE.md).
// Senderauswahl aus dem Radio-Menue selbst (CometD/SlimBrowse), dazu
// Weboberflaeche (GET /) und serielle SCPI-Diagnose (docs/SCPI_COMMANDS.md).
// Die Senderdatenbank (Favoriten/MRU/aktueller Sender) persistiert in NVS.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>

#include <cstring>
#include <string>

#include "Config.h"
#include <esp_heap_caps.h>
#include "DiscoveryServer.h"
#include "HttpServer.h"
#include "Logger.h"
#include "ScpiCommands.h"
#include "WebAccess.h"
#include "WebPolicy.h"
#if __has_include("Secrets.h")
#include "Secrets.h"
#else
#include "Secrets.example.h"
#endif
#include "SlimProtoServer.h"
#include "StationStore.h"
#include "WifiManager.h"

// loopTask-Stack auf 32 KB (Arduino-Standard: 8 KB). Der 3d-Resolver-
// Aufrufpfad im HTTP-/SCPI-Kontext (Play aus dem Radio-Menue) sprengte
// den 8-KB-Stack (Stack-Canary-Panic, 2026-12-13, Backtrace:
// ResolverSession::begin -> canonicalKey -> std::string); der
// TLS-Handshake im HTTPS-Fetch sprengte auch 16 KB (Double exception
// im PSA-Crypto-Pfad, H3-Hardwaretest 2026-12-13). Siehe
// docs/MEMORY_USAGE.md.
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

namespace {

WifiManager wifi;
// Bei einem abgebrochenen Testboot bleibt das letzte funktionierende
// Profil erhalten. Die Zeiger in WifiManager gelten bis zum Neustart.
wificonfig::Profile wifiData{};
const char* wifiState="DEFAULT";
bool wifiTrial=false;
const char* trialResult="NONE";
uint32_t trialStart=0;

bool stageWifi(const wificonfig::Profile* value) {
    if (wifiTrial) return false;
    Preferences prefs;
    if (!prefs.begin("radio-wifi",false)) return false;
    const bool ok=value ?
        prefs.putBytes("trial1",value,sizeof(*value))==sizeof(*value) :
        prefs.clear();  // eigener Namespace, keine Sender oder Favoriten
    prefs.end();
    if (ok) wifiState=value ? "PENDING" : "DEFAULT_PENDING";
    return ok;
}

void beginWifi() {
    Preferences prefs;
    bool saved=false;
    if (prefs.begin("radio-wifi",false)) {
        auto load=[&](const char* key) {
            return prefs.isKey(key) && prefs.getBytesLength(key)==sizeof(wifiData) &&
                prefs.getBytes(key,&wifiData,sizeof(wifiData))==sizeof(wifiData) &&
                wificonfig::valid(wifiData);
        };
        wifiTrial=load("trial1") && prefs.remove("trial1");
        if (wifiTrial) {
            trialResult="TESTING";
            prefs.putBool("failed",true);
        } else if (prefs.getBool("failed",false)) trialResult="FAILED";
        saved=wifiTrial || load("active1");
        prefs.end();
    }
    if (saved) {
        wifiState=wifiTrial ? "TESTING" : "SAVED";
        wifi.begin(wifiData.ssid,wifiData.password);
        trialStart=millis();
    } else {
        wificonfig::wipe(&wifiData,sizeof(wifiData));
        wifi.begin(secrets::kWifiSsid,secrets::kWifiPassword);
    }
}

void pollWifiTrial() {
    if (!wifiTrial) return;
    if (wifi.connected() && WiFi.localIP()!=IPAddress(0,0,0,0) &&
        WiFi.SSID()==wifiData.ssid) {
        Preferences prefs;
        const bool ok=prefs.begin("radio-wifi",false) &&
            prefs.putBytes("active1",&wifiData,sizeof(wifiData))==sizeof(wifiData);
        if (ok) prefs.remove("failed");
        trialResult=ok ? "PASSED" : "SAVE_FAILED";
        prefs.end();
        wifiTrial=false;
        wifiState=ok ? "SAVED" : "SAVE_FAILED";
        LOGI("WIFI","Profilstatus %s",wifiState);
    } else if (millis()-trialStart>=40000u) {
        LOGW("WIFI","Profiltest fehlgeschlagen, Neustart mit bisherigem Profil");
        ESP.restart();
    }
}
DiscoveryServer discoveryServer;
SlimProtoServer slimprotoServer;
HttpServer httpServer;
stationstore::StationStore stationStore;  // Etappe 3c: Senderdatenbank

// --- Persistenz der Senderdatenbank in NVS (Etappe 3c, D-031) ---
// Read old chunked records until a complete snapshot has been written.

bool loadStationsFromNvs() {
    Preferences prefs;
    if (!prefs.begin("stations", true)) return false;
    if (prefs.isKey("snapshot")) {
        const auto size=prefs.getBytesLength("snapshot");
        if (!size || size>20480) return false;
        std::string text(size,'\0');
        if (prefs.getBytes("snapshot",&text[0],size)!=size) return false;
        return stationStore.deserialize(text.data(),size);
    }
    const uint32_t chunks = prefs.getUInt("nchunks", 0);
    if (chunks == 0 || chunks > 64) {
        prefs.end();
        return false;
    }
    std::string text;
    for (uint32_t i = 0; i < chunks; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "c%u", static_cast<unsigned>(i));
        const String part = prefs.getString(key, "");
        text += part.c_str();
    }
    prefs.end();
    return stationStore.deserialize(text.c_str(), text.size());
}

bool saveStationsToNvs() {
    const std::string text = stationStore.serialize();
    Preferences prefs;
    if (!prefs.begin("stations", false) ||
        prefs.putBytes("snapshot",text.data(),text.size())!=text.size()) {
        LOGW("SYSTEM", "NVS-Speichern der Senderdatenbank fehlgeschlagen");
        return false;
    }
    prefs.end();
    stationStore.clearDirty();
    LOGI("SYSTEM", "Senderdatenbank in NVS gespeichert (%u Bytes)",
         static_cast<unsigned>(text.size()));
    return true;
}

void maybeSaveStations() {
    static uint32_t lastFailure=0;
    if (stationStore.dirty() && (!lastFailure || millis()-lastFailure>=30000))
        lastFailure=saveStationsToNvs() ? 0 : millis();
}

enum class AppState : uint8_t {
    kBoot = 0,
    kWifiConnecting,
    kWifiConnected,
    kServerReady,
    kDiscoveryReceived,
    kClientConnected,
    kHeloReceived,
    kClientInitialized,
    kClientDisconnected,
};

const char* stateName(AppState s) {
    switch (s) {
        case AppState::kBoot: return "BOOT";
        case AppState::kWifiConnecting: return "WIFI_CONNECTING";
        case AppState::kWifiConnected: return "WIFI_CONNECTED";
        case AppState::kServerReady: return "SERVER_READY";
        case AppState::kDiscoveryReceived: return "DISCOVERY_RECEIVED";
        case AppState::kClientConnected: return "CLIENT_CONNECTED";
        case AppState::kHeloReceived: return "HELO_RECEIVED";
        case AppState::kClientInitialized: return "CLIENT_INITIALIZED";
        case AppState::kClientDisconnected: return "CLIENT_DISCONNECTED";
    }
    return "?";
}

AppState currentState_ = AppState::kBoot;
uint32_t lastStatusLogMs_ = 0;
bool wasClientConnected_ = false;

// Serielle SCPI-Diagnose (Etappe 3b): begrenzte Zeilenlaenge, Antworten
// als Klartextzeilen auf derselben Serial-Schnittstelle wie die Logs.
ScpiHandler scpiHandler;
char scpiLine_[config::kScpiLineCap] = {0};
size_t scpiLen_ = 0;
bool scpiOverflow_ = false;

rb::RadioBrowserClient& radioBrowser() {
    return rb::deviceClient([] { slimprotoServer.releaseTlsBuffers(); });
}

ScpiStatus buildScpiStatus() {
    ScpiStatus st;
    st.wifiProfile=wifiState;
    st.stageWifi=stageWifi;
    st.browser = &radioBrowser();
    const PlayerSession& session = slimprotoServer.session();
    st.playback = &slimprotoServer.playback();
    st.stations = &stationStore;
    st.playerConnected = session.initialized();
    st.volume = session.volume();
    const String ipStr = wifi.connected() ? wifi.ip().toString() : "0.0.0.0";
    std::strncpy(st.ip, ipStr.c_str(), sizeof(st.ip) - 1);
    st.rssiDbm = wifi.rssi();
    st.heapFree = ESP.getFreeHeap();
    st.heapMinFree = ESP.getMinFreeHeap();
    st.heapMaxBlock = ESP.getMaxAllocHeap();
    st.uptimeSeconds = millis() / 1000;
    st.firmwareVersion = config::kFirmwareVersion;
    st.deviceName = config::kServerName;
    return st;
}

void executeScpiAction(const ScpiResult& result) {
    switch (result.action) {
        case ScpiAction::kBrowserPlay:
            slimprotoServer.playBrowserStation(radioBrowser().page().rows[result.browserIndex]);
            break;
        case ScpiAction::kPlay:
            slimprotoServer.play();
            break;
        case ScpiAction::kStop:
            slimprotoServer.stopPlayback();
            break;
        case ScpiAction::kSetVolume:
            slimprotoServer.setVolume(result.volume);
            break;
        case ScpiAction::kSetUrl:
            if (slimprotoServer.configureStation(
                    nullptr, result.actionUrl, 0,
                    slimprotoServer.playback().station().bitrateKbps)) {
                char customId[stationstore::kMaxId] = {0};
                if (stationStore.upsertCustom(nullptr, result.actionUrl, 0, 0,
                                              customId, sizeof(customId))) {
                    stationStore.setCurrent(customId);
                }
            }
            break;
        case ScpiAction::kSelectStation:
            slimprotoServer.selectStation(result.stationId);
            break;
        case ScpiAction::kFavAdd:
            stationStore.setFavorite(result.stationId, true);
            break;
        case ScpiAction::kFavDel:
            stationStore.setFavorite(result.stationId, false);
            break;
        case ScpiAction::kSetMode:
            slimprotoServer.setStreamMode(result.streamMode);
            break;
        case ScpiAction::kReset:
            delay(50);  // Antwort wurde bereits ausgegeben
            ESP.restart();
            break;
        case ScpiAction::kNone:
            break;
    }
}

void dispatchScpi(const char* line, ScpiResult& result) {
    scpiHandler.handle(line,buildScpiStatus(),result);
}

#if ENABLE_WEB_FRONTEND
struct PendingWeb {
    ScpiAction action=ScpiAction::kNone;
    uint8_t volume=0;
    char id[stationstore::kMaxId]={};
} pendingWeb;

void runPendingWeb() {
    if(pendingWeb.action==ScpiAction::kNone) return;
    ScpiResult result;
    result.action=pendingWeb.action;
    result.volume=pendingWeb.volume;
    memcpy(result.stationId,pendingWeb.id,sizeof pendingWeb.id);
    pendingWeb={};
    executeScpiAction(result);
}

#endif
// USB only. Encode arbitrary names so they cannot inject protocol lines.
void printName(const char* name) {
    char hex[65]{};
    for (size_t i=0; i<32 && name[i]; ++i)
        snprintf(hex+2*i,3,"%02X",unsigned(static_cast<uint8_t>(name[i])));
    Serial.println(hex);
}
bool usbWifi(const char* cmd) {
    static bool scanning=false;
    if (!strcasecmp(cmd,"SYST:STACK?")) {
        const unsigned total = getArduinoLoopTaskStackSize();
        const unsigned reserve = uxTaskGetStackHighWaterMark(nullptr);
        Serial.printf("%u,%u,%u\r\n", total, reserve, total - reserve);
    } else if (!strcasecmp(cmd,"SYST:PSRAM?")) {
        Serial.printf("%u,%u\r\n", unsigned(ESP.getPsramSize()), unsigned(ESP.getFreePsram()));
    } else if (!strcasecmp(cmd,"SYST:HEAP:DEFAULT?")) {
        Serial.printf("%u,%u,%u\r\n", unsigned(heap_caps_get_free_size(MALLOC_CAP_DEFAULT)),
                      unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT)),
                      unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT)));
    } else if (!strcasecmp(cmd,"SYST:BUILD?")) {
        Serial.printf("%u,%u\r\n", unsigned(ENABLE_WEB_FRONTEND), unsigned(config::kProxyBufferBytes));
    } else if (!strcasecmp(cmd,"NET:SSID?")) {
        Serial.print("SSID,");
        printName(wifi.configured());
    } else if (!strcasecmp(cmd,"NET:MAC?")) {
        Serial.println(WiFi.macAddress());
    } else if (!strcasecmp(cmd,"NET:RESULT?")) {
        Serial.println(trialResult);
    } else if (!strcasecmp(cmd,"NET:SCAN?")) {
        if (!scanning) {
            if (wifiTrial || WiFi.scanNetworks(true)!=WIFI_SCAN_RUNNING) {
                Serial.println("-1201,\"Scan unavailable\"");
                return true;
            }
            scanning=true;
        }
        Serial.println("SCANNING");
    } else if (!strcasecmp(cmd,"NET:SCAN:READ?")) {
        const int n=WiFi.scanComplete();
        if (!scanning || n==WIFI_SCAN_FAILED) {
            scanning=false;
            Serial.println("-1201,\"Scan unavailable\"");
        } else if (n==WIFI_SCAN_RUNNING) Serial.println("SCANNING");
        else {
            for (int i=0;i<n && i<32;++i) {
                Serial.printf("AP,%d,",int(WiFi.RSSI(i)));
                printName(WiFi.SSID(i).c_str());
            }
            WiFi.scanDelete();
            scanning=false;
            Serial.println("END");
        }
    } else return false;
    return true;
}

void pollScpi() {
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (scpiOverflow_) {
                wificonfig::wipe(scpiLine_,sizeof(scpiLine_));
                Serial.println("-101,\"Line too long\"");
                scpiOverflow_ = false;
                scpiLen_ = 0;
                continue;
            }
            if (scpiLen_ == 0) continue;  // Leerzeile / CRLF-Rest
            scpiLine_[scpiLen_] = '\0';
            if(usbWifi(scpiLine_) || api::access.usb(scpiLine_)) {
                wificonfig::wipe(scpiLine_,sizeof(scpiLine_));
                scpiLen_=0;
                continue;
            }
            ScpiResult result;
            dispatchScpi(scpiLine_,result);
            wificonfig::wipe(scpiLine_,sizeof(scpiLine_));
            if (result.response[0] != '\0') Serial.println(result.response);
            executeScpiAction(result);
            scpiLen_ = 0;
            continue;
        }
        if (c!='\0' && scpiLen_ + 1 < sizeof(scpiLine_)) {
            scpiLine_[scpiLen_++] = c;
        } else {
            scpiOverflow_ = true;  // bis zum Zeilenende verwerfen
        }
    }
}

AppState computeState(uint32_t nowMs) {
    if (!wifi.connected()) {
        return wifi.everConnected() ? AppState::kWifiConnecting
                                     : AppState::kBoot;
    }
    const PlayerSession& session = slimprotoServer.session();
    if (session.initialized()) return AppState::kClientInitialized;
    if (session.state() == PlayerState::kHeloReceived) {
        return AppState::kHeloReceived;
    }
    if (slimprotoServer.clientConnected()) {
        return AppState::kClientConnected;
    }
    if (session.state() == PlayerState::kDisconnected && wasClientConnected_) {
        return AppState::kClientDisconnected;
    }
    if (discoveryServer.hasRequest() && nowMs - discoveryServer.lastRequestMs() < 3000) {
        return AppState::kDiscoveryReceived;
    }
    if (!wifi.everConnected()) return AppState::kWifiConnecting;
    return AppState::kServerReady;
}

void updateState(uint32_t nowMs) {
    if (slimprotoServer.clientConnected()) wasClientConnected_ = true;
    const AppState next = computeState(nowMs);
    if (next != currentState_) {
        LOGI("SYSTEM", "State %s -> %s", stateName(currentState_),
             stateName(next));
        currentState_ = next;
        if (next == AppState::kClientDisconnected) wasClientConnected_ = false;
    }
}

void periodicStatusLog(uint32_t nowMs) {
    if (nowMs - lastStatusLogMs_ < 5000) return;
    lastStatusLogMs_ = nowMs;
    const bool conn = wifi.connected();
    LOGI("SYSTEM",
         "Free heap: %u bytes, min: %u bytes | WLAN %s RSSI %d dBm IP %s",
         static_cast<unsigned>(ESP.getFreeHeap()),
         static_cast<unsigned>(ESP.getMinFreeHeap()),
         conn ? "connected" : "down",
         static_cast<int>(wifi.rssi()),
         conn ? wifi.ip().toString().c_str() : "-");
    LOGI("SYSTEM",
         "Discovery requests: %u | SlimProto RX/TX frames: %u/%u, "
         "disconnects: %u | HTTP requests: %u",
         static_cast<unsigned>(discoveryServer.requestCount()),
         static_cast<unsigned>(slimprotoServer.session().framesReceived()),
         static_cast<unsigned>(slimprotoServer.session().framesSent()),
         static_cast<unsigned>(slimprotoServer.session().disconnects()),
         static_cast<unsigned>(httpServer.requestCount()));
    LOGI("SYSTEM", "Playback: %s | Titel: %s | Fehler: %s",
         slimprotoServer.playback().stateName(),
         slimprotoServer.playback().metaTitle()[0] != '\0'
             ? slimprotoServer.playback().metaTitle()
             : "-",
         slimprotoServer.playback().lastError()[0] != '\0'
             ? slimprotoServer.playback().lastError()
             : "-");
}

// 6 MAC-Bytes aus der WiFi-MAC-Zeichenkette ("aa:bb:...") lesen.
bool readOwnMac(uint8_t mac[6]) {
    const String s = WiFi.macAddress();
    if (s.length() < 17) return false;
    static const char* kHex = "0123456789abcdef";
    auto hexVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    (void)kHex;
    for (size_t i = 0; i < 6; ++i) {
        const int hi = hexVal(s[i * 3]);
        const int lo = hexVal(s[i * 3 + 1]);
        if (hi < 0 || lo < 0) return false;
        mac[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

}  // namespace

#if ENABLE_WEB_FRONTEND
int api::dispatch(const std::string& line,std::string& reply) {
    std::string id;
    int code=api::command(line,id);
    if(code!=200) return code;
    if(!id.empty() && !stationStore.findById(id.c_str())) return 422;
    if(pendingWeb.action!=ScpiAction::kNone) return 409;
    ScpiResult result;
    dispatchScpi(line.c_str(),result);
    if(!result.ok) {
        reply=std::to_string(result.errorCode)+",\"Rejected\"";
        return 409;
    }
    reply=result.response;
    pendingWeb.action=result.action;
    pendingWeb.volume=result.volume;
    memcpy(pendingWeb.id,result.stationId,sizeof pendingWeb.id);
    return 200;
}

#endif
void setup() {
    Logger::begin(config::kSerialBaud,
                  static_cast<LogLevel>(config::kDefaultLogLevel));
    LOGI("BOOT", "ESP32 Radio Server");
    LOGI("BOOT", "Firmware %s", config::kFirmwareVersion);
#if defined(ARDUINO_ARCH_ESP32)
    LOGI("BOOT", "Chip: %s, Cores: %u, Flash: %u bytes (SDK %s)",
         ESP.getChipModel(),
         static_cast<unsigned>(ESP.getChipCores()),
         static_cast<unsigned>(ESP.getFlashChipSize()), ESP.getSdkVersion());
#endif
    Logger::heapInfo("SYSTEM");
    LOGI("BOOT", "loopTask Stack: %u Bytes",
         static_cast<unsigned>(getArduinoLoopTaskStackSize()));

    beginWifi();
#if ENABLE_WEB_FRONTEND
    api::access.load();
#endif

    uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    if (readOwnMac(mac)) {
        char macStr[18];
        formatMac(mac, macStr);
        LOGI("SYSTEM", "Eigene MAC (nur lokal): %s", macStr);
    }
    char serverUuid[37];
    discovery::formatServerUuid(mac, serverUuid);

    char jsonPort[8];
    std::snprintf(jsonPort, sizeof(jsonPort), "%u",
                  static_cast<unsigned>(config::kHttpPort));

    discoveryServer.begin(config::kDiscoveryPort, config::kServerName, jsonPort,
                    config::kRadioCompatibleVersion, serverUuid);
    // Senderdatenbank aus NVS laden (Fallback: eingebaute Liste).
    if (loadStationsFromNvs()) {
        LOGI("SYSTEM", "Senderdatenbank aus NVS geladen: %u Sender, %u Favoriten",
             static_cast<unsigned>(stationStore.count()),
             static_cast<unsigned>(stationStore.favoriteCount()));
    } else {
        LOGI("SYSTEM", "Keine Senderdatenbank in NVS (Defaults: %u Sender)",
             static_cast<unsigned>(stationStore.count()));
    }
    slimprotoServer.setStationStore(&stationStore);
    slimprotoServer.begin(config::kSlimProtoPort);
    httpServer.setSession(&slimprotoServer.session());
    httpServer.setSlimProto(&slimprotoServer);
    httpServer.setStationSaver(saveStationsToNvs);
    httpServer.setBrowser(&radioBrowser());
    httpServer.begin(config::kHttpPort);

    LOGI("SYSTEM", "Server ready: name='%s' version=%s uuid=%s",
         config::kServerName, config::kRadioCompatibleVersion, serverUuid);
    currentState_ = AppState::kWifiConnecting;
    LOGI("SYSTEM", "State BOOT -> WIFI_CONNECTING");
    lastStatusLogMs_ = millis();
}

void loop() {
    static uint32_t previous=0;
    const uint32_t start=millis();
    if(previous && start-previous>=100)
        LOGW("TIMING","loop_gap ms=%u",unsigned(start-previous));
    previous=start;
    pollWifiTrial();
    wifi.poll();
    discoveryServer.poll();
    slimprotoServer.poll();
    httpServer.poll();
#if ENABLE_WEB_FRONTEND
    if(!httpServer.sendingResponse()) runPendingWeb();
#endif
    pollScpi();
    maybeSaveStations();  // Aenderungen an Favoriten/MRU/Sendern persistieren

    const uint32_t nowMs = millis();
    updateState(nowMs);
    periodicStatusLog(nowMs);

    delay(5);  // Luft fuer WiFi-/TCP-Tasks, Hausschleife bleibt reaktiv
}
