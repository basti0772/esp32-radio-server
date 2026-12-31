# Logitech Radio MiniServer
## [Firmware im Browser installieren](https://basti0772.github.io/esp32-radio-server/flash.html)

ESP32 oder ESP32-S2 mit 4 MiB Flash auswählen. Ein Update prüft die
Partitionen und behält die Einstellungen. Die Neuinstallation löscht
alle Daten nach separater Bestätigung. [Anleitung](docs/FLASH.md)


## [WLAN über USB einrichten](https://basti0772.github.io/esp32-radio-server/)

Mit Chrome oder Edge am Desktop den ESP32 wählen und das 2,4-GHz-WLAN
einrichten. Ab Firmware 0.16.0-usb mit Netzsuche und Profiltest.
[Kurzanleitung und Grenzen](docs/USB_WIFI.md) · [Entwicklungsstand](PROJECT_STATE.md)

## 31.12.2026 · Firmware 0.17.1-stage04t

Der Standardbuild enthält die UTF-8-Korrektur für ICY-Titel und
CometD. Die Bedienung erfolgt am Radio. Der Browser-Installer und
die WLAN-Einrichtung über USB bleiben verfügbar. Der Streamingpuffer
bleibt bei 16 KiB. Der ESP32-S2 ist experimentell.

**Bekannte Einschränkung** · Beim Test auf dem klassischen ESP32
brach die Verbindung nach knapp fünf Stunden erneut ab. Die Ursache
ist offen. Eine dauerhafte Behebung der Verbindungsprobleme ist
nicht nachgewiesen. Etappe 4t bleibt in Arbeit.

Ein eigenes, minimales Server-Projekt für das **Logitech Squeezebox Radio**
und dessen baugleiches Schwestermodell **UE Smart Radio**.

Ziel ist ein kleiner, lokal betriebener Server, der das Radio ohne
Logitech-/Lyrion-Cloud nutzbar macht: Discovery, SlimProto, Internetradio-
Wiedergabe, Senderlisten und einer optionalen Radio-Browser-Suche auf dem ESP32.

