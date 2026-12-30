# ROADMAP

Acht Etappen vom leeren Repository bis zum ESP32-MiniServer. Etappe 2 ist in
die Unterstufen **2a** (Vorbereitung ohne Hardware) und **2b** (Mitschnitt mit
Hardware) geteilt. Jede Etappe wird einzeln umgesetzt, getestet, dokumentiert
und committet (siehe `AGENTS.md`).

---

## Etappe 1 – Initialisierung und Protokollrecherche

**Ziel:** Projektgerüst anlegen und das Gerät, seine Protokolle und vorhandene
Open-Source-Referenzen belastbar dokumentieren. Keine Implementierung, kein
Netzwerkzugriff auf das Radio.

**Aufgaben**

- Projektstruktur und Pflichtdateien anlegen.
- Hardware, Firmwarestand und Ökosystem recherchieren.
- SlimProto, Discovery, HTTP/JSON-RPC, CometD und Menü-Konzepte dokumentieren.
- Open-Source-Referenzen inklusive Lizenzen erfassen.
- ESP32-Anforderungen (Flash, PSRAM, Audio) abschätzen.
- Offene Fragen und Annahmen explizit festhalten.
- Lokales Git-Repository initialisieren.

**Akzeptanzkriterien**

- Alle Pflichtdateien vorhanden und inhaltlich gefüllt.
- Jede technische Aussage ist als bestätigt/plausibel/unbelegt markiert und
  mit Quelle versehen, soweit vorhanden.
- Testplan für Etappe 2 liegt vor.
- Lokaler Commit mit dem Titel
  `Stage 01 - Project initialization and protocol research`.

---

## Etappe 2a – Vorbereitung der Testumgebung ohne Hardware

**Ziel:** Die Umgebung, Werkzeuge und Dokumentation so vorbereiten, dass der
spätere Anschluss des Radios reproduzierbar und ohne Firmwareänderung erfolgen
kann. Kein realer Hardwaretest.

**Aufgaben**

- Entwicklungsumgebung lesend prüfen (Python, Git, Wireshark, Npcap, TShark,
  PowerShell, Ethernet-Adapter).
- Netzwerkaufbau für Windows 11 dokumentieren (ICS, NAT, Alternativen).
- Analysewerkzeuge für Adapterauswahl, Aufnahme und PCAP-Auswertung
  implementieren.
- Synthetische Testdaten erzeugen und die Werkzeuge damit automatisiert testen.
- Anleitung für den ersten Hardwareanschluss schreiben.

**Akzeptanzkriterien**

- Umgebungsprüfung dokumentiert; fehlende Programme benannt.
- Werkzeuge implementiert und getestet (synthetische Daten).
- `docs/NETWORK_SETUP.md`, `docs/TOOLS.md`, `docs/TEST_REPORT.md` und
  `docs/FIRST_HARDWARE_CONNECTION.md` liegen vor.
- Keine Änderung an Netzwerk, Firewall, Radio oder Firmware.
- Commit: `Stage 02a - Test environment preparation without hardware`.

---

## Etappe 2b – Mitschnitt und Vergleich mit Lyrion Music Server

**Ziel:** Verstehen, was das Radio im echten Betrieb sendet und erwartet, indem
der Datenverkehr zwischen Radio und einem vorhandenen Lyrion Music Server
mitgeschnitten und ausgewertet wird.

**Aufgaben**

- Vorhandenen LMS im lokalen Netz als Referenz nutzen (keine Neuinstallation
  ohne Zustimmung).
- Mitschnitt des Radio-Verkehrs (Discovery, SlimProto, HTTP, CometD) erstellen.
- HELO-Payload, Geräte-ID, Capabilities und Firmwarestring extrahieren.
- Discovery-Austausch und TLS/HTTP-Verhalten dokumentieren.
- Verhalten bei Direkt-Streaming und Menüaufrufen beobachten.
- Erkenntnisse in `docs/PROTOCOL.md` und `docs/RESEARCH.md` nachziehen.

**Akzeptanzkriterien**

- Mindestens ein vollständiger Verbindungsaufbau ist dokumentiert.
- Alle offenen Fragen aus Etappe 1 sind beantwortet oder begründet vertagt.
- Mitschnitte sind anonymisiert (MAC-Adressen/IPs) und nicht im Commit.
- Testfälle aus `docs/TESTPLAN.md` sind ausgeführt und bewertet.
- Commit: `Stage 02b - Capture and comparison with Lyrion Music Server`.

