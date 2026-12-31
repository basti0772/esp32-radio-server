# SCPI_COMMANDS – Serielle Diagnoseschnittstelle (bis Etappe 4t)

Stand: 2026-12-30. Umsetzung: `firmware/src/ScpiCommands.{h,cpp}`
(reiner Parser), Zeilenpump in `firmware/src/main.cpp` (`pollScpi()`).
Die Schnittstelle läuft auf derselben seriellen Schnittstelle wie die
System-Logs (115200 Baud). Antworten sind Klartextzeilen (LF).
Ab 0.16.0-usb ist die SSID lokal abfragbar. Passwörter werden nie ausgegeben.

## Speicherdiagnose ab 4t

Direkt über USB, alle Größen in Byte. Die vier neuen Abfragen laufen im
loopTask und sind unabhängig vom optionalen Webfrontend. Das eingeschränkte
Pages-Terminal hat eine eigene Positivliste. Für die Vollmessung einen
seriellen Client verwenden und die Browser-Verbindung vorher trennen.

| Abfrage | Antwort |
|---|---|
| `SYST:STACK?` | Reserviert, minimal freier Stack, bisheriger Spitzenverbrauch des loopTask |
| `SYST:PSRAM?` | Erkannte Gesamtkapazität, frei. 0,0 bei fehlendem oder deaktiviertem PSRAM |
| `SYST:HEAP:DEFAULT?` | Frei, Minimum, größter Block für MALLOC_CAP_DEFAULT |
| `SYST:BUILD?` | Frontend (0 oder 1), nominelle Ringgröße |
| `SYST:HEAP?` | Bisherige ESP-Heapwerte, frei, Minimum und größter Block |
| `PLAY:BUF?` | Belegt, effektive Kapazität. Direkt 0,0. Fallback nach TLS möglich |

`tools/measure_memory.ps1 -Port COM5 -Seconds 3600` schreibt lokale
Messwerte nach captures/raw. Zeitbasis in Millisekunden ab Messbeginn.
Nur sample enthält alle Spalten. progress enthält elapsed und rx_low,
session die Anzahl Discovery-Anfragen, Trennungen und HTTP-Anfragen.
Zeitereignisse enthalten die jeweilige Dauer in Millisekunden.
timeout markiert eine fehlende Antwort. Drei aufeinanderfolgende
Zeitüberschreitungen beenden den Lauf.

## Webzugriff ab 4s

Ab 4t entfalten Kopplung und Freigabe nur im optionalen Frontend-Build
eine Wirkung im LAN. Die USB-Befehle zur Schlüsselverwaltung bleiben erhalten.

**Bestätigt im Code** · Nur am lokalen USB-Port, 115200 Baud, LF.
Verlauf, Echo und Aufzeichnung ausschalten. `WEB:PAIR` bei verbundenem
WLAN erzeugt einen neuen Zugang und gibt ihn einmal als 64 Hexzeichen
aus. Wer den Wert sieht, kann das Gerät im LAN steuern. Erneuter Aufruf
ersetzt ihn. `WEB:REVOKE` widerruft den Zugang. `WEB:PAGES ON` erlaubt
den in WEB_API genannten Ursprung bis Neustart, Kopplung, Widerruf oder
`WEB:PAGES OFF`. Erfolg außer bei Kopplung `OK`, Fehler `ERROR`.
Keine Leseabfrage. Keine dieser Aktionen per HTTP verfügbar.

## WLAN

USB mit 115200 Baud, UTF-8 und LF oder CRLF. Nur ein vertrauenswürdiges
Terminal verwenden. Lokales Echo, Verlauf und Mitschnitt deaktivieren.
Beide Beispielwerte ersetzen. Jede Zeile einzeln senden und Antwort abwarten.

```text
NET:WIFI "Mein WLAN","Beispielpasswort"
NET:WIFI?
*RST
```

Nach OK und PENDING startet `*RST` ausschließlich den ESP32 neu.
Nach dem Verbindungsaufbau `NET:WIFI?` und `NET:IP?` abfragen.

