# CHANGELOG

## 2026-12-31 · 4t · 0.17.1-stage04t

- ICY-Text endet bei Größenbegrenzung an einer Zeichengrenze. Auch
  nach Konvertierung einzelner Latin-1-Bytes bleiben UTF-8-Zeichen ganz.
- CometD ersetzt ungültige Bytes in JSON-Textfeldern durch Fragezeichen.
  Audio, ICY-Durchleitung und WLAN-Verhalten bleiben unverändert.
- Regressionstests für Titel, Sonderzeichen und CometD ergänzt.

## 2026-12-31 · 4t · Wiederholungsmessung

- Trennungsgründe im lokalen USB-Messskript ergänzt. Direktlauf und
  erfolgreichen einstündigen HTTPS-Wiederholungslauf dokumentiert.

## 2026-12-30 · 4t · 0.17.0-stage04t

- Gerätefrontend und Bedien-API im Standardbuild deaktiviert, optional
  baubar. Pages-Installer baut ohne eingebettete Webdateien.
- Weniger statischer RAM für Senderstatus und SlimProto. Playlistpuffer
  erst bei Bedarf. HTTP-Body und Proxy-Daten mit weniger Kopien.
- USB-Speichermessung, lokales Messskript und Ringtests bis 64 KiB.
  Standard 16 KiB und loopTask 32 KiB beibehalten.
- Roadmap auf Bedienung direkt am Radio ausgerichtet.

## 2026-12-30 · Teilauftrag 4v · 0.16.0-usb

- Hinzugefügt · GitHub Pages in docs/, USB-WLAN-Dialog, Diagnose,
  Mock-Port, Anleitung und PROJECT_STATE.md.
- Geändert · SSID, MAC, Scan und Profiltestergebnis am ESP32 abfragbar.
  Scan-Speicher nach der Startdiagnose freigegeben.


## 2026-12-30 · GitHub-Ausgabe 4s

- Bereinigter Stand 41fee2c mit aktualisierter Übersicht und S2-Teststatus.

## 2026-12-30 · 4s · S2-Gerätetest

- **Hinzugefügt** · Sicherung, Flash-Verifikation und Grenzen des
  S2-Hardwaretests in TEST_REPORT §30 dokumentiert. Firmware unverändert.

## 2026-12-30 · 4s · Stabilitätskorrektur 0.15.1

- **Hinzugefügt** · RadioSocket.h und RadioTransport.h für begrenzte
  Sendewarteschlangen, USB-Zeitmessungen, playback_report.py und Tests.
- **Geändert** · Keepalive bevorzugt bedienen, bei Empfangsstille trennen
  und nach ungeplantem Verlust einmalig beim gleichen Player fortsetzen.
  Grenzen und Gerätetest siehe RECONNECTION §6 und TEST_REPORT §29.

## 2026-12-21 · 4s · Zweiter Abbruch

- **Bestätigt** · Neustartangabe und Zeitfolge des zweiten Ausfalls
  in TEST_REPORT §28 und den Statusdateien ergänzt.

## 2026-12-21 · 4s · Netzwerkdiagnose

- Nutzerbeobachtung zum roten Funksymbol und Quellen in TEST_REPORT
  und RESEARCH ergänzt. Keine Geräteänderung.

## 2026-12-21 · 4s · Verbindungsabbruch

- **Bestätigt** · Zeitfolge aus dem USB-Monitor in TEST_REPORT §28
  und den Statusdateien dokumentiert. Keine Änderung der Firmware.

## 2026-12-21 · 4s · Untersuchung der Antwortzeiten

- **Bestätigt** · USB-Monitor um Zeitlücken, unvollständige Schreibvorgänge,
  CometD- und Proxy-Ereignisse erweitert. CSV-Kopfzeile korrigiert.
  Kurztest und Grenzen in TEST_REPORT §28 und TOOLS dokumentiert.

## 2026-12-21 · 4s · Langzeitdiagnose

- **Bestätigt** · Passiven USB-Monitor tools/watch_radio.ps1 ergänzt.
  Start und Verbindungsereignis geprüft. Keine Firmwareänderung.

## 2026-12-21 · 4s · Gerätetest und zusätzliches ESP32-S2-Ziel

- **Bestätigt** · API-Nachprüfung für NodeMCU-32S dokumentiert.
  Arduino-Build mit Zielwahl, S2-Namen, speichersparende Statuskopie,
  zwei Hostprofile und Tests ergänzt. D-073, TEST_REPORT §28 und
  MEMORY_USAGE dokumentieren Build und Grenzen. S2-Upload offen.

## 2026-12-20 · 4s · 0.15.0

- **Im Code bestätigt** · GET /api/status und POST /api/scpi,
  USB-Kopplung, Tokenwechsel und Widerruf, optionales Pages-CORS.
  Gemeinsamer SCPI-Parser, begrenzte HTTP-Anfragen und Antwortfragmente.
- CometD an Sitzungskennung und Gegenstelle gebunden, Origin auf
  Legacy-Routen gesperrt, JSON-RPC-Rohdatenlog entfernt.
- Hosttests, Geräteprüfung, API-Test und Dokumentation ergänzt.
  Testumfang und Grenzen siehe TEST_REPORT §28. Web-Demo unverändert.

## 2026-12-20 · 4r · Nachprüfung nach Rechnerwechsel

- **Bestätigt** · Gerätetest und Browserprüfung im Leerlauf in
  TEST_REPORT §27 ergänzt, STATUS und PROJECT_STATUS aktualisiert.
  D-071 bleibt unverändert. Kein Eingriff in Firmware oder Netzwerksetup.

## 2026-12-19 · 4r · 0.14.0

- Gemeinsame Radio-Vorschau mit synthetischen Daten, sieben Ansichten,
  sechs Schnellwahlen, lokalen SVGs und responsivem Layout.
- Reproduzierbare Gzip-Ressourcen, ETags, Teilübertragungen aus dem
  Flash, Arduino- und PlatformIO-Buildintegration sowie Tests ergänzt.
- Alten GET-Steuerzweig aus HttpServer entfernt. Die frühere WebPage
  bleibt als getrennte Testreferenz ohne HTTP-Route erhalten.

## 2026-12-19 · 4q · Webarchitektur

- Plan für 4q–4z, Modul- und Speicheranalyse, API- und Sicherheitsentwurf,
  Pages- und USB-Konzept, leere Quellverzeichnisse und fünf Vertragstests.
- Projektstatus gekürzt, vorherige Übergabe in docs/PROJECT_STATUS_4j.md
  erhalten. Keine Änderung an Firmware, Partitionen oder GitHub.

## 2026-12-19 · 4j · 0.13.0

- Interpret und Senderdetails im Playerstatus, optionale Bildadresse.
- Land, erstes Genre, Bitrate und Logo bei Radio-Browser-Ergebnissen
  bis Position 50 berücksichtigen und bei neuen Favoriten übernehmen.

## 2026-12-19 · 4i · 0.12.0

- „Sender suchen“ im Radio-Browser-Menü mit nativer Texteingabe,
  Eingabeprüfung und bestehender Seitennavigation.
- Unicode-Escapes in CometD lesen. CometD-Anfrageinhalt aus dem
  seriellen Protokoll entfernt.

## 2026-12-19 · 4h · 0.11.0

