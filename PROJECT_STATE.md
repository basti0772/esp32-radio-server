# Entwicklungsstand ESP32 Radio Server

## 31.12.2026 · Firmware 0.17.1-stage04t

Der Standardbuild enthält die UTF-8-Korrektur für ICY-Titel und
CometD. Die Bedienung erfolgt am Radio. Der Browser-Installer und
die WLAN-Einrichtung über USB bleiben verfügbar. Der Streamingpuffer
bleibt bei 16 KiB. Der ESP32-S2 ist experimentell.

**Bekannte Einschränkung** · Beim Test auf dem klassischen ESP32
brach die Verbindung nach knapp fünf Stunden erneut ab. Die Ursache
ist offen. Eine dauerhafte Behebung der Verbindungsprobleme ist
nicht nachgewiesen. Etappe 4t bleibt in Arbeit.

[Testbericht](docs/TEST_REPORT.md) · [Speichervergleich](docs/MEMORY_USAGE.md)

### Frühere Stände

## Historie · WLAN über USB, früherer Teilauftrag 4v
Ziel ist die lokale Konfiguration aus GitHub Pages ohne Terminal.
## Bestandsaufnahme
Bestätigt · 4s hat UTF-8/115200, NVS-Profiltest mit 40 s Rückfall,
NET:WIFI, NET:WIFI?, NET:WIFI:DEFAULT, NET:IP?, NET:RSSI?, *RST und *IDN?.
web/github ist leer. Keine Pages-Startseite im veröffentlichten Baum.
Separater Pages-Client, keine Änderungen an der Radio-Weboberfläche.
Offen · Firmwareergänzung, Browser, Tests und Veröffentlichung.
## Firmware
0.16.0-usb in Config.h, main.cpp und WifiManager.h/.cpp. USB-only
NET:SSID?, NET:MAC?, NET:RESULT?, NET:SCAN?, NET:SCAN:READ?.
Builds gestartet. Profil- und Radiofunktionen bleiben erhalten.
## Browser
docs/index.html, css/style.css, js/{serial,scpi,wifi,app,i18n}.js und .nojekyll.
USB-Auswahl, SCPI-Zeilen, Profiltest, Scan, Status, Neustart, Rücksetzen,
maskiertes Diagnoseterminal, DE/EN, hell/dunkel. Pages bisher deaktiviert.
## Zwischenprüfung
Bestätigt · 4 Node-Tests mit Mock-Port erfolgreich. Lokale Chrome-Seite
mit gesperrten Gerätefeldern, Sprach- und Designwechsel geprüft. Beide
Arduino-Builds erfolgreich. S2-App mit Hash geprüft, Scan nach Verbindung
lieferte ein Netz. Im Verbindungsaufbau -1201. Weitere Profiltests laufen.

## 31 · 30.12.2026 · Teilauftrag 4v

Bestätigt · Arduino-ESP32 4.0.0, NodeMCU-32S 1.332.651 Byte,
S2 1.310.644 Byte, min_spiffs. 35 Python-Tests und pro Boardprofil
2.553 C++-Hostprüfungen erfolgreich. Fünf Node-Tests mit simulierten
Daten inklusive USB-Abbruch, Wiederöffnung, Framing, Scan, Rückfall,
Eingabegrenzen und fehlender Browserunterstützung bestanden.
Chrome über localhost, Startansicht mit deaktivierten Gerätefeldern,
Sprach- und Designwechsel geprüft.

Hardware · Nur S2-App geschrieben, Hash bestätigt. SCPI direkt über USB.
SSID- und MAC-Format korrekt, Scan während Anmeldung −1201, nach
Verbindung ein Netz und END. Falsches Passwort führte zu TESTING,
nach zusätzlichem Neustart DEFAULT und FAILED. Richtige lokale Vorgabe
über USB als Profil gesetzt, TESTING, SAVED, PASSED und IP bestätigt.
Nach weiterem Neustart SAVED und NONE, dabei nach 32 s noch keine IP.
Empfang zeitweise −91 dBm. Nach Wiederöffnung teils keine USB-Antwort,
erneute Bootloader-Initialisierung nötig.

Offen · Vollständiger Browser-Gerätelauf, automatischer Rückfall ohne
manuellen Neustart, physisches Abziehen, Reset der Profile, Edge,
WROVER und klassischer ESP32 am Gerät. 4t, 4u, übrige 4v-Ziele offen.
Nächster Schritt ist der Browser-Gerätetest bei besserem Empfang.

## Veröffentlichung · 30.12.2026
Bestätigt · GitHub-Commit ccda320, Pages aus main und /docs aktiviert.
https://basti0772.github.io/esp32-radio-server/ lieferte HTTP 200.
HTML, CSS und fünf JS-Module bytegleich zum lokalen Commit d57e1ef.
Chrome live mit aktivem USB-Auswahlknopf, bei 360 und 1280 Pixeln
ohne horizontales Überlaufen. Offene Hardwaretests siehe oben.

## 4w · 30.12.2026 · Browser-Installer
Ziel ist der Flash aus Pages für ESP32 und S2. docs/flash.html,
css/flash.css und js/flash*.js trennen Bedienung und Updateprüfung vom
WLAN-Dialog. web/installer/ und .github/workflows/pages.yml bauen aus
öffentlichen Quellen und bündeln Treiber, Lizenzen und Manifest.
Keine neuen SCPI-Kommandos. Nach dem Flash Version mit *IDN? prüfen.
Beide lokalen Builds und das Manifest erfolgreich. Details TEST_REPORT §32.
Offen sind der Schreibtest im Browser auf Testhardware und die
Versionshistorie. Als Nächstes Pages-Deployment verifizieren.

## 4w · Veröffentlichung am 30.12.2026
Bestätigt · Pages auf GitHub Actions umgestellt. [Build und Deployment](https://github.com/basti0772/esp32-radio-server/actions/runs/52785342214)
für 215682d erfolgreich. Sieben Webdateien identisch zum lokalen Stand.
Manifest 0.16.0-usb und alle acht Dateien anhand von Länge und SHA-256
live geprüft. Chrome lädt den Treiber und bietet das Update als Standard an.
Lokale Tests bei 360 und 1280 Pixeln, Sprachwechsel und Löschsperre bestanden.
Nächster Schritt ist der echte Browser-Schreibtest an einem Testgerät.
