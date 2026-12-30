#pragma once

// WLAN-Stationmodus mit nicht-blockierender Wiederverbindung.
// Keine Zugangsdaten-Logs. Nur Heim-/Test-WLAN des eigenen Radios.
#include <Arduino.h>
#include <WiFi.h>

class WifiManager {
   public:
    void begin(const char* ssid, const char* password);
    void poll();  // in loop() aufrufen; blockiert nie laenger als WiFi-Annahme
    bool connected() const { return WiFi.status() == WL_CONNECTED; }
    const char* configured() const { return ssid_ ? ssid_ : ""; }
    IPAddress ip() const { return WiFi.localIP(); }
    int32_t rssi() const {
        return connected() ? WiFi.RSSI() : 0;
    }
    uint32_t reconnectAttempts() const { return attempts_; }
    bool everConnected() const { return everConnected_; }

   private:
    uint32_t lastTryMs_ = 0;
    uint32_t attempts_ = 0;
    bool wasConnected_ = false;
    bool everConnected_ = false;
    const char* ssid_ = nullptr;
    const char* password_ = nullptr;
};
