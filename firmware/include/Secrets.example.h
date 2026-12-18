#pragma once

// Vorlage fuer die lokale WLAN-Konfiguration.
// Vor dem ersten Flashen nach Secrets.h kopieren und Werte eintragen:
//   copy include\Secrets.example.h include\Secrets.h
// Secrets.h ist ueber .gitignore vom Repository ausgeschlossen und darf
// niemals committet werden. Das Passwort wird nirgends protokolliert.
namespace secrets {

constexpr const char* kWifiSsid = "CHANGE_ME_SSID";
constexpr const char* kWifiPassword = "CHANGE_ME_PASSWORD";

}  // namespace secrets