> **ESP32-S2** · Experimentell. Flash, USB und WLAN-Anmeldung bestätigt.
> Webtest mit Timeout, Wiedergabe noch offen. [Gerätetest](docs/TEST_REPORT.md#30--4s--s2-gerätetest-am-30122026).

## Bedienung ab 4t

Die Firmware 0.17.1-stage04t wird direkt am Logitech Radio
bedient. Für das Radio bleiben SlimProto, CometD und JSON-RPC auf
ihren bisherigen Ports verfügbar. Port 9000 liefert im Standardbuild
keine Bedienseite und keine Web-API. Die beiden Pages-Werkzeuge oben
arbeiten unabhängig über USB.

`firmware/tools/compile_arduino_cli.ps1 -Target nodemcu-32s` baut
die Standardversion. Für den S2 `-Target esp32s2` verwenden. Optional
aktiviert `-WebFrontend` die bisherige Webvorschau und die geschützte
API. Für PlatformIO gilt `-DENABLE_WEB_FRONTEND=1` in build_flags.
Der Proxy verwendet standardmäßig 16 KiB. `-BufferKiB 32`, 48 und 64
sind Versuchsvarianten. **64 KiB auf dem klassischen ESP32 vermeiden.**
Im Gerätetest kam es dabei zum Neustart. Beim Direktstream spielt das
Radio selbst.

[Speichermessungen](docs/MEMORY_USAGE.md) · [Testbericht](docs/TEST_REPORT.md)
· [USB-Befehle](docs/SCPI_COMMANDS.md) · [Stand](PROJECT_STATUS.md)

## Ausgangslage

- Gerät: Logitech Squeezebox Radio (2009), Firmwarestand 7.7.3 r16676.
  Das UE Smart Radio ist ein Rebranding desselben Geräts.
- Das Radio ist ein SqueezePlay-/Jive-Gerät auf Linux-Basis und spricht
  SlimProto (TCP/UDP 3483) sowie HTTP/JSON-RPC/CometD (Port 9000).
- Das Gerät soll **unverändert** bleiben: keine Firmwareänderung, kein
  Factory-Reset, keine Patches.

## Projektstruktur

```
.
├── AGENTS.md          Verbindliche Arbeitsregeln
├── README.md          Diese Datei
├── ROADMAP.md         Etappen 1–8 mit Akzeptanzkriterien
├── PROJECT_STATUS.md  Aktuelle Übergabe, Teststand und nächste Schritte
├── STATUS.md          Stand und Verlauf der Geräteprüfungen
├── CHANGELOG.md       Änderungsprotokoll
├── DECISIONS.md       Architektur- und Technologieentscheidungen
├── docs/
│   ├── PROTOCOL.md    Dokumentiertes Protokollwissen
│   ├── RESEARCH.md    Rechercheergebnisse und Quellen
│   ├── TESTPLAN.md    Testplan (ab Etappe 2)
│   ├── NETWORK_SETUP.md  Netzaufbau für den Radio-Test
│   ├── TOOLS.md       Bedienung der Analysewerkzeuge
│   ├── TEST_REPORT.md Testergebnisse Etappe 2a
│   └── FIRST_HARDWARE_CONNECTION.md  Erster Radio-Anschluss
├── tools/             Analysewerkzeuge (Python, Standardbibliothek)
├── server/            (Python-Server aus der 3er-Planung; durch 3a/3b ersetzt)
├── firmware/          ESP32-Firmware (Arduino-ESP32/C++)
├── tests/             Automatisierte Tests und synthetische Fixtures
└── captures/          Netzwerk-Mitschnitte (nicht versioniert)
```

## Geplanter Technologiepfad

| Etappe | Inhalt | Technologie |
|--------|--------|-------------|
| 1 | Initialisierung und Recherche | – |
| 2a | Testumgebung vorbereiten (ohne Hardware) | Python, Wireshark/pcap |
| 2b | Mitschnitt und Vergleich mit Lyrion Music Server | Wireshark/pcap |
| 02c | Direkt-Streaming-Analyse | LMS-Mitschnitte |
| 3a–3d | Server, Wiedergabe, Favoriten, Menüs, HTTPS-Proxy | Arduino/ESP32 |
| 4a | Radio Browser per SCPI | Arduino/ESP32 |
| 4b | Internetradio → Radio Browser → Liste → Sender auswählen | Arduino/ESP32 |
| 4c | Bis zu 50 Sender pro Liste, API-Abruf in Zehnerblöcken | Arduino/ESP32 |
| 4d | [WLAN über USB einrichten](docs/SCPI_COMMANDS.md#wlan) | Arduino/ESP32 |
| 4e | [Stationstasten 1–6](#stationstasten) | Arduino/ESP32 |
| 4g | [Neue Flash-Aufteilung ab 4g](firmware/README.md#flash-aufteilung-ab-4g) | Arduino/ESP32 |
| 4h | [Favoriten am Radio](#favoriten-am-radio) | Arduino/ESP32 |
| 4i | [Sender suchen](#sender-suchen) | Arduino/ESP32 |
| 4j | [Senderdetails](#senderdetails) | Arduino/ESP32 |
| 4r | [Offline-Webvorschau](web/README.md) | Arduino/ESP32 |
| 4s | [API und Zugriffsschutz](docs/WEB_API.md) | ESP32, ESP32-S2 experimentell |
| 4t | Firmware und Speicher | ESP32 und ESP32-S2 |
| 4u–4y | Stabilität, Puffer, Wiederanlauf und Dauertest | geplant |
| 5 | Zusätzliche Funktionen direkt am Radio | geplant |

## Dokumentation lesen

1. `AGENTS.md` – Regeln und Grenzen.
2. `STATUS.md` – was ist erledigt, was blockiert.
3. `ROADMAP.md` – was als Nächstes ansteht.
4. `docs/RESEARCH.md` und `docs/PROTOCOL.md` – technische Grundlagen.
5. `docs/TOOLS.md` – Analysewerkzeuge und ihre Grenzen.
6. `docs/TEST_REPORT.md` – was in Etappe 2a geprüft wurde.
7. `DECISIONS.md` – warum bestimmte Wege gewählt wurden.

## Rechtliches und Lizenzen

Dieses Projekt ist eine unabhängige Neuimplementierung. Es werden keine
Logitech- oder Lyrion-Binaries weiterverbreitet. Referenzierte
Open-Source-Projekte stehen unter GPL-2.0, GPL-3.0, Apache-2.0 oder MIT;
die jeweilige Lizenz ist in `docs/RESEARCH.md` aufgeführt.

Dieses Projekt wird ohne Lizenz veröffentlicht. Alle Rechte vorbehalten.
Keine Weiterverbreitung ohne Rückfrage. Siehe D-006.

„Logitech“, „Squeezebox“ und „UE“ sind Marken der jeweiligen Inhaber. Dieses
Projekt steht in keiner Verbindung zu Logitech oder der Lyrion-Community.

## Senderdetails

Die Wiedergabeansicht erhält Titel und Interpret aus den Streamdaten.
Fehlt der Titel, zeigt sie den Sendernamen oder die Streambezeichnung.
Die Zusatzzeile enthält je nach Verfügbarkeit Sendername, „Favorit“,
Länderkürzel, erstes Genre, Audioformat und Bitrate. Bei einem Sender
ohne Favoritenmarkierung entfällt „Favorit“.

Land, Genre und Bildadresse stammen bei neuen Radio-Browser-Treffern
aus dem Verzeichnis. Ältere Einträge und separat gespeicherte Tasten
können weniger Angaben enthalten. Ein Logo setzt eine geeignete Bildadresse
und funktionierenden Bildabruf durch die Radio-Software voraus. Sie kann
dazu einen externen Bilddienst nutzen. Die sichtbaren Zeilen hängen vom
gewählten Anzeigemodus des Radios ab.

## Sender suchen

1. Wiedergabe pausieren und **Internetradio → Radio Browser → Sender suchen** öffnen.
2. Einen Namen oder Teil davon eingeben, etwa **MDR**, und bestätigen.
   Die Originalsoftware des Radios stellt die Texteingabe bereit.
3. Treffer auswählen oder über die Mehr-Taste als Favorit speichern.
   Pro Seite erscheinen bis zu 50 Sender. „Letzte Suche“ öffnet die
   zwischengespeicherte Liste auch während der Wiedergabe.

Die Suche übermittelt den eingegebenen Namen an Radio Browser. Maximal
96 UTF-8-Byte, keine Steuerzeichen oder doppelten Anführungszeichen.

## Favoriten am Radio

Sender in „Alle Sender“, „Zuletzt gespielt“ oder einer Radio-Browser-Liste
markieren. Das Kontextmenü über die **Mehr-Taste (+)** öffnen und
**Zu Favoriten hinzufügen** wählen. Zum Entfernen unter **Favoriten**
den Sender markieren und über **+** die Aktion **Aus Favoriten entfernen**
wählen. Zur aktualisierten Liste das Menü erneut öffnen.

Neue Online-Sender belegen beim Hinzufügen einen lokalen Platz. Insgesamt
sind 24 Sender möglich, davon bis zu 14 eigene. Entfernen löscht nur die
Favoritenmarkierung. Sender und Tastenbelegung bleiben erhalten.

## Stationstasten

1. Einen Sender starten und die Wiedergabeansicht öffnen. Alternativ einen
   abspielbaren Sender in der Liste markieren.
2. Eine der Tasten **1 bis 6** gedrückt halten. Eine neue Belegung ersetzt
   den bisherigen Sender dieser Taste.
3. Zum Abspielen die Taste kurz drücken.

Die Zuordnung liegt auf dem ESP32 und bleibt unabhängig von der Liste
„Favoriten“. Nur das verbundene Radio kann die Tasten belegen. Ändert sich
die Streamadresse eines Radio-Browser-Senders, den Treffer erneut speichern.
Teststand siehe [Testbericht §21](docs/TEST_REPORT.md).