- Favoriten im Kontextmenü der Senderlisten bearbeiten. Neue Online-Sender
  bei Bedarf lokal übernehmen. Doppelte URLs wiederverwenden.
- NVS-Schreiber auf einen geprüften Snapshot umgestellt. Die alten
  Datenblöcke werden weiterhin gelesen, solange kein Snapshot existiert.

## 2026-12-19 · 4g · 0.10.0

- Arduino CLI und PlatformIO auf min_spiffs für 4 MiB umgestellt.
  Buildskript prüft die Partitionstabelle und schont bestehende Sketch-Verzeichnisse.
- Standardprotokollierung auf Info reduziert. Debug per Neubau verfügbar.
  Web-UI bleibt aus. Anleitung zur Migration und Speichervergleich ergänzt.

## 2026-12-19 · 4e · 0.9.0

- Sechs Stationstasten direkt am Radio belegen und abrufen. Der ESP32
  speichert die Zuordnung unabhängig von der Favoritenliste in NVS.
- Senderlisten um sechs Aktionen und Playerstatus um `preset_loop` ergänzt.
  Keine neuen Konsolenbefehle oder Webzugriffe.

## 2026-12-19 · 4d · 0.8.0

- WLAN-Profil seriell setzen, Status abfragen und zur lokalen
  Firmware-Vorgabe zurückkehren. Bestätigung nach Verbindung mit IP,
  Rückfall nach fehlgeschlagenem Versuch.
- Automatische WLAN-Speicherung der Bibliothek deaktiviert, Ausgabe
  des Netzwerknamens aus der Startmeldung entfernt. Eingabepuffer
  nach Auswertung der Zeile geleert.
- Anleitung und synthetische Tests für die Konsole ergänzt.

## 2026-12-19 · 4c · 0.7.1

- Playerstatus nach Wiederverbindung ergänzt. Senderwechsel, Ende der
  Startphase und Titelwechsel aktualisieren die Statusmeldung.

## 2026-12-19 · 4c · 0.7.0

- Radio-Browser-Menü auf bis zu 50 Treffer pro Seite erweitert.
- Weitere Blöcke über die Hauptschleife nachgeladen. Serienabfragen
  bleiben auf zehn Treffer begrenzt. JSON-Erzeugung mit weniger Kopien.
- Navigation und Auswahl über Blockgrenzen im Hosttest und am ESP32 geprüft.

## 2026-12-19 · 4b · 0.6.2

- StreamProgress überwacht den Audiofortschritt und begrenzt automatische
  Neustarts nach Stillstand auf fünf pro manuellem Start.
- Proxy unterscheidet Flusskontrolle, Socketfehler und fehlende Audiodaten.
  Protokolliert Dauer, Pufferstand und errno beim Auslösen.
- Hosttests und Vergleichsmessungen am ESP32 ergänzt (TEST_REPORT §17).

## 2026-12-18 · 4b · Langzeitprüfung

- Zwei HTTPS-Läufe mit reproduzierbarem Stillstand und erfolgreiche
  Radio-Browser-Seitenwechsel dokumentiert. Keine Änderung der Firmware.

## 2026-12-18 · 4b · 0.6.1

- Statischen Speicher für die TLS-Suche freigemacht. Sender- und Logo-URLs
  belegen bedarfsgerecht Speicher. SlimProto-Puffer am Leseblock ausgerichtet.
- DNS/TLS-Verbindungsfehler im Radiomenü kenntlich gemacht. Zertifikatsprüfung
  unverändert. Grenztest für fragmentierte SlimProto-Frames ergänzt.

## 2026-12-18 · GitHub-Ausgabe 4b

- WLAN-Adressen, lokale Benutzerpfade und eine Geräteadresse im Test
  durch Beispiele ersetzt. Keine Änderung an der ESP32-Firmware.
- Lizenzentscheidung D-006 bestätigt. Alle Rechte vorbehalten.

## 2026-12-18 · 4b

- RadioBrowserMenu ergänzt und mit dem bestehenden Player verbunden.
- Menülisten, Blättern, letzte Suche und `RADIO:PLAY` ergänzt.
- Flüchtige Auswahl mit Prüfung auf veraltete Menüeinträge, Hosttests
  und Bedienhinweise ergänzt. Web-UI bleibt aus.

Alle wesentlichen Änderungen dieses Projekts. Format orientiert sich an
*Keep a Changelog*; Versionierung erfolgt etappenweise.

## [Etappe 4a] – Radio Browser und Projektübernahme – 2026-12-17

### Hardwaretest und Änderungen am 18.12.2026

- D-057: Unbenutzte Puffer vor der TLS-Prüfung freigeben, HTTP-Köpfe
  im Proxy nacheinander speichern und temporäre Arbeitsfelder auslagern.
- D-058: Web-Bedienseite samt Aktionen über `kWebUiEnabled` deaktiviert.
  CometD und JSON-RPC bleiben aktiv. Redirect-Schlüssel nach Bedarf
  speichern. Fünf zusätzliche Prüfungen zum Neustart einer ResolverSession.
- README, beide Statusdateien, SCPI_COMMANDS, MEMORY_USAGE und
  TEST_REPORT um den Stand des freigegebenen ESP32-Tests ergänzt.

### Hinzugefügt

- `PROJECT_STATUS.md` als Übergabe. Entscheidungen D-055 und D-056.
- `RadioBrowserClient.h/.cpp` mit begrenzter JSON-Verarbeitung,
  Ergebnisspeicher, Seitennavigation und Mirror-Wechsel.
  `RadioBrowserEsp32.cpp` stellt den HTTPS-Transport bereit.
- SCPI-Suche, TOP, NEXT, PREV und INFO. Synthetische Hosttests
  und optionaler HTTP-Replay im vorhandenen Testprogramm.

### Geändert

- `Config.h`, `main.cpp`, `ScpiCommands.h/.cpp` und Host-Testskript
  integrieren 4a. Firmwareversion `0.5.0-stage04a`.
- AGENTS, ROADMAP, STATUS und beide READMEs auf den ESP32-Stand
  abgestimmt. RESEARCH, SCPI_COMMANDS, TEST_REPORT und MEMORY_USAGE
  dokumentieren Quellen, Bedienung, Softwaretests und Grenzen.
- *Bestätigt*: Keine Änderung an WLAN-Zugangsdaten, Radio-Firmware,
  Menü oder Persistenzformat. Keine Installation oder Veröffentlichung.

## [Etappe 3d] – Erweiterte Streaming-Unterstützung – 2026-12-13/17 (abgeschlossen)

### Geändert am 2026-12-17

- H4 am Radio bestanden, H3 nach Codec getrennt. STATUS, TEST_REPORT,
  TESTED_RADIO_STATIONS und MEMORY_USAGE mit SCPI-Befunden aktualisiert.
  D-048 um den Retest ergänzt. Lokale LMS-Testdaten in `.gitignore` ergänzt.
  Versionsmeldung des Referenzservers in PROTOCOL §17 nachgeprüft.

- Abschlussstand in STATUS, D-054 und TEST_REPORT abgeglichen.
  MEMORY_USAGE ergänzt um Web- und Stoppwerte aus lokalen Logs
  sowie Grenzen der Messreihe (*bestätigt*, §4.1).
  Lokale Testwiederholung siehe TEST_REPORT §12.1. Firmware unverändert.

