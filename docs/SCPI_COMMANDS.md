# SCPI_COMMANDS – Serielle Diagnoseschnittstelle (Etappen 3b–4b)

Stand: 2026-12-17. Umsetzung: `firmware/src/ScpiCommands.{h,cpp}`
(reiner Parser), Zeilenpump in `firmware/src/main.cpp` (`pollScpi()`).
Die Schnittstelle läuft auf derselben seriellen Schnittstelle wie die
System-Logs (115200 Baud). Antworten sind Klartextzeilen (LF); **keine**
WLAN-Zugangsdaten werden je ausgegeben oder geloggt.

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
**Letzte Suche** zeigt die aktuelle Seite, auch nach einer seriellen Suche.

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
