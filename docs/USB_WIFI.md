# WLAN über USB

1. [WLAN einrichten](https://basti0772.github.io/esp32-radio-server/) in einem aktuellen Chrome oder Edge auf dem Desktop öffnen. Web Serial benötigt HTTPS oder localhost. Ohne Web Serial bleiben die Gerätefunktionen gesperrt.
2. ESP32 mit einem USB-Datenkabel verbinden. Serielle Monitore schließen. „USB verbinden“ wählen und den Anschluss des ESP32 bestätigen. Der ESP32 kann dabei neu starten.
3. Gerätenamen und Firmware prüfen. Ab 0.16.0-usb „Suchen“ wählen oder SSID direkt eintragen. Unterstützt werden passwortgeschützte 2,4-GHz-Netze. Der Scan kann beim Start vorübergehend gesperrt sein.
4. Passwort eingeben und „Speichern & verbinden“ wählen. Die Seite sendet das Profil über USB und startet den ESP32 neu. Wiedergabe wird unterbrochen. Kabel angeschlossen lassen.
5. Bei SAVED die SSID und IP prüfen. Ohne erfolgreiche Anmeldung binnen 40 Sekunden nach dem Verbindungsversuch startet der ESP32 wieder mit dem vorigen Profil. Bei neuem USB-Port erneut verbinden. Falls der S2 nicht antwortet, RESET am ESP32 drücken und den Anschluss erneut wählen.
6. „USB trennen“ gibt den Port frei. „WLAN zurücksetzen“ entfernt nach Bestätigung nur die WLAN-Profile aus dem Projekt-NVS. Eine einkompilierte Vorgabe bleibt bestehen.

## Kompatibilität

| Ziel | Stand |
|---|---|
| Chrome Desktop | Lokale Bedienoberfläche getestet |
| Edge Desktop | Web Serial vorausgesetzt, manueller Test offen |
| Browser ohne Web Serial | Nur Ansicht |
| NodeMCU-32S, USB-UART | Firmware gebaut |
| WROVER, USB-UART | Gleiches SCPI-Protokoll vorgesehen, Gerätetest offen |
| ESP32-S2, natives USB-CDC | SCPI am Gerät geprüft, Wiederöffnung kann RESET erfordern |
| Firmware 0.15.1 | Manuelle Eingabe, kein Scan, keine SSID-, MAC- oder Ergebnisabfrage |

Die Webseite hat kein Backend. Das Passwort wird über USB im Klartext übertragen. Nur eigene Geräte und vertrauenswürdige Browser verwenden. Keine Speicherung durch die Seite im Browser. Das Gerät speichert die Zugangsdaten lokal in NVS. Das Terminal erlaubt ausgewählte Diagnoseabfragen und blendet private Antworten aus.

## Lokaler Test

Im Projektordner `python -m http.server 8742 --bind 127.0.0.1 --directory docs` starten und http://127.0.0.1:8742/ öffnen. Automatisierte Tests mit `node --test tests/usb.test.mjs`. Für den [Installer](FLASH.md) ergänzt GitHub Actions die Build-Artefakte. Weitere Details in [SCPI_COMMANDS.md](SCPI_COMMANDS.md).