| Profilstatus | Bedeutung |
|---|---|
| DEFAULT | Firmware-Vorgabe oder noch kein Profil |
| PENDING | Neuer Versuch für nächsten Start gespeichert |
| TESTING | Verbindungstest läuft, Änderungen gesperrt |
| SAVED | Bestätigtes Profil gespeichert |
| SAVE_FAILED | Verbunden, Bestätigung konnte nicht gespeichert werden |
| DEFAULT_PENDING | Nutzerprofil entfernt, Vorgabe ab nächstem Neustart |

SSID 1–32 Byte, Passwort 8–63 Byte, keine Steuerzeichen. Innerhalb
der Felder ein Anführungszeichen verdoppeln. Kommas und Leerzeichen
innerhalb der Anführungszeichen bleiben erhalten. Offene WLANs sind
über diesen Befehl nicht einstellbar. Fehler −101 bei falscher Eingabe,
−1200 bei Speicherfehler oder laufendem Versuch.

Ohne Verbindung und IP innerhalb von 40 Sekunden startet der ESP32
erneut mit dem bisherigen Profil. Mit `NET:WIFI:DEFAULT` und anschließend
`*RST` die gespeicherten WLAN-Profile entfernen und zur Firmware-Vorgabe
zurückkehren. Ohne Vorgabe bleibt die USB-Konsole erreichbar. Sender und
Favoriten bleiben erhalten. USB überträgt das Passwort im Klartext.

## 1. Rahmenbedingungen

- Eingabezeile max. 255 Zeichen (`config::kScpiLineCap = 256`);
  längere Zeilen werden verworfen und mit `-101,"Line too long"`
  beantwortet.