### Hinzugefügt

- Zentraler `StreamResolver` (rein, host-getestet): Redirects
  ≤5 mit Schleifenerkennung/Dot-Normalisierung, M3U/PLS ≤8 KB,
  HLS erkannt/abgelehnt, Content-Type-/Formatklassifikation
  (MP3/AAC-ADTS; MP4-Container markiert und abgelehnt).
- Einzel-Stream-Proxy (`StreamProxy`, TCP 9001): AUTO/DIRECT/PROXY
  je Sender (Direkt bevorzugt), fester Ringpuffer (Config
  4/8/16/32 KB, Default 16 KB, einmalig alloziert), Chunked-
  Dekodierung, Upstream HTTP/HTTPS mit CA-Bundle-Prüfung und
  NTP-Zeit (kein `setInsecure()`; Zertifikatsfehler = 1012,
  nicht retryfähig). Zugang nur per Zufalls-Token und nur von der
  SlimProto-Radio-IP (kein offener Proxy).
- ICY-Auswertung (`IcyMetadata`): fragmentierte Metadatenblöcke,
  `StreamTitle`/`StreamUrl` + Kopffelder (`icy-name/-description/
  -br/-genre/-metaint/-url`), UTF-8/Latin-1-Normalisierung,
  Interpret/Titel-Trennung, PassThrough-Durchleitung im Proxy.
- Wiederverbindung: Controller-Backoff (max. 5) + Proxy-Upstream-
  Retry (max. 5), Abbruch bei Stop/Senderwechsel; erweiterte
  Zustände `RESOLVING…ERROR` und Fehlercodes 1011–1015.
- Diagnose: SCPI `PLAY:MODE/FORMAT/BITR/TITLE/ARTIST/BUF/RX/TX/
  RECON/URL:RES`, `SYST:HEAP:MIN?`/`SYST:HEAP:MAXBLOCK?`; Web-
  Status mit URL/Modus/Format/Bitrate/Titel/Puffer/Zählern und
  Moduswahl. Senderdatenbank v2 (rückwärtskompatibel zu v1;
  dynamischer Status nur im RAM).
- Neue Dokumente: `docs/STREAM_RESOLVER.md`, `docs/HTTPS_PROXY.md`,
  `docs/ICY_METADATA.md`, `docs/AUDIO_FORMATS.md`,
  `docs/RECONNECTION.md`; ROADMAP-Etappe 3d; Entscheidungen
  D-035…D-045; Nachträge in `STREAMING_ARCHITECTURE.md`,
  `SCPI_COMMANDS.md`, `MEMORY_USAGE.md`, `TEST_REPORT.md` §12,
  `TESTED_RADIO_STATIONS.md` §9, `PROTOCOL.md` §7.

### Getestet (2026-12-13, ohne Hardware)

- Host-C++ **1.204 Checks/0 Fehler**, Python **25/25**,
  Arduino-Compile Exit 0 (**1.289.483 Bytes (98 %)**,
  **101.156 Bytes global (30 %)**, ohne PSRAM); Firmware
  `0.4.0-stage03d`.
- Puffer-Audit nach Integration: Kopf-Restbytes scheibenweise
  (Resolver/Proxy), Playlist-Abruf einstufig, Ring→Radio nur
  geschriebene Bytes (`peek`/`consume`), Proxy-Ringgröße aus
  `Config.h` statt fest verdrahtet.
- **Hardware-Bootbefund (2026-12-13, nach Flash-Freigabe):** Erster
  Start der 3d-Firmware lief in eine Panic-Schleife
  (`StationStore::deserialize`: Pending-Array ~9 KB auf dem
  loopTask-Stack beim Laden der v1-NVS-Daten). Behoben durch
  Zweipass-Deserialisierung ohne Zwischenspeicher (Host-Tests
  weiterhin 1.204/0); danach Boot + SCPI-Neubefehle am Gerät
  antwortend. WLAN-Assoziation hängt anschließend ohne IP
  (Ursache *unbelegt*, Matrix pausiert – Details STATUS/TEST_REPORT §12).
- **Hardware-Stackbefund (2026-12-13):** Erster Senderstart aus dem
  Radio-Menü löste eine Stack-Canary-Panic im loopTask aus
  (8-KB-Standard-Stack; Resolver-Aufrufpfad im HTTP-Kontext).
  Behoben mit `SET_LOOP_TASK_STACK_SIZE(16 KB)` in `main.cpp` und
  einmaligem `reserve` in `canonicalKey`; Host-Tests 1.204/0,
  erneut geflasht (1.289.411 B/98 %), Boot ok. WLAN kommt danach
  weiterhin nicht durch (auch nach Router-Neustart; RSSI
  −66…−76 dBm) – Play-/Matrixnachweis ausstehend.

### Hardwaretest (2026-12-14/15, Zwischenstand, mit Freigabe geflasht)

- TLS-Handshakes scheiterten zunächst ab der zweiten Verbindung
  seit Boot mit PSA −141 (CA-Bundle-Prüfung). Ursache gemessen:
  Nicht der Gesamt-Heap, sondern der größte zusammenhängende
  `MALLOC_CAP_DEFAULT`-Block ist maßgeblich (die
  `ESP.getFreeHeap()`-Werte nutzen `MALLOC_CAP_INTERNAL` und
  melden einen für `malloc` unbrauchbaren ~53-KB-Block).
- Fix D-046: TLS-Heap-Reserve nur kurz zwischen Resolver-Hops
  (RAII nach Sitzungsende, feine 4-KB-Stufen, Messung mit
  `MALLOC_CAP_DEFAULT`); **keine Dauerreserve ab Boot** – diese
  ließ `malloc` verhungern und führte zu wiederholten
  `abort()`-Abbrüchen beim CometD-`menustatus`-Aufbau (Radio
  konnte sich nicht verbinden; Zusammenhang *plausibel*).
- Fix D-047: Playlistpuffer (8 KB) und Proxy-Ringpuffer werden
  vor TLS-Hops freigegeben und nach dem Handshake lazy neu
  alloziert (`releaseRingStorage()`, `bodyBuf` als Referenz);
  Reserve wird beim Wiedereinstieg der Auflösung freigegeben,
  damit Reconnect-Allokationen nicht an ihr scheitern.
- Matrix belegt (Logs lokal in `%TEMP%\opencode\serial_3d_*.log`):
  H1 MP3 direkt, H2 AAC direkt + Proxy, H3 DLF-HTTPS (2 TLS-Hops
  + Proxy, vom Nutzer hörbar bestätigt) und SomaFM-HTTPS,
  H5 M3U, H6 PLS, H8 zehn Senderwechsel (9× PLAYING, MDR-HTTPS
  Zertifikatsfehler 1012 ohne Retry/Hänger, MRU korrekt).
  MDR-HTTPS-Senderzertifikat (`CN=dispatcher.rndfnk.com`)
  passt nicht zum MDR-Host – die Prüfung lehnt korrekt ab
  (kein Fehler der Firmware). H7 (SCPI-Titel) teilweise belegt.
  Tests erneut gelaufen: Host-C++ **1.204/0**, Python **25/25**;
  Arduino-Compile/Flash je Exit 0, Hash verifiziert.
