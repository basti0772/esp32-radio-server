# firmware/ – ESP32 Radio Server

Aktuell ist Etappe 4s mit [lokaler Webvorschau](../web/README.md).
Die Firmware- und Host-Buildskripte benötigen zusätzlich Python 3.12 oder 3.13
als `python` im PATH für die automatische Erzeugung von WebAssets.h/.cpp.
Bei manuellem Arduino-Build vorher `python web/tools/build_web.py --out <Sketchordner>`
vom Projektstamm aus ausführen. Für PlatformIO ist ein Pre-Skript konfiguriert.
Die Firmware umfasst außerdem die lokalen Sender und Menüs aus 3c sowie
den HTTPS-Proxy aus 3d. Build und Teststand siehe [PROJECT_STATUS.md](../PROJECT_STATUS.md).

## Zwei Arduino-Ziele ab 4s

Aus dem Projektstamm mit ESP32-Core 4.0.0, ohne Upload

```powershell
# Nur wenn die getrennte lokale RadioBuild-Installation verwendet wird
$env:ARDUINO_DIRECTORIES_DATA="$env:LOCALAPPDATA\RadioBuild\Arduino4"
& ./firmware/tools/compile_arduino_cli.ps1 -Target nodemcu-32s
& ./firmware/tools/compile_arduino_cli.ps1 -Target esp32s2
```

**Im Code bestätigt** · Standard bleibt NodeMCU-32S. Der zweite Build
ist für ein generisches ESP32-S2-Board mit 4 MiB Flash und nativem
USB-CDC, ohne vorausgesetztes PSRAM. Der S2 erscheint als
ESP32-S2 Radio Server und esp-radio-server-s2. Beide haben eigene
WLAN-Profile, Favoriten und Kopplungen. Der USB-Port kann zwischen
Bootloader und Anwendung wechseln. Vor dem Flash Chip und Port prüfen.
Binärdateien sind nicht zwischen den beiden Chiptypen austauschbar.
Die PlatformIO-Konfiguration gilt weiterhin nur für NodeMCU-32S.

## Flash-Aufteilung ab 4g

Voraussetzung ist ein ESP32 mit 4 MiB Flash. Das Buildskript verwendet
das Core-Profil `min_spiffs` und prüft die Partitionstabelle im Build.
PlatformIO ist für dasselbe Profil konfiguriert. Bei manuellen Builds
mit der Arduino CLI beide Optionen an `compile` übergeben

```text
--build-property build.partitions=min_spiffs --build-property upload.maximum_size=1966080
```

Vor der Umstellung das bisherige Layout prüfen und etwaige SPIFFS-Daten
extern sichern. SPIFFS verschiebt sich und schrumpft auf 128 KiB.
Diese Firmware nutzt dafür keinen Speicher. Beim Wechsel vom bisherigen
Standardprofil bleibt NVS an derselben Stelle. Per USB einschließlich
Partitionstabelle flashen, ohne vollständiges Löschen. Ein reines
Anwendungsupdate reicht für die Migration nicht aus.

Debug-Ausgaben bei Bedarf mit `kDefaultLogLevel = 3` in
`include/Config.h` und neuem Build aktivieren. Voreinstellung ist Info (2).

## Ausgangspunkt der Etappen 3a/3b

ESP32-Firmware für NodeMCU-32S (ESP32-WROOM-32, 4 MB Flash, kein
PSRAM): UDP-Discovery, TCP-SlimProto (HELO/Init/Heartbeat), minimaler
HTTP-/CometD-Server (3a) und **Internetradio-Wiedergabe im
Direkt-Streaming** (3b): Der ESP32 steuert `strm s`/`RESP`/`cont`,
das Radio holt den Stream selbst von der Station (kein Audio durch
den ESP32). Hardware-getestet hörbar ohne LMS (2026-12-12).
Grundlage: `docs/PROTOCOL.md`, `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`,
`docs/DIRECT_STREAMING.md`, `docs/STREAMING_ARCHITECTURE.md`.
Entscheidungen: D-018 bis D-029.

## Aufbau

```
firmware/
├── platformio.ini            PlatformIO (Board nodemcu-32s)
├── include/
│   ├── Config.h              feste, nicht geheime Werte (committet)
│   ├── Secrets.example.h     Vorlage
│   └── Secrets.h             lokale WLAN-Daten (gitignoriert!)
├── src/
│   ├── main.cpp              Setup/Loop, Zustandsmaschine, Status-Logs
│   ├── WifiManager.*         WLAN-Station, Reconnect, RSSI
│   ├── DiscoveryServer.*     UDP 3483 (Arduino-Socket)
│   ├── DiscoveryProtocol.*   reine TLV-Logik (host-testbar)
│   ├── SlimProtoServer.*     TCP 3483, HELO/SETD/STAT, 3b-Wiedergabe-Glue
│   ├── SlimProtoParser.*     reine Framing-/Builder-Funktionen (+RESP/META)
│   ├── PlaybackController.*  reine Wiedergabe-Logik/-Zustandsautomat (3b)
│   ├── StreamUrl.*           reine URL-/Request-/Redirect-Logik (3b)
│   ├── ScpiCommands.*        reiner SCPI-Parser (3b, s. docs/SCPI_COMMANDS.md)
│   ├── WebPage.*             reine HTML-Seite GET / (3b)
│   ├── HttpServer.*          TCP 9000, HTTP/CometD/JSON-RPC + Web-UI-Aktionen
│   ├── CometdProtocol.*      reine Bayeux-/Slim-Datenbausteine
│   ├── PlayerSession.*       Radio-Sitzung + HELO/STAT-Parser (rein)
│   └── Logger.*              Serien-Logging mit Leveln und Hexdump
├── test/host/test_main.cpp   Host-Unit-Tests (602 Checks)
└── tools/compile_arduino_cli.ps1   Kompilieren ohne PlatformIO
```