**Grenzen:** Keine Firmware-Updates, kein Factory-Reset, keine Scans fremder
Netze.

---

## Zwischenetappe – Direkt-Streaming-Analyse (vor Etappe 3)

**Ziel:** Ermitteln, ob das Squeezebox Radio Internetradio direkt von
Streamingservern empfangen kann, ohne dass LMS die Audiodaten weiterleitet
(Proxy), und daraus eine ESP32-ready-Spezifikation ableiten. Zwischenetappe
nach Etappe 2b, vor Etappe 3, mit eigenem lokalen Commit (Titel s. u.).

**Aufgaben**

- Analyse vorhandener Mitschnitte (Versuche 1–5) zum Streaming-Verhalten.
- Klassifizierung von Direktstreaming (Autostart 3, HTTP-MP3/AAC) versus
  Proxy-Streaming (Autostart 1, HTTPS ohne CanHTTPS).
- Ableitung der minimalen SlimProto-Sequenz für Direkt-Playback
  (`strm s` / `RESP` / `cont` / `STAT`, s. `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`).
- Erstellung der Dokumentation `docs/DIRECT_STREAMING.md`,
  `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`, `docs/TESTED_RADIO_STATIONS.md`.
- ESP32-Empfehlung: HTTP-Direct-Streaming als Steuerung nur, kein Audio-
  Forwarding, kein TLS-Client im Basisumfang (siehe `docs/DIRECT_STREAMING.md` §7).

**Akzeptanzkriterien**

- Analyseergebnisse in `docs/DIRECT_STREAMING.md` und
  `docs/TESTED_RADIO_STATIONS.md` liegen vor.
- SlimProto-Sequenz für Direkt-Playback ist spezifiziert und kreuz-
  referenziert.
- ESP32-Implementierungsempfehlung steht in `docs/DIRECT_STREAMING.md` §7.
- Der Radio-Firmware bleibt unverändert (7.7.3 r16676); keine Änderungen,
  kein Reset, kein Firmware-Eingriff.
- Commit: `Stage 02c - Direct streaming analysis`.

**Grenzen:** Keine Firmware-Updates, kein Factory-Reset, keine Scans
fremder Netze.

---

## Etappe 3a – ESP32-Server-Implementierung (ersetzt Python-Etappe 3)

**Ziel:** Erste ESP32-Firmware (NodeMCU-32S, Arduino-ESP32, C++): Das
Radio findet den ESP32 per UDP-Discovery, baut SlimProto auf, HELO
wird verarbeitet, Verbindung bleibt stabil. Entscheidung D-019:
Die ursprünglichen Python-Etappen 3–6 entfallen als eigener Prototyp;
ihre Inhalte gehen in 3a/3b und die spätere Menü-Etappe über.
Netzaufbau: ESP32 + Radio im selben WLAN (Router-DHCP), ESP32 nur
Station-Modus, Servername `ESP32 Radio Server`. Keine Wiedergabe in
3a (das ist 3b), kein Access-Point/NAT/Proxy. Radio-Firmware
unverändert.

**Aufgaben**

- WLAN-STA (lokale `Secrets.h`, gitignoriert), Reconnect, RSSI-Log.
- UDP-Discovery 3483 wie LMS (`NAME/JSON/VERS/UUID`, D-020).
- TCP-SlimProto 3483: Framing beider Richtungen, Fragmentierung,
  HELO/SETD/STAT, Init (`setd`/`aude`), `STMt`→`strm t`.
- Minimal-HTTP 9000: Info-Seite, CometD-Bootpfad (`serverstatus`,
  `firmwareupgrade` ohne URL), JSON-RPC-`serverstatus`; Rest geloggt.
- Zustandsmaschine + mehrstufiges Serien-Logging (115200 Baud).
- Host-Unit-Tests (Discovery, Parser, Framing, Byte-Order, Grenzen).

**Akzeptanzkriterien**

- Firmware kompiliert; ESP32 im WLAN; Ports 3483/9000 bereit.
- Radio erkennt/baut Verbindung auf (manueller Test), HELO korrekt,
  ≥10 min stabil, Reconnect verarbeitet. Hardwaretests gesondert
  als solche gekennzeichnet (keine Scheinerfolge).
- Commit: `Stage 03a - ESP32 server implementation`.
- Nächste Etappe 3b umgesetzt (s. u.): fester HTTP-MP3-Direktstream
  (`strm s`/`RESP`/`cont` nach `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`).

---

## Etappe 3b – Erste Internetradio-Wiedergabe (Direkt-Streaming)