- H4-Fix D-048: Nach Radio-RESP 301 auf HTTPS wurde die
  Auflösung nicht erzwungen – derselbe Direkt-`strm s` ging
  endlos erneut raus (Schleife >2 min). `playInternal()` mit
  `forceResolve` löst jetzt in der Firmware auf: spielbarer
  Kandidat `ice.abradio.cz` (301→HTTPS) spielt danach über
  den Proxy (1× 301, `redirects=1`); totes Ziel endet begrenzt
  mit FAILED nach 5 Reconnects. Dauerwiedergabe dieses Hosts
  brach nach ~10 s durch Radio-Trennung ab (Ursache *unbelegt*).
- H9: Toter Test-Sender (`nonexistent.invalid`) → 1
  DNS-Versuch, FAILED, keine Schleife in ~90 s beobachtet.
- H11-Fix D-049: Zweimal `abort()` bei Web-Bedienung parallel
  zum Proxy (Backtraces per addr2line dekodiert):
  `std::string`-`operator+` beim CometD-Flush und
  Verdopplungs-Wachstum der WebPage (32-KB-Schritt) bei
  fragmentiertem Heap. Jetzt: allokationsfreier
  `writeEventChunk()`, `page.reserve(16384)` plus
  Heap-Schutzschranke im GET-Handler (503 statt Absturz).
  Retest Stufe 1 (Schranken-Build): 185 s HTTPS-Proxy mit
  8 Web-GETs (alle schnell 503), **0 Abbrüche/Disconnects**,
  PLAYING durchgehend. Host-C++ weiter **1.204/0**,
  Python **25/25**.
- H11-Endfix D-050: Der Versuch eines behaltenen 16-KB-
  Seitenpuffers (Stufe 2) zerschnitt den DEFAULT-Heap-Block für
  den TLS-Handshake (PSA −141, 5× FAILED). Die Statusseite wird
  jetzt fragmentweise per `PageSink` als chunked-Antwort direkt
  ins Socket geschrieben (512-B-Puffer; kein Groß-String, kein
  behaltener Puffer, keine 503-Schranke mehr). **Retest
  bestanden** (`serial_3d_h11fix5.log`): SomaFM-HTTPS PLAYING
  durchgehend trotz vorherigem Seitenaufbau, 8/8 Web-GETs = 200
  vollständig parallel zum Proxy, 0 Abbrüche/Disconnects;
  Web-UI zeigt zudem ICY-Titel/Interpret (H7-Webteil bestätigt).
  Host-C++ **1.204/0**, Python **25/25**, Flash Hash verifiziert.
- H10-Befunde + Fixes D-051/D-052: DLF-HTTPS-Dauerläufe
  17,2 min und 14,0 min (Ende jeweils Radio-Neustart durch
  Nutzer), dann `abort()` ~0,4 s nach Proxy-Start durch
  Log-`substr()`-Allokation bei fragmentiertem Heap (Fix
  D-051: printf-Präzision `%.256s` statt `substr` in allen
  HexLog-Stellen). Mit dem Fix: **34,7 min stabil** (0
  Abbrüche), dann schloss das Radio die Proxy-Verbindung
  nach ~10 s ohne Daten selbstständig; SlimProto blieb
  verbunden. Ursache (*bestätigt*): TLS-`available()`
  blockierte die Hauptschleife bis zum 10-s-Socket-Timeout
  (10,2-s-Log-Lücke). Fix D-052: Streaming-Socket-Timeout
  100 ms nach Connect/Handshake, Radio-Schreibtimeout 1 s,
  FAILED-Status statt veraltetem PLAYING bei Radio-seitigem
  Schließen. Host-C++ **1.204/0**, Flash Hash verifiziert;
  ≥60-min-Retest mit D-052 läuft (`serial_3d_h10f.log`).
  Hinweis: Ein Boot nach dem Flash brauchte ~70 s bis zur
  IP (DHCP-Verzögerung, transient, Reconnect-Versuch 2),
  seither stabil (Ping 21–253 ms).
- H10-Endfix D-053: Der Retest mit D-052 brach nach ~77 s
  mit derselben 10,0-s-Log-Lücke ab (`serial_3d_h10f.log`).
  STMt-Auswertung: Radio-Ausgangspuffer 99,6 % gesättigt →
  Radio liest flusskontrolliert nicht. Eigentlicher
  Blockierer (*bestätigt*): Core-`NetworkClient::write()`
  probiert 10×1 s `select()` bei nicht schreibbarem Socket
  (bis 10,0 s Hauptschleifen-Freeze; `setTimeout` wirkungslos).
  Fix: nicht-blockierendes Schreiben im Proxy
  (`select()` Timeout 0 + `lwip_send(MSG_DONTWAIT)` über
  `WiFiClient::fd()`), 0 = später erneut ohne Log-Spam.
  Host-C++ **1.204/0**, Flash Hash verifiziert; ≥60-min-
  Retest läuft (`serial_3d_h10g.log`).
- H10-Folgefix D-054: Der h10g-Lauf mit D-053 abortierte nach
  ~67 s im CometD-`pushServerStatusNow` (`std::bad_alloc` bei
  fragmentiertem Heap, per addr2line belegt) und startete neu.
  Fix: `try/catch`-Degradierung in `HttpServer` (Push
  überspringen bzw. Request-Verbindung schließen statt
  `abort()`). Host-C++ **1.204/0**, Flash Hash verifiziert;
  ≥60-min-Retest läuft (`serial_3d_h10h.log`). Nach dem Flash
  zeitweise keine DHCP-IP am ESP32 (Radio zeitgleich ebenfalls
  unerreichbar); beide Geräte später wieder verbunden –
  Router-/AP-/DHCP-Transient *plausibel*, kein Firmwarebefund.
- H10-Lauf mit D-054 (h10h) nach 19,3 min beendet: 0
  ESP32-Abbrüche (D-054 wirkt), ein Upstream-TLS-Fehler nach
  ~94 s per Reconnect überbrückt; danach fror der
  STMt-Zähler ein (Radio-Ausgangspuffer 99,8 % voll), ab
  Sekunde 1.151 keine Radio-Statusframes mehr, der
  SlimProto-Keepalive lief 9 s in die Core-Retry-Schleife
  (0/30 B – der in D-053 vermerkte Restrisikopfad), das Radio
  schloss die Verbindung selbst und verband sich nicht neu.
  Zusätzlich (*bestätigt*, Ursache *unbelegt*): Der ESP32 war
  danach im LAN nicht mehr per Ping/ARP erreichbar, meldete
  seriell aber weiter „WLAN connected/IP 192.0.2.42“;
  ein Reset (RTS-Impuls, kein Flash) stellte die
  Erreichbarkeit sofort wieder her (Radio in <20 s wieder
  verbunden). Neuer ≥60-min-Lauf mit SomaFM HTTPS läuft
  (`serial_3d_h10j.log`).
- **H10 bestanden (2026-12-16, SomaFM HTTPS):** Mitschnitt
  3.850 s, Wiedergabe **65,5 min** durchgehend `PLAYING`
  (Uptime 132 s bis 4.062 s), 0 `abort()`/Reboots/
  Client-Disconnects, 4.327 STMt-Frames, größte Lücke 3 s,
  `elapsed_seconds` +3.848 s über 3.848 s Wandzeit (kein
  Stillstand), 12 ICY-Titelwechsel, Heap min. 54.576 B,
  maxblock 53.236 B (`serial_3d_h10j.log`). Ausgangspuffer
  des Radios dabei durchgehend ~99,5 % voll – bei laufenden
  Zählern normal (Gegensatz zum h10h-Stillstand mit
  eingefrorenen Zählern). H10 damit erfüllt.