Reine Module (`DiscoveryProtocol`, `SlimProtoParser`, `PlayerSession`,
`CometdProtocol`, `StreamUrl`, `PlaybackController`, `ScpiCommands`,
`WebPage`) enthalten kein Arduino und werden auf dem PC getestet
(602 Checks, 0 Fehler). Die Wiedergabe nutzt `buildStreamStartCommand`
(Mess-Templates MP3/AAC), `parseRespHeaders` und `cont`; der
Default-Sender steht zentral in `Config.h`.

## Konfiguration

1. Ab 4d WLAN über USB mit [NET:WIFI](../docs/SCPI_COMMANDS.md#wlan)
   einrichten. Optional bleibt `include/Secrets.h` als lokale Vorgabe
   nutzbar. ESP32 und Radio müssen im Netz miteinander kommunizieren können.
2. Geräte-Flash/Passwörter bleiben lokal; feste Werte (Ports, Name
   `ESP32 Radio Server`, Version `7.999.999`) stehen in `Config.h`.

## Kompilieren und Flashen

Bevorzugt PlatformIO:

```
pio run
pio run -t upload
pio device monitor -b 115200
```

Auf diesem PC (kein PlatformIO, Arduino IDE vorhanden) wurde stattdessen
die gebündelte `arduino-cli` benutzt; das Skript spiegelt die Quellen in
ein temporäres Sketch-Verzeichnis und kompiliert mit
`esp32:esp32:nodemcu-32s`:

```
powershell -ExecutionPolicy Bypass -File firmware\tools\compile_arduino_cli.ps1
powershell -ExecutionPolicy Bypass -File firmware\tools\compile_arduino_cli.ps1 -Upload -Port COMx
```

**Flashen nur**, wenn der Port eindeutig zum ESP32 gehört (hier: CP2102
USB-UART, VID_10C4/PID_EA60 – dafür ist der Silicon-Labs-CP210x-Treiber
nötig). Kompilierergebnis und Flash-/RAM-Werte stehen in
`docs/TEST_REPORT.md` (Etappen 3a/3b). Der Computer-Port von COM3 (alter
Stand) war ein Arduino Uno und wurde nicht beschrieben.

## Praxis-Test mit dem Radio (Etappe 3a)

Voraussetzung: ESP32 läuft, ist im selben WLAN wie das Radio und hängt
per Serienmonitor (115200) am PC. LMS auf dem PC für den Test anhalten
(Dienst `squeezesvc` beenden), damit das Radio den ESP32 findet. Das
Radio **nicht** zurücksetzen und **kein** Firmware-Update annehmen
(falls das Radio eines anbietet: abbrechen – wir melden
`firmwareUpgrade: 0`).

1. Am Radio Serverliste öffnen: `ESP32 Radio Server` muss erscheinen
   (Discovery). Diesen Server auswählen.
2. Radio baut TCP zu 3483 auf; ESP32-Log muss `HELO received` mit
   `Model=baby` zeigen, danach `STAT STMt -> strm t` im Sekundentakt.
3. Verbindung ≥10 Minuten beobachten (Status-Logs alle 5 s: Heap, RSSI,
   Disconnects). Radio ausschalten/Server neu wählen → Reconnect-Log.
4. Menü „Eigene Musik“/Sender sind in 3a noch Stubs (leer) – das ist
   erwartet, kein Fehler.

**Wiedergabe (Etappe 3b):** Weboberfläche `http://<ESP32-IP>:9000/`
öffnen oder seriell `PLAY:START` senden. Der ESP32 löst die
Stations-IP per DNS auf, sendet `strm q` + `strm s` (Autostart `3`);
das Radio streamt direkt von der Station. Stop/Restart/Lautstärke:
Web-Buttons bzw. SCPI `PLAY:STOP`/`PLAY:START`/`PLAY:VOL`.
Befehle: `docs/SCPI_COMMANDS.md`; Ablauf: `docs/HARDWARE_TEST.md`.

Erfolg/Misserfolg mit Zeitpunkt und Screenshots/Textauszug der
ESP32-Serial-Logs an die Projekt-Dokumentation melden
(`docs/TEST_REPORT.md`), ohne MAC/IPs des Radios zu veröffentlichen.