**Ziel:** Das Radio spielt über den ESP32-Server einen Internetradio-
Sender im **Direkt-Streaming** hörbar ab (das Radio holt den Stream
selbst; der ESP32 steuert nur – kein Audio-Proxy, kein Decoding).
Aufbau auf der 3a-Firmware (Discovery/SlimProto/CometD unverändert
weiterverwendet). Radio-Firmware 7.7.3 r16676 bleibt unverändert;
kein LMS im Finaltest nötig.

**Aufgaben**

- Zentrale Sender-Konfiguration (Name/URL/Format/Bitrate) in
  `Config.h` als Startwert; Laufzeitänderung über Weboberfläche und
  SCPI (`PLAY:URL`). Default: SomaFM Groove Salad HTTP-MP3 128 kbit/s.
- `strm q` + `strm s` (Autostart `'3'`) in Messform, DNS-Auflösung im
  ESP32 (IPv4), `RESP`-Auswertung (2xx/3xx/4xx), `cont` mit
  icy-metaint, Redirect-Folge (max. 3), `META`/`DSCO`/`STAT`-Behandlung,
  RESP-Timeout 10 s. HTTPS nur mit `CanHTTPS` (D-018).
- Minimale Weboberfläche (`GET /`, ohne JS/externe Ressourcen): Status,
  Playername, URL/Name, Play/Stop/Restart, Lautstärke, Fehler, Heap,
  RSSI, Uptime.
- Serielle SCPI-Diagnose (`*IDN?`, `*RST`, `SYST:*`, `NET:*`,
  `PLAY:*`), begrenzte Zeilenlänge, keine WLAN-Secrets in Logs.
- Lautstärke über Web/SCPI als `audg` (LMS-Lautstärke-Mapping).
- Host-Tests erweitert (URL/Request/RESP/Redirects, Zustandsautomat,
  SCPI-Parser, WebPage, Volumen-Mapping) – PC-lauffähig.

**Akzeptanzkriterien**

- Kompiliert ohne PSRAM (`nodemcu-32s`); automatisierte Tests grün.
- Radio akzeptiert ESP32-Server; Sender per Web-UI startbar; **hörbar**
  gespielt (Nutzerbestätigung); Start/Stop/Lautstärke funktionieren.
- ≥15 min stabile Wiedergabe; kein LMS im Finaltest; Speicherstände
  vor/während/nach Wiedergabe dokumentiert; Direkt- vs. Proxy-Weg
  explizit geklärt (Direkt bestätigt → kein Proxy in 3b).
- Commit: `Stage 03b - First internet radio playback (direct streaming)`.

**Nicht in 3b:** vollständige Radio-Menüs, große Senderlisten,
Favoriten/Radio Garden, HTTPS-Proxy, OTA, eigener AP, Transcoding.

---

## Etappe 3c – Native Radio-Menusteuerung mit Senderliste

**Ziel:** Das Squeezebox Radio wird vom Gerät selbst bedienbar: Im
Radio-Menue Sender auswählen, abspielen, wechseln, stoppen und die
Lautstaerke einstellen – ohne LMS. Aufbau auf der 3b-Firmware
(Direkt-Streaming, `PlaybackController` als einziger Wiedergabepfad);
Radio-Firmware 7.7.3 r16676 bleibt unverändert.

**Aufgaben**

- Kleine persistente Senderdatenbank auf dem ESP32: eingebaute
  HTTP-MP3/AAC-Sender mit stabilen IDs, Favoriten, Zuletzt-gespielt
  (MRU, max. 10). Fallback: eingebaute Liste nach jedem Boot.
- CometD/SlimBrowse-Menues fuer das Radio: Hauptmenue (Internetradio,
  Favoriten, Zuletzt gespielt), Senderlisten (paginiert), Auswahl =
  Start ueber denselben Pfad wie Web/SCPI. Play/Stop/Pause und
  Lautstaerke (`mixer`) vom Radio verarbeiten; Playerstatus mit
  Sendername/`current_title` + `remote` pushen.
- Web-Oberflaeche: Senderliste mit Play und Favorit-Umschaltern,
  Zuletzt-gespielt-Ansicht; URL-Eingabe als benutzerdefinierten
  Sender persistieren.
- SCPI: `STAT:COUN?`, `STAT:LIST?`, `STAT:SEL <id>`/`STAT:SEL?`,
  `STAT:NAME?`, `STAT:URL?`, `STAT:FAV:LIST?`, `STAT:FAV:ADD <id>`,
  `STAT:FAV:DEL <id>`, `STAT:REC:LIST?` (Bestandsbefehle unverändert).
