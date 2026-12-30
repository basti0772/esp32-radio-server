# Pages, USB und Installation · Entwurf 4q

Die Zieladresse https://basti0772.github.io/esp32-radio-server/ ist eine
Planung. In 4q keine Website, Workflows, Releases oder Repository-Einstellungen
anlegen. Quellen und Abrufstand siehe [RESEARCH](RESEARCH.md).

## Pages und lokale Verbindung · 4v

Übersicht, unterstützte Hardware, Versionswahl und Installation, WLAN,
gemeinsame Fernsteuerung, Terminal, Dokumentation und
[Repository](https://github.com/basti0772/esp32-radio-server) verlinken.
Unterpfad beim Bauen erhalten. Installer und USB nur auf Pages laden.
Lokal funktioniert die gesamte Fernsteuerung ohne Pages oder CDN.

Nur eine vom Nutzer eingegebene lokale IP bzw. einen Gerätenamen oder die
über USB gemeldete IP übernehmen. Kein Netzscan. Port 9000 fest vorgeben,
Pfade, Userinfo, Query und fremde Ziele ablehnen. Ziel anzeigen und erst
nach Bestätigung verbinden. Vor einem Tokenversand Erreichbarkeit mit
einer Anfrage ohne Geheimnis prüfen. Ein 401 ist kein Identitätsnachweis.
Bei Zielwechsel Token verwerfen. Keine Weiterleitungen oder Proxy-Dienste.

*Bestätigt anhand offizieller Dokumentation* · Web Serial ist auf sichere
Kontexte und unterstützende Browser begrenzt. Chrome beschreibt ab 142
eine Berechtigung für lokale Netzzugriffe, die in geeigneten Fällen auch
Mixed Content zulässt. Das ist keine browserübergreifende Zusage.
CORS und Preflight bleiben getrennte Anforderungen. Bei verweigerter
Berechtigung, Mixed-Content-Sperre, Namensauflösungs- oder CORS-Problemen
einen vom Nutzer anklickbaren Link auf http://GERÄT:9000/ anbieten,
ohne Token, mit noreferrer und noopener. Niemals Browserschutz abschalten.
Vor 4v erneut offizielle Dokumentation prüfen. In aktuellen Desktop- und
Mobilbrowsern mit Erlaubnis, Ablehnung, Offline-Betrieb und lokalem
Direktzugriff testen. Bis dahin keine Kompatibilitätszusage.

## Installation und Aktualisierung · 4w

- Öffentliche Firmware ausschließlich aus einer bereinigten, isolierten
  Checkout-Kopie bauen. Secrets.h muss fehlen. Die tatsächlich verwendete
  Vorlage durch eine für Releases geprüfte leere Konfiguration ersetzen.
  Secrets.example.h enthält derzeit nichtleere Platzhalter. Vor Freigabe prüfen, ob der
  Bootpfad ohne WLAN-Profil weiterhin USB-Kommandos annimmt.
- ESP Web Tools versioniert einbinden. Versionsliste aus geprüften,
  unveränderlichen Release-Artefakten. Aktuelle stabile Version und
  explizite Auswahl, Ziel ESP32 mit 4 MiB und min_spiffs.
- Manifest automatisch je Version aus tatsächlichen Upload-Argumenten
  des Builds erzeugen. Falls diese nicht exportiert werden, maschinenlesbare
  Builddaten und aufgelöstes Upload-Rezept erfassen. Ohne eindeutige Zuordnung
  abbrechen. Bootloader, Partitionstabelle, gegebenenfalls OTA-Initialisierung
  und App-Binary mit relativem Pfad und numerischem Offset abgleichen.
  Jede Datei auf Existenz, Größe, Zielchip, Überlappungen, NVS-Grenzen
  und SHA-256 prüfen. Keine aus einem alten Gerät kopierten Offsets.
- Erstinstallation und Update trennen. Nur bei positiv bestätigter
  Kompatibilität der Tabelle und des aktiven App-Slots ein passendes
  Update ohne Erase anbieten. Keine blinde Überschreibung der OTA-Auswahl.
  Bei unbekanntem Layout abbrechen und manuelle Prüfung anbieten.
  Vollständiges Löschen separat mit Warnung vor Verlust von WLAN, Sendern,
  Tasten und Token und ausdrücklicher Bestätigung. Kein automatischer
  Löschversuch nach Fehler. Keine OTA-Funktion versprechen.
- Vor Portauswahl Terminal schließen und Locks lösen. Fortschritt und
  Fehler für fehlenden Browser-Support, Berechtigungen, belegten Port,
  Treiber, Kabel, falschen Chip und Verifikation anzeigen. Hilfetext
  für manuelles Booten am ESP32 vorsehen. Nach Neustart Version über
  USB prüfen. Keine Eingriffe am Logitech-Gerät.

## Serielle Einrichtung · 4x

Ein exklusiver Portbesitzer mit Zuständen frei, Flasher, Assistent oder
Terminal. Web Serial erst nach Nutzeraktion, 115200 Baud, UTF-8 und LF.
Eine offene Anfrage, Zeilenpuffer mit Obergrenze und Timeout. Vollständige
Antworten passend zum laufenden Befehl prüfen. Systemlogs ausfiltern,
vermischte oder unklare Antworten verwerfen. Nur Leseabfragen wiederholen.

1. Gerät wählen, Identität mit *IDN? prüfen, bei unpassender Firmware stoppen.
2. SSID 1–32 und Passwort 8–63 UTF-8-Byte. Keine Steuerzeichen.
   Eingebettete Anführungszeichen verdoppeln. Länge der gesamten Zeile
   prüfen. Exakte Parserregeln siehe [SCPI_COMMANDS](SCPI_COMMANDS.md).
3. NET:WIFI mit beiden zitierten Feldern nur an USB senden. OK und
   NET:WIFI? = PENDING verlangen. Eingabefelder und Referenzen freigeben.
   Keine Kopie in Terminal, Verlauf, URL, Web Storage, Logs, Konsole
   oder Netzwerk. Auch manuelle WLAN- und Tokenbefehle im Terminal
   unterdrücken. Auf der Einrichtungsseite keine fremde Telemetrie.
4. *RST erst nach Bestätigung. Port bei Bedarf erneut wählen. TESTING,
   SAVED, SAVE_FAILED und Rückfall nach dem vorhandenen 40-s-Fenster
   unterscheiden. IP mit NET:IP? prüfen. Erst bei gültiger Verbindung
   „Radio öffnen“ anbieten. Token separat über USB koppeln.
5. Tests mit fragmentierten Logs, USB-Abzug, falschen Kennwörtern und
   synthetischen Testdaten. Kein echtes Passwort in Testprotokollen.

## Build und Veröffentlichung · 4y–4z

Bestandsversionen für die künftige CI sind Arduino CLI 1.6.0,
esp32:esp32 4.0.0, Python 3.13.17 und g++ 8.3.0 lokal. Vor 4y
Verfügbarkeit auf dem Runner prüfen. Konkrete Runner-, Compiler-,
ESP-Web-Tools- und Action-Versionen samt Prüfsummen bzw. Commit-SHAs
festschreiben. Keine stillen Updates. Eigene Tests ohne private Secrets.

Buildjob mit Leserechten für Hosttests, reproduzierbare Webassets,
Firmware, RAM-/Flash-Bericht, Manifest und Artefaktprüfungen. Getrennter
Pages-Build mit beiden Zielpfaden und Linktest. Release und Pages als
getrennte, freigabepflichtige Jobs nur für passende Release-Tags oder
manuellen Start. Versionskonflikt führt zum Abbruch. Keine bestehenden
Assets ersetzen. Schreibrechte nur im jeweiligen Veröffentlichungsjob.
Keine Veröffentlichung ohne Freigabe.