- Befehle sind case-insensitiv; `?` kennzeichnet eine Abfrage.
- Aktionen (Play/Stop/Volume/URL/*RST) werden vom Parser als
  `ScpiAction` zurückgemeldet; `main.cpp` führt sie aus. Die Antwort
  `OK` wird ausgegeben, bevor die Aktion läuft (bei `*RST` wichtig).
- Fehlergedächtnis: Der letzte Handler- oder Wiedergabefehler wird
  über `SYST:ERR?` gemeldet; ein erfolgreiches Kommando löscht den
  Handler-Fehler.

## 2. Befehle

| Befehl | Antwort | Wirkung |
|--------|---------|---------|
| `*IDN?` | `<Gerät>,ESP32RadioServer,<Firmware>,0001` | – |
| `*RST` | `OK`, danach Neustart (`ESP.restart()`) | Board-Neustart |
| `SYST:ERR?` | `0,"No error"` oder `<code>,"<Text>"` | – |
| `SYST:HEAP?` | `<frei>,<min. frei>,<größter Block>` (Byte) | – (unverändert) |
| `SYST:HEAP:MIN?` | kleinster freier Heap seit Boot (Byte) | – (3d) |
| `SYST:HEAP:MAXBLOCK?` | größter freier Block (Byte) | – (3d) |
| `SYST:UPT?` | Betriebsdauer in s | – |
| `NET:IP?` | IPv4-Adresse oder `0.0.0.0` | – |
| `NET:RSSI?` | dBm (0, wenn nicht verbunden) | – |
| `PLAY:CONN?` | `1`/`0` (Player initialisiert) | – |
| `PLAY:STAT?` | `IDLE`/`START_SENT`/`RESOLVING`/`CONNECTING`/`BUFFERING`/`PLAYING`/`RECONNECTING`/`STOPPED`/`FAILED` | erweiterte Anzeige in Web: `ERROR` statt `FAILED` (3d) |
| `PLAY:URL?` | aktuelle Stations-URL | – |
| `PLAY:URL "http://..."` | `OK` (oder Fehler −1001) | Sender-URL zur Laufzeit setzen (Format wird aus der URL abgeleitet; Name und Bitrate bleiben) |
| `PLAY:START` | `OK` | Wiedergabe starten (wie Web-Play) |
| `PLAY:STOP` | `OK` | Wiedergabe stoppen (`strm q`) |
| `PLAY:VOL 50` | `OK` | Lautstärke 0–100 setzen (`audg`, LMS-Mapping) |
| `PLAY:VOL?` | `0`–`100` | – |
| `PLAY:MODE?` | `AUTO`/`DIRECT`/`PROXY` (konfiguriert, je Sender) | – (3d) |
| `PLAY:MODE AUTO\|DIRECT\|PROXY` | `OK` (oder Fehler −101) | Streamingmodus des aktuellen Senders setzen (persistiert; wirkt ab nächstem Start; Parser liefert Aktion, Glue führt aus) (3d) |
| `PLAY:FORMAT?` | `mp3`/`aac`/`unknown` (aufgelöst, sonst abgeleitet) | – (3d) |
| `PLAY:BITR?` | Bitrate kbit/s (aufgelöst/`icy-br`, sonst Stationswert; 0 = unbekannt) | – (3d) |
| `PLAY:TITLE?` | Anzeige-Titel (`displayTitle`: `StreamTitle`, sonst `icy-name`, sonst Sendername) | – (3d) |
| `PLAY:ARTIST?` | Interpret (aus `StreamTitle`-Trennung, sonst leer) | – (3d) |
| `PLAY:BUF?` | `<Füllstand>,<Kapazität>` Byte (Proxy-Ring; Direktpfad 0,0) | – (3d) |
| `PLAY:BUF:SIZE?` | Ring-Kapazität Byte | – (3d) |
| `PLAY:RX?` | empfangene Upstream-Bytes (Proxy; Zähler je Versuch) | – (3d) |
| `PLAY:TX?` | ans Radio geschriebene Bytes (Proxy) | – (3d) |
| `PLAY:RECON?` | Controller-Wiederverbindungsversuche (0–5; Proxy-eigene Upstream-Retries stehen in `PLAY:BUF`-Diagnose/Web) | – (3d) |
| `PLAY:URL:RES?` | aufgelöste Ziel-URL (vor Auflösung: Stations-URL/Vorschau) | – (3d) |
| `STAT:COUN?` | Anzahl Sender in der Datenbank | – (3c) |
| `STAT:LIST?` | `<id>=<name>\|<format>\|<bitrate>\|<fav0/1>` je Sender, getrennt von `;` (begrenzt, ggf. `;TRUNCATED`) | – (3c) |
| `STAT:SEL <id>` | `OK` | Sender auswählen **und** abspielen (ein Pfad wie Web/Radio-Menü, D-033); unbekannte ID → Fehler −101 |
| `STAT:SEL?` | ID des aktuell gewählten Senders | – |
| `STAT:NAME?` | Name des aktuellen Senders | – |
| `STAT:URL?` | URL des aktuellen Senders | – |
| `STAT:FAV:LIST?` | Komma-Liste der Favoriten-IDs (Katalogfolge) | – |
| `STAT:FAV:ADD <id>` | `OK` | Favorit setzen (persistiert); unbekannte ID → −101 |
| `STAT:FAV:DEL <id>` | `OK` | Favorit entfernen (persistiert) |
| `STAT:REC:LIST?` | Komma-Liste der Zuletzt-gespielt-IDs (MRU, neueste zuerst, max. 10) | – |

URL-Argument in Anführungszeichen oder blank; Wertebereich Volumen
0–100. Wiedergabe-Fehlercodes (1001–1015, davon 1011–1015 neu in 3d)
s. `docs/STREAMING_ARCHITECTURE.md` §4. Die 3d-Diagnosebefehle oben
sind im Parser host-getestet (`testScpiAndWeb`); ihre Anzeige an der
Hardware läuft erst in der 3d.4-Matrix (TEST_REPORT §12).

Seit 3c wird eine per `PLAY:URL`/Web gesetzte URL zusätzlich als
benutzerdefinierter Sender (`custom-<hash>`) in der Datenbank
gespeichert und zum aktuellen Sender gemacht (D-030). `STAT:SEL`,
Web-Play und Radio-Menü teilen denselben Auswahlpfad
(`SlimProtoServer::selectStation`, D-033); die STAT-Abfragen sind
host-getestet (`testScpiAndWeb`/`testStationStore`), die
Hardware-Abnahme steht aus (TEST_REPORT §11).

## 3. Fehlerantworten des Parsers

| Code | Bedeutung |
|------|-----------|
| −100 | Unbekanntes Kommando (`Command error`) |
| −101 | Argument fehlt/ungueltig (z. B. `PLAY:VOL` ohne Zahl, Zeile zu lang) |
| −102 | Wert außerhalb 0–100 (`PLAY:VOL 101`) |
| −1001 | URL nicht parsebar (`Invalid URL`) |

Format: `<code>,"<Text>"` (Anführungszeichen in Texten werden
ersetzt).

## 4. Beispiel (Hardwaretest 3b, 2026-12-12, redigiert)

```
>>> *IDN?
ESP32 Radio Server,ESP32RadioServer,0.2.0-stage03b,0001
>>> NET:IP?
<ESP32-IP>
>>> PLAY:URL?
http://ice1.somafm.com/groovesalad-128-mp3
>>> PLAY:START
OK
... [PLAY] strm s gesendet: m -> <Stations-IP>:80 /groovesalad-128-mp3 (req 297 bytes)
... [PLAY] RESP len=729 status=200 metaint=45000 type='audio/mpeg'
... [PLAY] cont gesendet (metaint=45000, ok=1)
>>> PLAY:STAT?
PLAYING
```

Alle Befehle oben wurden in 3b auf der Hardware über die Serienschnitt
stelle ausgeführt und beantwortet (*bestätigt*); `PLAY:VOL`/`PLAY:STOP`
zusätzlich in den Funktionstests nach der 15-Minuten-Aufzeichnung
(s. `docs/TEST_REPORT.md` §10). Host-Tests des Parsers:
`firmware/test/host/test_main.cpp` (`testScpiAndWeb`).

## Radio Browser

### Sender auswählen (4b)

Am Radio unter **Internetradio → Radio Browser** Top-Sender, Deutschland,
Frankreich, Kamerun, Französisch oder Jazz öffnen. Mit Weiter und Zurück
durch die Seiten blättern. Vor einem neuen Abruf im Menü ggf. Pause drücken.
**Letzte Suche** öffnet die aktuelle Liste, auch nach einer seriellen Suche.

Seit 4c fasst eine Menüseite bis zu 50 Treffer. Das Radio erhält die
angeforderte Liste nach dem Laden. Weiter und Zurück springen im Menü
um 50 Positionen. Bei aktiver Wiedergabe sind nur bereits geladene
Treffer verfügbar. Für weitere Abrufe die Wiedergabe pausieren.
Seriell bleiben INFO und PLAY auf den ersten Zehnerblock der aktuellen
Seite begrenzt. NEXT und PREV springen seriell weiterhin um zehn
Positionen und ersetzen die bisherige Liste.

```text
RADIO:SEARCH? "MDR"
RADIO:INFO? 1
RADIO:PLAY 1
PLAY:STAT?
```

Die Nummer zählt ab 1 auf der aktuellen Seite. Ein verbundenes Radio
ist erforderlich. OK bestätigt die Annahme. Ob der Stream tatsächlich
läuft, hängt auch vom Anbieter und Format ab. MP3 und AAC/AAC+ sind
Kandidaten, bekannte HLS- und MP4-Treffer nicht. Die Auswahl ist flüchtig.
Nach einer anderen Suche die Liste neu öffnen. `STAT:SEL?` bleibt die
lokale Auswahl. Teststand siehe TEST_REPORT §14.

### Suchbefehle (4a)

Etappe 4a, *bestätigt* durch Hosttests und Gerätetest (TEST_REPORT §13).
Die Web-Bedienseite ist im aktuellen Build deaktiviert.
Die Abfragen verändern weder NVS noch Senderwahl. Es gibt keinen
automatischen Wiedergabestart. Nur bei einer Suche oder einem
Seitenwechsel geht der Suchbegriff an Radio Browser.

| Eingabe | Bedeutung |
|---|---|
| `RADIO:SEARCH? "MDR"` | Name, auch Teilstring |
| `RADIO:COUNTRY? "DE"` | Deutschland, zweistelliger Ländercode |
| `RADIO:COUNTRY? "FR"` | Frankreich |
| `RADIO:COUNTRY? "CM"` | Kamerun |
| `RADIO:LANGUAGE? "french"` | Sprache |
| `RADIO:TAG? "jazz"` | Genre oder anderes Schlagwort |
| `RADIO:TOP?` | Klickzahl absteigend |
| `RADIO:NEXT?` | Nächste Seite der letzten erfolgreichen Suche |
| `RADIO:PREV?` | Vorige Seite |
| `RADIO:INFO? 1` | Lokale Details des ersten Treffers der aktuellen Seite |

Suchtext in UTF-8, höchstens 96 Byte, Anführungszeichen paarweise.
Jede neue Suche beginnt beim konfigurierten Offset. Die Antwort beginnt
mit `offset=0 count=N`, danach folgt je Treffer `; 1 [DE] Name`
(Formatbeispiel). INFO liefert `Index | Name | Land | Codec | URL`.
Nummerierung ab 1 auf jeder Seite. Sendernamen bis 95 UTF-8-Byte,
Codec bis 15 Byte. Die bevorzugte HTTP(S)-URL ist `url_resolved`,
ersatzweise `url`. Zu lange URLs (>319 Byte) werden verworfen.
Fehlen beide, erscheint `URL unavailable`. Ein gelisteter Sender ist
keine Zusage, dass sein Stream mit dem Radio abspielbar ist.

Fehler `-1100,"..."` mit Text, über `SYST:ERR?` erneut abrufbar.
Bei ungültigem Index, leerer Folgeseite, Verbindungsfehlern oder
abgebrochenem JSON bleibt die letzte gültige Seite erhalten. Eine neue
erfolgreiche Suche ohne Treffer ergibt `count=0`. Bei aktiver Wiedergabe
bleibt INFO verfügbar, neue Suchen sind gesperrt. Suchanfragen laufen synchron und können die
übrige Bedienung während der Abfrage verzögern.

### Test am Gerät (Wiederholung nur nach Freigabe)

1. Nach freigegebenem Upload ein UTF-8-Terminal mit 115200 Baud und
   LF öffnen. `*IDN?` auf `0.5.0-stage04a` prüfen. WLAN, Uhrzeit und
   Internetzugang sind für HTTPS erforderlich. Nur im Leerlauf testen.
2. `STAT:SEL?`, `STAT:COUN?`, `PLAY:CONN?`, `SYST:HEAP?` notieren.
   MDR suchen, INFO 1, NEXT, PREV und INFO 1 ausführen. Offsetfolge
   bei genügend Treffern und Standardwerten 0 → 10 → 0. Die öffentliche
   Datenbank kann sich zwischen Abrufen ändern.
3. Länder, Sprache, Genre und TOP einzeln prüfen. Nach jeder Zeile die
   Antwort abwarten. UTF-8, Trefferzahl und Index prüfen. INFO 0 und
   COUNTRY mit drei Zeichen müssen einen Fehler liefern.
4. Nach wiederholten Abfragen Heap, Playerverbindung und Senderwahl
   vergleichen. Auf Reboots, HELO-Neuanmeldungen und Zeitüberschreitungen
   achten. Vorhandene Direkt- und Proxy-Wiedergabe getrennt nachtesten.
## USB-WLAN ab 0.16.0-usb

Bestätigt im Code · Zusätzliche Abfragen ohne Parameter, nur USB.
UTF-8, 115200 Baud, LF oder CRLF. Unveränderte Profilbefehle siehe WLAN.
Die SSID ist über diese lokale Schnittstelle lesbar, Passwörter nie.

| Befehl | Antwort |
|---|---|
| NET:SSID? | SSID, gefolgt von 0 bis 32 Bytes als Hexpaare. Profil dieses Starts, leer ohne Vorgabe. |
| NET:MAC? | Stations-MAC in sechs durch Doppelpunkt getrennten Hex-Paaren |
| NET:RESULT? | NONE, TESTING, PASSED, FAILED oder SAVE_FAILED |
| NET:SCAN? | Startet asynchron, SCANNING auch bei schon angefordertem Scan |
| NET:SCAN:READ? | SCANNING oder bis zu 32 Zeilen AP,RSSI,SSIDHEX und END. Ergebnisse werden freigegeben. |

Alle 500 ms bis END abfragen. Fehler −1201 bei gesperrtem oder fehlendem
Scan, etwa während eines Profiltests oder einer laufenden Anmeldung.
Unbekannte Befehle folgen der bisherigen SCPI-Fehlerbehandlung.
PASSED gilt im erfolgreichen Testlauf. Bei einem späteren Start gilt
SAVED mit NONE. FAILED kann auch durch unterbrochenen Test entstehen.
Der Marker im NVS enthält kein Passwort. Antworten mit Netzwerkdaten
nicht mitschneiden. Die Webseite unterdrückt sie im Diagnoseprotokoll.