- Nur HTTP-Direkt-Sender einbauen (MP3/AAC). HTTPS-Sender bleiben
  dokumentiert vertagt (Etappe 3d, Proxy); kein Proxy/Transcoding.

**Akzeptanzkriterien**

- Kompiliert ohne PSRAM; Host-C++- und Python-Tests gruen.
- Hardwaretest (freigabepflichtiges Flashen getrennt): Sender am Radio
  auswaehlen und hoerbar abspielen, wechseln (≥30 Wechsel),
  Stop/Volume am Radio, Favoriten setzen, Persistenz nach
  ESP32-Neustart, ≥30 min stabile Wiedergabe. Ergebnisse erst nach
  Beobachtung als *bestaetigt* werten.
- Commit: `Stage 03c - Native radio menu station control`.

**Nicht in 3c:** HTTPS-Proxy, HLS/AAC-Erweiterung, vollstaendige
ICY-Metadaten, Radio Garden, grosse Online-Verzeichnisse,
vollstaendiger Sender-Editor/Import-Export, OTA, eigener AP.

---

## Etappe 3d – Erweiterte Streaming-Unterstützung

**Ziel:** Der ESP32 spielt auch HTTPS- und Playlist-Sender sowie
MP3/AAC mit ICY-Titelanzeige - ohne LMS, ohne Decoding/Transcoding
auf dem ESP32, ohne Radio-Firmware-Eingriff. Gliederung:
3d.1 Stream-Auflösung, 3d.2 HTTP/HTTPS-Proxy + AAC, 3d.3 ICY-
Metadaten/Titelanzeige, 3d.4 Speicher, Wiederverbindung und Tests.
Direkt bleibt bevorzugt; der Proxy ist auf den konfigurierten
Sender und das eine verbundene Radio beschränkt (kein offener Proxy).

**Aufgaben**

- 3d.1: Zentraler `StreamResolver` (rein): Redirects 301/302/303/
  307/308 (relativ/absolut, max. 5, Schleifenerkennung), M3U/PLS
  (max. 8 KB), Content-Type-/Formatklassifikation, HLS erkannt und
  als nicht unterstützt gemeldet (`docs/STREAM_RESOLVER.md`).
- 3d.2: Speicher-sparender Einzel-Stream-Proxy (HTTP/HTTPS,
  Modus AUTO/DIRECT/PROXY je Sender, fester Ringpuffer 4/8/16/32 KB
  konfigurierbar, Default 16 KB), Chunked-Dekodierung, TLS mit
  CA-Bundle und NTP-Zeitsync (Zertifikatsprüfung immer aktiv, kein
  Insecure-Fallback), AAC nur als ADTS (MP4-Container abgelehnt)
  (`docs/HTTPS_PROXY.md`, `docs/AUDIO_FORMATS.md`).
- 3d.3: ICY-Felder (`icy-name/-description/-br/-genre/-metaint`,
  `StreamTitle`/`StreamUrl`) auch bei fragmentierten Blöcken
  parsen, begrenzt speichern/normalisieren (UTF-8/Latin-1),
  Titel/Interpret anzeigen; Durchleitung unverändert nur bei
  belegter Radio-Unterstützung (`docs/ICY_METADATA.md`).
- 3d.4: Begrenzte Wiederverbindung (max. 5, Backoff, Abbruch bei
  Stop/Senderwechsel), erweiterte Zustände/Fehlercodes
  (`docs/RECONNECTION.md`), Senderdatenbank v2 rückwärtskompatibel,
  Web/SCPI-Diagnose (`PLAY:MODE/FORMAT/BITR/TITLE/ARTIST/BUF/RX/TX/
  RECON/URL:RES`, `SYST:HEAP:MIN/MAXBLOCK`), Speicher- und
  Stabilitätsmessungen, Host-Tests für alle reinen Bausteine.

**Akzeptanzkriterien**

- Kompiliert ohne PSRAM; Host-C++- und Python-Tests grün; reine
  Bausteine (Resolver, Redirects/Schleifen, M3U/PLS, Chunked, ICY,
  Ringpuffer, Controller/SCPI/Web, Senderdatenbank v1↔v2)
  host-getestet.
