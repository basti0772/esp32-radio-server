#include "WifiManager.h"

#include <cstring>
#include <esp_log.h>

#include "Config.h"
#include "Logger.h"

namespace {

// Lesbarer Name fuer wl_status_t (nur fuer Diagnose-Logs, keine Secrets).
const char* statusName(wl_status_t status) {
    switch (status) {
        case WL_IDLE_STATUS: return "idle";
        case WL_NO_SSID_AVAIL: return "no-ssid";
        case WL_SCAN_COMPLETED: return "scan-completed";
        case WL_CONNECTED: return "connected";
        case WL_CONNECT_FAILED: return "connect-failed";
        case WL_CONNECTION_LOST: return "connection-lost";
        case WL_DISCONNECTED: return "disconnected";
        default: return "unknown";
    }
}

// Scan-Diagnose: nur Treffer zur Ziel-SSID loggen (keine SSID-Liste,
// keine Secrets). Auth-Modus als Zahl (IDF wifi_auth_mode_t: 3=WPA2-PSK,
// 6=WPA3-PSK, 7=WPA2/WPA3-Mixed, 0=offen).
void logScanTarget(const char* targetSsid) {
    const int32_t found = WiFi.scanNetworks();
    if (found < 0) {
        LOGW("WIFI", "Scan failed (%d)", static_cast<int>(found));
        return;
    }
    LOGI("WIFI", "Scan result: %d networks visible",
         static_cast<int>(found));
    bool targetSeen = false;
    for (int32_t i = 0; i < found; ++i) {
        if (WiFi.SSID(i) == targetSsid) {
            targetSeen = true;
            LOGW("WIFI",
                 "Target SSID visible: channel %d RSSI %d dBm authmode %d",
                 static_cast<int>(WiFi.channel(i)),
                 static_cast<int>(WiFi.RSSI(i)),
                 static_cast<int>(WiFi.encryptionType(i)));
        }
    }
    if (!targetSeen) {
        LOGW("WIFI", "Target SSID NOT visible in scan");
    }
}

}  // namespace

void WifiManager::begin(const char* ssid, const char* password) {
    ssid_ = ssid;
    password_ = password;
    // IDF-WLAN-Diagnose einschalten (Abbruchgruende wie Auth/No-AP),
    // damit Verbindungsprobleme ohne Secrets sichtbar werden. Der
    // Arduino-STA-Code loggt unter eigenem Tag, daher "*" statt "wifi".
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("wifi", ESP_LOG_ERROR);
    esp_log_level_set("esp_netif", ESP_LOG_INFO);
    // Disconnect-Grundcodes sichtbar machen (z. B. Auth-Fail vs. No-AP).
    // Nur Code/Name/Kanal loggen, keine SSID/MAC/Secrets.
    static bool eventRegistered = false;
    if (!eventRegistered) {
        eventRegistered = true;
        WiFi.onEvent([](arduino_event_id_t event, arduino_event_info_t info) {
            if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
                const uint8_t reason = info.wifi_sta_disconnected.reason;
                LOGW("WIFI", "STA disconnected reason %u (%s)",
                     static_cast<unsigned>(reason),
                     WiFi.STA.disconnectReasonName(
                         static_cast<wifi_err_reason_t>(reason)));
            } else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
                LOGI("WIFI", "STA associated channel %u",
                     static_cast<unsigned>(info.wifi_sta_connected.channel));
            }
        });
    }
    WiFi.persistent(false);  // Nur unsere Profilverwaltung schreibt nach NVS.
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("esp-radio-server");  // DHCP-Name im Router (statt Default esp32-<MAC>)
    WiFi.setSleep(false);  // stabiler Serverbetrieb, keine Sleep-Artefakte
    if (!ssid_ || !ssid_[0] || !std::strcmp(ssid_, "CHANGE_ME_SSID")) {
        ssid_=nullptr;
        LOGI("WIFI","Kein Profil. NET:WIFI ueber die serielle Konsole setzen.");
        return;
    }
    LOGI("WIFI","Verbindung wird aufgebaut");
    logScanTarget(ssid_);
    const wl_status_t beginStatus = WiFi.begin(ssid_, password_);
    LOGI("WIFI", "WiFi.begin returned status %d",
         static_cast<int>(beginStatus));
    lastTryMs_ = millis();
    ++attempts_;
}

void WifiManager::poll() {
    const bool nowConnected = connected();
    const uint32_t nowMs = millis();

    if (nowConnected && !wasConnected_) {
        wasConnected_ = true;
        everConnected_ = true;
        LOGI("WIFI", "Connected");
        LOGI("WIFI", "IP: %s", WiFi.localIP().toString().c_str());
        LOGI("WIFI", "RSSI: %d dBm", static_cast<int>(WiFi.RSSI()));
        return;
    }
    if (!nowConnected && wasConnected_) {
        wasConnected_ = false;
        LOGW("WIFI", "Connection lost (status %d), will retry",
             static_cast<int>(WiFi.status()));
    }
    if (!nowConnected && ssid_ != nullptr &&
        nowMs - lastTryMs_ >= config::kWifiRetryMs) {
        lastTryMs_ = nowMs;
        ++attempts_;
        const wl_status_t status = WiFi.status();
        LOGW("WIFI", "Reconnect attempt %u (status %d=%s) ...",
             static_cast<unsigned>(attempts_), static_cast<int>(status),
             statusName(status));
        // Laufenden (haengenden) Verbindungsaufbau zuruecksetzen, bevor
        // WiFi.begin erneut Konfiguration setzt. Das Intervall ist lang
        // genug (Config), damit ein normaler Aufbau nicht gestoert wird.
        WiFi.disconnect();
        delay(300);
        logScanTarget(ssid_);
        const wl_status_t beginStatus = WiFi.begin(ssid_, password_);
        LOGI("WIFI", "WiFi.begin returned status %d",
             static_cast<int>(beginStatus));
    }
}