### Offen (nach Etappenabschluss 3d, in späteren Etappen zu klären)

- H3: HTTPS-AAC ist am ESP32 noch nicht hardwareseitig belegt.
- H9: WLAN-Unterbrechung nicht gezielt ausgelöst; DNS-Fall,
  Upstream-Reconnect und Reconnect nach Radio-Trennung belegt.
- Offene Hardware-Risiken (TEST_REPORT §12.3): DLF-Stillstand
  im h10h-Lauf (Radio friert Zähler ein, Ursache *unbelegt*),
  ESP32-Netzwerk-Stack-Hänger nach Verbindungsabbruch (Reset
  half; Ursache *unbelegt*), Core-Schreib-Retry-Schleife in
  `SlimProtoServer`/`HttpServer` (Restrisiko aus D-053).

## [Kontextpflege] – STATUS.md für Sitzungswechsel – 2026-12-13 (keine Etappe)

### Geändert

- `STATUS.md` verdichtet und auf die Sitzungswechsel-Struktur gebracht
  (aktuelle Etappe, erledigt, geänderte Dateien, offene Aufgaben, bekannte
  Fehler, Build-/Testergebnisse, nächste Schritte); unter 150 Zeilen.
- Keine Codeänderung, kein Testlauf, kein Commit; Etappe 3c unverändert
  in Arbeit (Hardware-Abnahme offen).

## [Etappe 3c] – Native Radio-Menüsteuerung mit Senderliste – 2026-12-12/13 (abgeschlossen)

### Hinzugefügt

- Senderdatenbank `StationStore` (rein, host-getestet): 10 eingebaute
  HTTP-Sender mit stabilen IDs (8× SomaFM **inkl. Groove Salad MP3/AAC**,
  Drone Zone, Lush, Secret Agent, Fluid, U80s, Mission Control;
  Deutschlandfunk, MDR Jump – alle header-verifiziert, s.
  `docs/TESTED_RADIO_STATIONS.md` §8), Favoriten, Zuletzt gespielt
  (MRU, max. 10), benutzerdefinierte Sender per URL
  (`custom-<hash>`). Persistenz in NVS (D-031), Fallback = eingebaute
  Liste.
- Radio-Menü (CometD/SlimBrowse): Hauptmenü (Internetradio/Favoriten/
  Zuletzt gespielt), paginierte Senderlisten, Play/Stop/Pause und
  `mixer`-Lautstärke vom Gerät; Playerstatus mit `current_title`/
  `remote` inkl. Push bei Wechsel (D-032). Einziger Auswahlpfad
  `SlimProtoServer::selectStation()` für Radio, Web und SCPI (D-033).
- Web-Oberfläche: Senderliste mit Play/Favorit-Schaltern und
  MRU-Ansicht; URL-Eingaben werden zu persistierten Sendern.
- SCPI `STAT:*`: `COUN?`, `LIST?`, `SEL <id>`/`SEL?`, `NAME?`, `URL?`,
  `FAV:LIST?`, `FAV:ADD/DEL <id>`, `REC:LIST?`.
- Tests: Host-C++ **780 Checks/0 Fehler**, Python **25/25**,
  Arduino-Compile **1.066.281 Bytes (81 %) / 84.360 Bytes (25 %)**
  (Firmware `0.3.0-stage03c`, ohne PSRAM); Abschluss-Wiederholung
  2026-12-13: Host-C++ **856/0**, Compile 1.074.017/84.424 Bytes.
  Entscheidungen D-030…D-034;
  ROADMAP-Etappe 3c mit Commit-Titel
  `Stage 03c - Native radio menu station control`.

### Offen

- Hardware-Abnahme teilweise belegt (2026-12-13): `0.3.0-stage03c`
  läuft (*bestätigt* per SCPI). Lokale Serien-Logs menu6–12 belegen
  ≥30 Senderwechsel (59× „Sender gesetzt“+`STMs`), Volume/Pause und
  Favoriten-Play (menu11). Ein erster 30-min-Versuch brach nach
  ≈15,9 min ab (Groove Salad, menu12; Ursache *unbelegt*); die
  Wiederholung mit Drone Zone lief >40 min ohne Unterbrechung
  (Logsegment 10:30:31–10:56:31 lückenlos) – ≥30 min erfüllt.
  Pause/Play am Gerät belegt (2 Zyklen im Log, `pause`→`strm s`/
  `STMs`; Pause dient als Stopp). Favorit Drone Zone per
  Web-Oberfläche neu gesetzt und über das Radio-Menü Favoriten
  hörbar gespielt (`FAV:LIST?`/`SEL?` belegt). Persistenz nach
  freigegebenem ESP32-Neustart belegt (Uptime 444 s, Auswahl und
  Favoriten unverändert); HELO-Firmware 7.7.3-r16676 erneut belegt.
  Alle 3c-Akzeptanzpunkte erfüllt (§11.3–§11.8).

## [Etappe 3b] – Erste Internetradio-Wiedergabe (Direkt-Streaming) – 2026-12-12

### Hinzugefügt

- Wiedergabe im Direkt-Streaming (Firmware `0.2.0-stage03b`): neue
  reine Module `StreamUrl`, `PlaybackController`, `ScpiCommands`,
  `WebPage`; `SlimProtoParser` um RESP-/ICY-/Titel-Parser,
  `buildStreamStartCommand` und `volumeToGain1616` erweitert;
  `SlimProtoServer` führt DNS-Auflösung, `strm q`/`strm s`
  (Autostart `3`), `cont` nach `RESP`, Redirect-Folge (≤3),
  `META`/`DSCO`/`STAT`-Behandlung und `audg`-Lautstärke aus.
  Zentrale Sender-Konfiguration in `Config.h` (Default: SomaFM
  Groove Salad, HTTP-MP3 128 kbit/s), Laufzeitänderung per Web/SCPI.
- Minimale Web-Oberfläche `GET /` (Status, Play/Stop/Restart,
  Sender setzen, Lautstärke, Fehler, Heap, RSSI, Uptime) – ohne
  JS/externe Ressourcen; serielle SCPI-Diagnose (`*IDN?`, `*RST`,
  `SYST:*`, `NET:*`, `PLAY:*`).
- Host-Tests auf **602 Checks, 0 Fehler** erweitert (URL/Request/
  Redirects, RESP, Zustandsautomat, SCPI-Parser, WebPage,
  Volumen-Mapping); Python-Suite **25/25**. Arduino-Compile:
  **1.039.709 Bytes (79 %)** Programm, **69.248 Bytes (21 %)**
  globale Variablen (ohne PSRAM); Flash COM4 `Hash of data verified`.
- **Hardwaretest (*bestätigt*):** Sender per SCPI und Web-UI hörbar
  gestartet (Nutzerbestätigungen), ≈16,4 min stabile Wiedergabe
  ohne `DSCO`/`STMu` (danach Radio-seitige Trennung), Stop/Restart/
  Lautstärke hörbar, kein LMS im Finaltest. Fehlerpfade ohne Player
  (1010) und bei Radio-APIPA (`DSCO` 2) hardware-belegt. Kein Proxy
  implementiert/nötig (D-026).