- Hardwarematrix **nach ausdrücklicher Freigabe** (Flash getrennt):
  HTTP/HTTPS mit MP3 und AAC, HTTP→HTTPS-Redirect, M3U, PLS, ICY-
  Anzeige, Senderwechsel, Unterbrechung/Wiederverbindung,
  ≥60 min HTTPS, gleichzeitige Radio-/Web-Bedienung, Betrieb ohne
  LMS. Nicht ausgeführte Punkte bleiben als offen markiert.
- Speicherstände (Heap frei/min/größter Block, Ringgröße,
  Verbindungszähler, Flash/RAM) für Boot/WLAN/Player/Direkt/TLS/
  Proxy/Web parallel/Senderwechsel/Stop dokumentiert.
- Commit: `Stage 03d - Extended streaming support`.

**Nicht in 3d:** HLS-Wiedergabe, Transcoding/Decoding auf dem ESP32,
OTA, eigener AP, Radio Garden, Online-Senderverzeichnisse,
vollständiger Sender-Editor, Etappe 4a.

---

## Etappe 4a – Radio Browser am ESP32

**Ziel:** Das bestehende Radio über die serielle Schnittstelle um eine
reine Verzeichnissuche ergänzen. SlimProto, CometD, Wiedergabe, WLAN,
NVS und Gerätemenüs bleiben unverändert. Kein weiteres Verzeichnis.

**Akzeptanzkriterien**

- Eigener RadioBrowserClient mit automatischer Mirror-Wahl, Ausweichserver,
  HTTPS, User-Agent, Zeitgrenzen und Fehlerantworten.
- Suche nach Name, Ländercode, Sprache, Genre sowie Top nach Klicks.
  `hidebroken=true`, Limit und Offset konfigurierbar, höchstens zehn
  Treffer je Seite, UTF-8 und bevorzugt `url_resolved`.
- SCPI für Suche, Blättern und Details. Keine vollständige Datenbank.
- Build NodeMCU-32S ohne PSRAM, Hosttests, Python-Tests und Anleitung.
  Geräteprüfung separat ausweisen. Kein Flash im Übernahmeauftrag.
- Commit: `Stage 04a - Radio Browser integration`.

---

## Etappe 4b – Radio-Browser-Sender am Radio auswählen

**Ziel** – Treffer aus 4a im nativen Internetradio-Menü anbieten und
über den bestehenden Player starten. Web-UI bleibt aus.

**Akzeptanzkriterien**

- Einstieg Radio Browser, Listen mit Blättern und Zugriff auf die
  aktuelle SCPI-Suche. Nur passende Treffer sind abspielbar.
- Auswahl am Gerät und per SCPI ohne automatische Speicherung in NVS.
  Keine Wiedergabe einer anderen Station über veraltete Menü-IDs.
- Hosttests, ESP32-Build, dokumentierte Bedienung und getrennte
  Hardwareprüfung nach Freigabe.
- Commit: `Stage 04b - Radio Browser station playback`.
- Wartung des veröffentlichten Stands 4b bei PSA −141. Regressionstest
  der Suche mit verbundenem Player und nach mehreren Seitenwechseln.
  Commit `Fix Radio Browser TLS memory pressure on ESP32`.
- Langzeitprüfung 0.6.1 dokumentieren. Commit `Document Radio Browser and HTTPS endurance tests`.
- Wartung 0.6.2 · Stillstand erkennen, Socketfehler unterscheiden,
  Wiederanläufe begrenzen und HTTPS-Dauerlauf mit zwei Anbietern prüfen.
  Commit `Recover stalled ESP32 proxy streams with bounded retries`.

## Etappe 4c – 50 Sender pro Radio-Browser-Liste

- Bis zu 50 Treffer pro Radiomenü, API-Abrufe weiterhin höchstens zehn.
- Nachladen zwischen Schleifendurchläufen beim CometD-Streaming, stabile
  Auswahl über Blockgrenzen und Vor/Zurück um 50. SCPI unverändert.
- Hosttests, ESP32-Build, Gerätemessung und Prüfung des Anzeigestands.
- Commit `Stage 04c - Browse 50 Radio Browser stations per menu page`.
- Wartung 0.7.1 · Senderanzeige nach ESP32-Neustart und beim Wechsel
  prüfen. Commit `Restore Now Playing updates after ESP32 reconnect`.

## Etappe 4d – WLAN über die serielle Konsole

- WLAN ohne Flashen setzen, nach Neustart prüfen und bei Erfolg dauerhaft
  übernehmen. Bisherige Einstellung als Rückfall. Keine Passwortausgabe.
- Hosttests, ESP32-Build, Gerätetest und Anleitung für Betrieb ohne PC.
- Commit `Stage 04d - Configure ESP32 WiFi over serial SCPI`.

## Etappe 4e – Stationstasten am Radio

Ziel und Abnahme nach Nutzerauftrag vom 19.12.2026

- Tasten 1–6 durch langes Drücken am Radio belegen und kurz abrufen.
- Lokale Sender und Radio-Browser-Treffer unabhängig von der Suchseite
  speichern. Keine Belegung per SCPI oder Web und keine Radio-Firmwareänderung.
- Hosttests, ESP32-Build und Stand des Gerätetests getrennt dokumentieren.

Commit-Titel `Stage 04e - Assign and recall station presets on the radio`

## Etappe 4g – Flash-Speicher optimieren (auf Nutzerwunsch vor 4f)

- Flash und bisherige Aufteilung am ESP32 prüfen. Mindestens 500 KB
  zusätzlichen Programmplatz ohne Hardwarewechsel bereitstellen.
- NVS für WLAN, Sender und Favoriten erhalten. Debug-Ausgaben reduzieren,
  Web-UI ausgeschaltet lassen und die Radio-Firmware unverändert lassen.
- Build, Flash, Überprüfung der Partitionen und Funktionstest dokumentieren.

Commit-Titel `Stage 04g - Expand ESP32 application slots and reduce debug logging`

## Etappe 4h – Favoriten am Radio

Auf Nutzerwunsch vor 4f. Über das Kontextmenü lokale Sender und
Radio-Browser-Treffer hinzufügen und entfernen. Favoriten dauerhaft
speichern, bestehende Sender und Stationstasten erhalten. Fehlerfälle
und Speichergrenzen testen. Gerätetest getrennt ausweisen.

Commit-Titel `Stage 04h - Manage station favorites from the radio`

## Etappe 4i – Freie Sendersuche am Radio

Auf Nutzerwunsch nach 4h. Native Texteingabe für den Sendernamen,
Radio-Browser-Abfrage mit UTF-8 und bestehenden Seitenfunktionen.
Leere, ungültige und zu lange Eingaben ohne API-Aufruf abweisen.
Build, Hosttests, ESP32 und physische Eingabe getrennt bewerten.

Commit-Titel `Stage 04i - Search Radio Browser by name on the radio`

## Etappe 4j – Senderdetails in der Wiedergabeansicht

Auf Nutzerwunsch nach 4i. Titel, Interpret, Sendername, Favoritenstatus,
Land, Genre, Format, Bitrate und Logo nach Verfügbarkeit anzeigen.
Änderungen an das Radio melden. Stationstasten und bisherige Senderdaten
erhalten. Softwareprüfung und tatsächliche Darstellung getrennt bewerten.

Commit-Titel `Stage 04j - Show station details and artist on Now Playing`

## Webprojekt 4q–4z · Auftrag vom 19.12.2026

4j ist der lokale Ausgangsstand. Für 4k–4p liegen keine eigenständigen
Etappen vor. 4q folgt auf ausdrücklichen Auftrag, 4f bleibt zurückgestellt.
Verbindliche Entwürfe stehen in [WEB_UI](docs/WEB_UI.md),
[WEB_API](docs/WEB_API.md) und [WEB_INSTALLER](docs/WEB_INSTALLER.md).

**Abnahme je Etappe** · Änderungen klein halten, neue Unit-Tests ergänzen,
Python- und C++-Hosttests ausführen, Firmware bauen, Flash, statischen RAM
und verfügbare Laufzeitwerte vergleichen. Diff und private Daten prüfen.
PROJECT_STATUS, STATUS, CHANGELOG, ROADMAP, DECISIONS und Testbericht
aktualisieren. Testgrenzen nennen und lokal mit vorgegebenem Titel
committen. Kein Push oder Deployment ohne Auftrag.

### 4q – Bestandsaufnahme und Architektur

Lokalen und öffentlichen Stand, Module, Werkzeuge, Speicher, bisherige
Steuerwege und Risiken erfassen. Gemeinsame Verzeichnisstruktur, API,
Zugriffsschutz und Testplan definieren. Keine Laufzeitänderung.

Commit-Titel `Stage 04q - Plan shared web architecture and record resource baseline`

### 4r – Lokale Weboberfläche

Stand 19.12.2026 · Implementiert, Host- und Browserprüfung bestanden.
Geräteprüfung und Grenzen siehe TEST_REPORT §27. Nächste Etappe 4s.