- Neue Dokumente: `docs/STREAMING_ARCHITECTURE.md`,
  `docs/SCPI_COMMANDS.md`, `docs/MEMORY_USAGE.md`,
  `docs/HARDWARE_TEST.md`, `docs/THIRD_PARTY_LICENSES.md`,
  `docs/NEXT_STAGE.md`; Entscheidungen D-026 bis D-029; Nachträge in
  `DIRECT_STREAMING.md`, `PROTOCOL.md`, `SLIMPROTO_PLAYBACK_SEQUENCE.md`,
  `TESTED_RADIO_STATIONS.md`, `TEST_REPORT.md` §10.

### Hinweise

- Ein Factory-Reset des Radios wurde vom Nutzer eigenhändig an
  seinem Gerät ausgeführt (nicht durch Projekt/Agent); der
  HELO-Firmware-String danach ist nicht erneut belegt (offen).
- AAC-Direktstart sowie Redirect-/4xx-Pfade sind host-getestet,
  aber hardware-seitig noch nicht ausgeführt.

## [Etappe 3a] – ESP32-Server-Implementierung – 2026-12-11

### Hinzugefügt

- ESP32-Firmware (NodeMCU-32S/ESP32-WROOM-32, Arduino-ESP32, C++) unter
  `firmware/` (PlatformIO-Layout, Compile-Nachweis via gebündelte
  `arduino-cli`, FQBN `esp32:esp32:nodemcu-32s`): WLAN-STA mit
  Reconnect-Logik, UDP-Discovery 3483 wie LMS (`NAME`/`JSON`/`VERS`/
  `UUID`, Servername `ESP32 Radio Server`, `VERS` `7.999.999`),
  TCP-SlimProto 3483 (Framing, HELO/SETD/STAT, Init `setd`/`aude`/
  `audg`), Minimal-HTTP/CometD 9000 (Bootpfad `serverstatus`/
  `firmwareupgrade` ohne URL, JSON-RPC-`serverstatus`), Zustands-
  maschine und Serien-Logging (115200 Baud). Kein Sender-Playback/
  `cont` in 3a (Etappe 3b); `firmwareUpgrade` wird stets `0` ohne
  URL beantwortet – die Radio-Firmware (7.7.3 r16676) bleibt
  unangetastet.
- Host-Unit-Tests unter `firmware/test/host/` (Parser, Framing,
  Discovery, CometD-Extraktion/-Antworten, Byte-Order, Grenzen):
  **350 Checks, 0 Fehler**. Python-Suite `tests/` erneut ausgeführt:
  **25/25 bestanden**.
- Arduino-Compile (ESP32-Core 4.0.0): **1.010.657 Bytes (77 %)**
  Programm, **64.600 Bytes (19 %)** globale Variablen; Flash auf
  COM4 (CP210x, ESP32-D0WDQ6) per esptool, `Hash of data verified`.

### Geändert

- SlimProto-Keepalive LMS-faithful: proaktives `strm t` alle 5 s statt
  Sofort-Reply auf `STMt` (Ping-Pong mit ~15 `STMt`/s im Hardwaretest;
  D-022). `docs/PROTOCOL.md` §6/§7/§13 entsprechend korrigiert.
- CometD zweischichtig wie LMS: kurzlebiger Request-Slot +
  dauerhaft offener chunked Streaming-Slot; Pushes initial, alle
  60 s (`serverstatus`) und bei Player-Statuswechsel; Slim-Abonnements
  gehören zur `clientId`-Sitzung und überleben Streaming-Abbrüche,
  bei Reconnect sofortiger `serverstatus`-Push (D-023).
- `serverstatus`-Player erst ab HELO+Init (`initialized()`), kein
  Phantom-Player mit Null-MAC vor dem HELO (D-024);
  `/slim/unsubscribe` hebt nur den genannten Kanal auf (D-025);
  `/meta/reconnect` mit alter `clientId` nach ESP-Neustart wird
  übernommen, das `serverstatus`-Abo synthetisiert (Hardwaretest 3a,
  Kurzverifikation nach Flash).
- SETD-Playername `nil` (Lua-nil als String) wird als ungesetzt
  behandelt; `serverstatus` meldet dann `Squeezebox Radio` statt
  `nil` (Hardwaretest 3a, Host-getestet).

### Dokumentiert

- Git als lokales Werkzeug verifiziert (2026-12-11, *bestätigt*):
  Git `2.56.1.windows.2` ist bereits installiert
  (`C:\Program Files\Git\cmd\git.exe`, im PATH); lokale Identität
  lt. D-011, Branch `main`, kein Remote. Auf Rückfrage wurde das
  bestehende Git gewählt – keine Neuinstallation, kein Commit;
  der uncommittete Etappe-3a-Stand bleibt unverändert.
- Entscheidungen D-022 bis D-025 in `DECISIONS.md`; Streaming-/
  Push-Verhalten und Heartbeat-Korrektur in `docs/PROTOCOL.md` §6/§10.
- Hardwaretest-Ergebnisse (getrennt von Host-/Compile-Nachweisen):
  siehe `docs/TEST_REPORT.md` §9 und `STATUS.md`.

## [Etappe 2b] – 2026-12-10

### Dokumentiert

- `STATUS.md`: Übergang von Etappe 2a (Commit
  `8beb35a83e4e15dfef5f1914a256a053ba109ec9`) zu Etappe 2b mit
  Übergabe-Hinweisen für ein späteres Modell aktualisiert.
- Lesende Verifizierung der Umgebung am 2026-12-09 dokumentiert: Npcap ist
  inzwischen installiert (`capture.py check` Exitcode 0, `dumpcap -D`
  listet Ethernet), Ethernet ifIndex 17 ist `Up` mit 100 Mbps, aber nur
  APIPA-Adresse `169.254.x.x/16` ohne DHCP-Antwort, ohne
  Unicast-Nachbarn und ohne Default-Route – ICS ist nicht aktiv. Die
  Identität des Linkpartners ist unbelegt.
- Blockaden präzisiert: Die ausdrückliche Freigabe für ICS-Einrichtung
  und Mitschnitt wurde am 2026-12-09 erteilt. ICS wurde von der
  Nutzerin/vom Nutzer per GUI aktiviert und lesend verifiziert
  (Ethernet `198.51.100.1/24`, WLAN-Uplink `192.0.2.170` intakt).
- Erster Mitschnitt gestartet und ausgewertet: `capture.py start
  --adapter-index 17 --duration 300` am 2026-12-09T22:21:33Z →
  `captures/radio_20261209_232133.pcapng` (19.728 Byte, 119 Pakete,
  nicht versioniert). Ergebnis: alle 119 Pakete stammen vom PC selbst
  (Windows-Eigenverkehr), kein TCP/UDP 3483/DNS und kein Radioverkehr;
  ein ungeklärtes DHCP-Paar mit fremder chaddr belegt keine Radio-Lease.
  Bewertung als Versuch 1 in `docs/TEST_REPORT.md` §8 dokumentiert
  (T2-01 nicht beobachtet, T2-02…T2-18 offen).