Gemeinsame HTML-, CSS-, JS- und SVG-Quellen mit responsivem Hi-Fi-Layout
und synthetischen Beispielen. Gzip-Generator in Python, deterministische
Flash-Arrays, MIME-Typen und ETags. Alte GET-Aktionen abtrennen. Offline
im Browser und in Fragmenten auf Port 9000 prüfen. Keine echten
Steuerbefehle vor 4s. Größenvergleich und Wiederholungsbuild.

Commit-Titel `Stage 04r - Embed a responsive offline radio interface`

### 4s – HTTP-SCPI und Status-API

USB- und HTTP-Dispatcher gemeinsam nutzen. Status, Positivliste,
USB-Kopplung, Token, Host, Origin, CORS, CSRF, Limits, Fehler und
Legacy-Pfade gemäß WEB_API prüfen. Keine Zustandsänderung via GET.
Negativtests und Regression der Logitech-Sitzung vor Freischaltung.

Commit-Titel `Stage 04s - Secure HTTP commands and expose player status`

### 4t – Radiofernsteuerung

Start, Stopp, entprellte Lautstärke, Senderwechsel, sechs Schnellwahlen,
Metadaten und Bildfallback anbinden. Mute nur bei Geräteunterstützung.
Polling 3/15 Sekunden, Timeout und Wiederanlauf. Abgleich mit Bedienung
am Radio, Offline-Fall und ausgeblendetem Tab.

Commit-Titel `Stage 04t - Connect playback controls and live metadata`

### 4u – Senderverwaltung

Paginierte Sender, Favoriten, Radio-Browser-Suche, flüchtige Titelhistorie,
System und Diagnose. Suchschritte begrenzen und veraltete IDs ablehnen.
Tests für Parallelzugriffe, volle Listen, Ausfälle, HTTPS und Heap.

Commit-Titel `Stage 04u - Add paged stations favorites search and history`

### 4v – GitHub-Pages-Webseite

Teilauftrag vom 30.12.2026 · Auf Nutzerwunsch WLAN über USB, Terminal
und Veröffentlichung vorgezogen. 4t, 4u und übrige 4v-Ziele bleiben offen.

Projektübersicht, Hardware, Installation, WLAN, gemeinsame Radioansicht,
Terminal und Dokumentationslinks in einer lokal getesteten Pages-Ausgabe.
Nur eingegebene Ziele, Verbindungsprobe, HTTPS-/LAN-Grenzen, Direktlink.
Browserdokumentation neu prüfen, Kompatibilitätsmatrix erstellen.

Commit-Titel `Stage 04v - Prepare the shared GitHub Pages interface`

### 4w – Firmware-Build und Web-Flasher

30.12.2026 · Nutzerauftrag für die Veröffentlichung des Installers
mittels GitHub Actions und Pages. Weitere Etappen bleiben offen.

Saubere, versionierte Firmware aus öffentlichen Quellen erzeugen.
Manifest aus Builddaten, Offset- und Partitionsprüfung, ESP Web Tools,
Versionswahl, Fortschritt, Fehler, BOOT/RESET und Treiberhilfe.
Erhalt von NVS bei kompatiblen Updates und explizite Löschbestätigung
prüfen. Keine Veröffentlichung.

Commit-Titel `Stage 04w - Prepare verified browser installation artifacts`

### 4x – USB-SCPI und WLAN-Assistent

Web Serial 115200, exklusiver Portzugriff, Logfilter, Terminal,
WLAN-Validierung, PENDING, Neustart nach Bestätigung, Wiederverbinden,
Profilprüfung, IP und lokaler Link. Test mit synthetischen Geheimnissen
und Abbruchfällen ohne Protokollierung.

Commit-Titel `Stage 04x - Add USB terminal and WiFi setup wizard`

### 4y – GitHub Actions

Versionen und Abhängigkeiten fixieren. Tests, Assets, Firmware,
Speicherbericht, Manifest, Prüfsummen, Releases und Pages vorbereiten.
Nur Release-Tag oder manueller Auslöser für Veröffentlichung. Keine
bestehenden Releases überschreiben. Berechtigungen und Trockenlauf prüfen.

Commit-Titel `Stage 04y - Prepare reproducible CI and release workflows`

### 4z – Integration und Optimierung

Lokale und Pages-Variante am Desktop und Smartphone testen, Installations-
und Updatepfade prüfen. Speicher und Antwortzeiten optimieren. Direkt-
und HTTPS-Wiedergabe, parallele Browser, CometD, Suche, Favoriten, Tasten,
WLAN-Reconnect und Fragmentierung gegen 4q vergleichen. Offene Tests
benennen, Dokumentation und Release-Kandidaten lokal fertigstellen.

Commit-Titel `Stage 04z - Validate and optimize the integrated web release`

## Etappe 4f – Stabilität und Gerätetest (zurückgestellt)

Tasten, Anzeige, Wiederverbindung und Speicherverlauf am Radio prüfen.
Den abgebrochenen 24-Stunden-Lauf nur nach neuem Auftrag starten.

## Etappe 4 – SlimProto-Grundlagen (Python, historisch, siehe D-019)

**Ziel:** TCP-Verbindung auf Port 3483, HELO-Parsing und grundlegende
Steuerung.

**Aufgaben**

- TCP-Server mit korrektem Framing (Client- und Serverrichtung).
- HELO parsen, Gerät registrieren, `SETD`-Namensabfrage beantworten.
- `STAT` verarbeiten, `strm` senden, Keepalive (`strm t`) beantworten.
- `aude`/`audg` für Lautstärke.
- Automatisierte Protokoll-Tests mit simuliertem Client.

**Akzeptanzkriterien**

- Simulierter Client kann sich verbinden und wird korrekt geloggt.
- Ein echtes Radio verbindet sich und bleibt verbunden (manueller Test).
- Commit: `Stage 04 - SlimProto basics`.

---

## Etappe 5 – Internetradio-Wiedergabe

**Ziel:** Das Radio spielt einen vom eigenen Server vermittelten
Internetradio-Stream ab (Direct Streaming).

**Aufgaben**

- `strm` mit `autostart 2/3` und Remote-URL erzeugen.
- `RESP`/`cont`-Ablauf und ICY-Metadaten behandeln.
- Codec-/HTTPS-Fähigkeiten des Radios berücksichtigen.
- Fehlerfälle: Timeout, 404, nicht unterstützter Codec, TLS-Fehler.

**Akzeptanzkriterien**

- Mindestens ein Sender spielt auf dem echten Radio.
- Fehlerfälle sind getestet und dokumentiert.
- Commit: `Stage 05 - Internet radio playback`.

---

## Etappe 6 – Senderlisten, Favoriten und Menüs

**Ziel:** Das Radio zeigt eigene Senderlisten und Favoriten im Jive-Menü.

**Aufgaben**

- JSON-RPC-Endpunkt (`/jsonrpc.js`) mit den nötigen Queries.
- CometD-Handshake und Subscriptions für Menü- und Statusupdates.
- SlimBrowse-Antworten für Hauptmenü, Senderliste, Favoriten.
- `displaystatus` für kurze Hinweise.
- Persistente Senderliste (Datei oder SQLite).

**Akzeptanzkriterien**

- Menü erscheint auf dem Radio, Sender lassen sich auswählen und starten.
- Favoriten bleiben nach Neustart erhalten.
- Commit: `Stage 06 - Station lists, favorites and menus`.

---

## Etappe 7 – ESP32-Portierung (Arduino)

> Durch Etappe 3a (D-019) vorgezogen; die folgenden Aufgaben gelten
> als in 3a/3b begonnen und sind hier nur noch als Ausbaustufe zu lesen.

**Ziel:** Die Serverfunktionen auf ESP32 bringen.

**Aufgaben**

- Auswahlboard (ESP32-WROVER/S3 mit PSRAM) und Speicherbedarf prüfen.
- UDP-Discovery, TCP-SlimProto und HTTP/JSON-RPC portieren.
- WLAN-Konfiguration, Senderliste im Flash.
- Speicher- und Stabilitätstests.

**Akzeptanzkriterien**

- Radio verbindet sich mit dem ESP32 und spielt einen Sender.
- Speicherverbrauch und Grenzen sind dokumentiert.
- Commit: `Stage 07 - ESP32 Arduino port`.

---

## Etappe 8 – Web-UI, WLAN, Persistenz und OTA

**Ziel:** Bedienbarer, updatefähiger MiniServer.

**Aufgaben**

- Web-UI zur Konfiguration von WLAN, Sendern und Favoriten.
- Persistenz (NVS/Dateisystem) und Import/Export.
- OTA-Update-Mechanismus.
- Sicherheitsbetrachtung (keine Default-Passwörter, kein offenes OTA).

**Akzeptanzkriterien**

- Konfiguration ist ohne Neuflashen möglich.
- OTA-Update funktioniert und ist abgesichert.
- Abschlussdokumentation und Commit:
  `Stage 08 - Web UI, WLAN, persistence and OTA`.