- Zweiter Mitschnitt (Versuch 2) aufgenommen und ausgewertet:
  `capture.py start --adapter-index 17 --duration 300` am
  2026-12-09T22:44:08Z → `captures/radio_20261209_234408.pcapng`
  (66.680 Byte, 469 Pakete, nicht versioniert). Ergebnis: **echter
  Radioverkehr** (*bestätigt*) – DHCP mit Hostname `SqueezeboxRadio`,
  DNS-A auf `baby.squeezenetwork.com` durchweg NXDOMAIN, Discovery
  alle ~10 s (UDP 3483 mit TLV-Feldnamen `IPAD/NAME/JSON/VERS/UUID/
  JVID`, parallel UDP 17784); kein TCP/HELO mangels LMS im Subnetz.
  Bewertung in `docs/TEST_REPORT.md` §8, Protokolldetails in
  `docs/PROTOCOL.md` §8.3 nachgezogen.
- LMS auf diesem PC installiert (ausdrückliche Zustimmung 2026-12-09,
  Entscheidung D-017 in `DECISIONS.md`): Lyrion Music Server 9.1.1
  (win64, offizielle Quelle, MD5 geprüft), Dienst `squeezesvc`.
- Dritter Mitschnitt (Versuch 3) mit LMS aufgenommen und ausgewertet:
  `capture.py start --adapter-index 17 --duration 300` am
  2026-12-09T22:59:53Z → `captures/radio_20261209_235952.pcapng`
  (86.332 Byte, 587 Pakete, nicht versioniert). Ergebnis: Discovery-
  **Antwort** des LMS (`NAME/JSON/VERS/UUID`, `VERS` = `7.999.999`)
  und CometD-Bootfolge (Handshake, `serverstatus`-/`firmwareupgrade`-
  Subscriptions) *bestätigt*; **kein TCP 3483/SlimProto/HELO** im
  Boot-Fenster. Bewertung in `docs/TEST_REPORT.md` §8 (Versuch 3),
  Details in `docs/PROTOCOL.md` §§8.4/10/12.
- Vierter Mitschnitt (Versuch 4, interaktiv) aufgenommen und
  ausgewertet: `capture.py start --adapter-index 17 --duration 600`
  am 2026-12-09T23:12:49Z → `captures/radio_20261210_001248.pcapng`
  (5.763.000 Byte, 9.412 Pakete, nicht versioniert). Ablauf: Radio
  zeigte „Problem bei der Verbindung mit mysqueezebox.com“; nach
  Auswahl des lokalen LMS im Menü baute es TCP 3483 auf (HELO um
  23:17:33Z vollständig dekodiert: Geräte-ID 9, Caps-Liste, `DE`),
  danach SETD/STAT-Keepalive, CometD-Menüinteraktion und
  MP3-Wiedergabe via LMS-Proxy (`strm s` Autostart `1`, `RESP` 200
  `audio/mpeg`, kein TLS, kein `vers`/`cont`). Bewertung in
  `docs/TEST_REPORT.md` §8, Details in `docs/PROTOCOL.md`
  §§3/5/6/7/8.4/10/12/13/14; T2-Status in `docs/TESTPLAN.md` und
  offene Fragen O1–O5 in `docs/RESEARCH.md` nachgezogen.

### Geändert

- `.gitignore`: `captures/**/*.md`, `captures/**/*.json`,
  `captures/**/*.py` und `captures/**/*.txt` ergänzt, damit Berichte
  und lokale Inspektions-Skripte/-Ausgaben in `captures/` nicht
  versehentlich committet werden.
- `tools/radio_tools/analyze.py`: Redactor ersetzt jetzt auch
  Bindestrich-MACs (Windows-Format) zusätzlich zu Doppelpunkt-MACs.

### Getestet

- `python tests\run_tests.py`: 25 Tests, alle bestanden (5,7 s).
- `env_check.py`, `list_adapters.py`, `capture.py check`, `dumpcap -D`
  sowie lesende `Get-NetAdapter`-/`Get-NetIPAddress`-/`Get-NetNeighbor`-
  /`Get-NetRoute`-Abfragen für ifIndex 17 geprüft.
- Echte Mitschnitte über ICS-Ethernet aufgenommen und mit
  `analyze_pcap.py --redact` ausgewertet: Versuch 1 (119 Pakete, nur
  PC-Eigenverkehr), Versuch 2 (469 Pakete, echter Radioverkehr mit
  DHCP/DNS/Discovery; Aufnahmepfad und Radio-Pfad ohne LMS bestätigt).
- Testsuite nach dem Redactor-Fix erneut ausgeführt: 25/25 bestanden
  (8,2 s, Exitcode 0).
- LMS-Installation und -Dienst verifiziert (lesend): `squeezesvc`
  läuft, lauscht auf TCP/UDP 3483 und TCP 9000/9090. Versuch 3 mit
  `analyze_pcap.py --redact` + Stream-Inspektion ausgewertet
  (Discovery-Antwort/CometD *bestätigt*).
- Versuch 4 mit `analyze_pcap.py --redact` + lokaler
  Frame-/Stream-Inspektion ausgewertet (HELO/SETD/STAT/`strm`/`RESP`,
  CometD-Publishes/Subscriptions *bestätigt*; nur Pseudonyme).
- Testsuite vor dem 2b-Commit erneut ausgeführt:
  `python tests\run_tests.py` → 25 Tests bestanden (9,7 s, Exit 0).
- **Nicht getestet (begründet vertagt):** AAC/Ogg/FLAC-Playback
  (T2-13), HTTPS-Stream (T2-14, kein `CanHTTPS` deklariert),
  Netzverlust-Reconnect (T2-15), Standby/`BYE!` (T2-17),
  Favoriten gezielt (T2-18), exakte STAT-Zähleroffsets (P2),
  Direct-Streaming ohne Proxy (T2-11) – alle Etappe 5/6.
  T2-01…T2-10 und T2-16 bestanden; T2-11/T2-12/T2-13/T2-15/T2-18
  teilweise bearbeitet.

### Offen

- Versuch-1-Stille und Herkunft des `UNBEKANNT`-DHCP-Paars bleiben
  *unbelegt* offen (nicht blockierend).
- Etappe 3 (minimaler Discovery-Server) ist der nächste Auftrag;
  Codec-/HTTPS-/`strm`-Fehlerfälle folgen in Etappe 5.

## [Zwischenetappe 02c] – Direkt-Streaming-Analyse (Versuch 5) – 2026-12-10

### Hinzugefügt

- `docs/DIRECT_STREAMING.md`: Analyse direkter Streaming-Pfade
  (LMS-Proxy versus Direkt-Streaming), Klassifizierung der drei Groove-
  Salad-Tests und ESP32-Implementierungsempfehlung (§7).
- `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`: Minimale SlimProto-Sequenz für
  Direkt-Playback (`strm q`, `strm s` Autostart 3, `RESP`, `cont`,
  `META`, `STAT`, `strm t`-Keepalive).
- `docs/TESTED_RADIO_STATIONS.md`: Testmatrix der drei Sender
  (HTTP-MP3, HTTP-AAC, HTTPS-MP3) mit Ergebnis.
- `STATUS.md`, `ROADMAP.md`, `DECISIONS.md`, `docs/PROTOCOL.md`,
  `docs/TEST_REPORT.md`: Kreuzverweise auf die Zwischenetappe ergänzt.

### Dokumentiert

- HTTP-MP3 (Test 1): Direkt-Streaming **bestätigt** (`strm s` Autostart
  `3`, Server-IP `<ext-001>`, Port 80, Station baut TCP selbst auf,
  `RESP` 729 B `200 OK`/`audio/mpeg`, `cont` mit `metaint=45000`,
  `META`, hörbar).
- HTTP-AAC (Test 2): Direkt-Streaming **bestätigt** (Format `a`,
  `pcm_sample_size='2'` ADTS, `RESP` 675 B `audio/aac`, `cont`,
  `META`, hörbar).
- HTTPS-MP3 (Test 3): **LMS-Proxy** bestätigt (`strm s` Autostart `1`,
  Port 9000, IP `0.0.0.0`, kein `cont`, kein TLS, hörbar).
- Kein `CanHTTPS` im HELO (Versuch 4) → HTTPS-Streams für dieses Radio
  niemals Direct.
- Datenmengen (ca. 35 s): MP3 Direct 803.520 B Station→Radio / AAC
  Direct 804.960 B Station→Radio / HTTPS-Proxy 802.679 B LMS→Radio.
- Frame-Inspektion nur über `captures/_inspect12_direct2_out.txt`
  (Pseudonyme); Rohmitschnitt und Auswertungsberichte bleiben lokal in
  `captures/`.

### Getestet

- `python tests\run_tests.py`: 25 Tests, alle bestanden (11,1 s,
  Exitcode 0).
- Identifier-/Leak-Check über die geänderten/neuen Dokumente: keine
  echten Radio-MAC-/Radio-IP-/UUID-/ClientId-Werte; nur Pseudonyme
  (`<Radio-IP>`, `<MAC>`, `<ext-001>`) und die bereits dokumentierte
  ICS-Hostadresse.
- Für den ESP32 nicht getestet (implementierungsempfehlung, keine
  echte Hardware).

### Offen

- HTTPS-Direct für dieses Radio kontraindiziert (kein `CanHTTPS`);
  Entscheidung ob spätere Etappe (mit `CanHTTPS`-Player) gehört in
  Etappe 5/7.

## [Etappe 2a] – 2026-12-09

### Hinzugefügt

- `tools/radio_tools/`: eigener pcap-/pcapng-Reader, Dekoder für
  Ethernet/VLAN, IPv4/IPv6, TCP/UDP, DNS, DHCP, HTTP und TLS-Metadaten,
  Auswertung mit Markdown-/JSON-Bericht, Redaktion, Adapterabfrage,
  Aufnahmesteuerung und synthetischer Datengenerator (nur
  Standardbibliothek).
- CLIs: `tools/env_check.py`, `tools/list_adapters.py`, `tools/capture.py`,
  `tools/analyze_pcap.py`, `tools/make_testdata.py`.
- `tests/`: 25 automatische Tests (`test_pcap`, `test_decode`,
  `test_analysis`, `test_cli`) und `tests/run_tests.py`.
- `tests/fixtures/synthetic/`: synthetische pcap-/pcapng-Fixtures mit
  DHCP, DNS, HTTP, TLS, RST, Timeout und UDP-Discovery; klar als synthetisch
  gekennzeichnet.
- `docs/NETWORK_SETUP.md`: Topologien und Varianten (ICS empfohlen),
  Adressplan, Sichtbarkeit, Rückbau, Risiken.
- `docs/TOOLS.md`: Bedienung, Optionen, Exitcodes und Grenzen der Werkzeuge.
- `docs/TEST_REPORT.md`: Umgebung, Testergebnisse, Fehlerbehebungen,
  Bewertung der Akzeptanzkriterien.
- `docs/FIRST_HARDWARE_CONNECTION.md`: Anleitung für den ersten
  Radio-Anschluss inklusive Abbruchkriterien und Rückbau.

### Geändert

- `AGENTS.md`: Regeln 25–30 für Testumgebung, synthetische Daten,
  Mitschnitt-Datenschutz und Hardwareanschluss ergänzt.
- `ROADMAP.md`: Etappe 2 in 2a (ohne Hardware) und 2b (echter Mitschnitt)
  geteilt; neue Commit-Titel festgelegt.
- `.gitignore`: verschachtelte Mitschnitte, Zustandsdateien und generierte
  Testartefakte ausgeschlossen.
- `STATUS.md`, `README.md`: Stand auf Etappe 2a aktualisiert.

### Getestet

- `python tests\run_tests.py`: 25 Tests, alle bestanden (12,6 s).
- `env_check.py`, `list_adapters.py`, `capture.py check` manuell geprüft.
- Analyse der synthetischen Fixtures erzeugt vollständigen Bericht.
- **Nicht getestet:** echte Aufnahme und echtes Radio (Npcap bzw. Hardware
  fehlt).

### Offen

- Npcap-Installation (Zustimmung nötig) und Etappe 2b (echter Mitschnitt).

## [Etappe 1] – 2026-12-09

### Hinzugefügt

- Projektgerüst mit `AGENTS.md`, `README.md`, `ROADMAP.md`, `STATUS.md`,
  `CHANGELOG.md`, `DECISIONS.md` und `.gitignore`.
- Verzeichnisse `server/`, `firmware/`, `tests/`, `captures/`, `docs/`.
- `docs/RESEARCH.md`: Hardware, Firmware, Ökosystem, Direct Streaming,
  ESP32-Anforderungen, Open-Source-Referenzen mit Lizenzen.
- `docs/PROTOCOL.md`: SlimProto-Framing, Opcodes, HELO, `strm`, Discovery,
  HTTP/JSON-RPC, CometD, Menüs – jeweils mit Vertrauensgrad.
- `docs/TESTPLAN.md`: Teststrategie und konkreter Testplan für Etappe 2
  inklusive Verbindungstest gegen einen vorhandenen Lyrion Music Server.

### Dokumentiert

- Firmware 7.7.3 r16676 ist die letzte offizielle Squeezebox-Radio-Firmware
  und nicht die UE-Smart-Radio-Linie (SRM 1.x).
- LMS 8+ verlangt wegen eines Versionsvergleichsfehlers der Radio-Firmware
  einen Patch bzw. eine kompatible Versionsmeldung (`7.999.999`).
- Direct Streaming (`strm` mit `autostart 2/3`) lässt das Radio die
  Stream-URL selbst abrufen.

### Werkzeuge

- Git 2.56.1.2 mit Zustimmung der Nutzerin/des Nutzers per `winget`
  installiert, lokales Repository initialisiert.

### Offen

- Geräte-ID und Capabilities des Radios sind noch nicht per Mitschnitt
  bestätigt.
- Discovery-TLVs, CometD-Kanäle, Codec-/TLS-Fähigkeiten und Versionsfeld
  sind in Etappe 2 zu messen.

### 30.12.2026 · Teilauftrag 4v · Veröffentlichung
- Geändert · PROJECT_STATE.md um bestätigten Pages-Abruf und Layouttest ergänzt.

## 2026-12-30 · 4w
- Hinzugefügt · Browser-Installer, zweisprachiger Fortschritt, Prüfungen,
  automatischer Pages-Build mit Treiber und öffentlicher Firmware für zwei Chips.
- Geändert · Verlinkung im WLAN-Dialog nur bei freiem Port.

### 30.12.2026 · 4w · Deployment
- Geändert · PROJECT_STATE.md um den Live-Test des Installers ergänzt.
