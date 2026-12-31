# STATUS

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

30.12.2026 · Teilauftrag 4v · 0.16.0-usb. Bestätigt · WLAN-Dialog
in docs/, beide Builds und S2-Profiltest erfolgreich. S2-Wiederöffnung
über USB und WLAN-Wiederverbindung bleiben unsicher. Siehe
[PROJECT_STATE.md](PROJECT_STATE.md) und TEST_REPORT §31.

30.12.2026 · **Bestätigt** · S2 nach vollständiger Sicherung geflasht,
Hash, Boot, USB und WLAN-Anmeldung geprüft. Webtest mit TCP-Timeout,
RSSI bis −96 dBm. **Offen** · Empfang verbessern, Webtest wiederholen,
danach Wiedergabe prüfen. Siehe TEST_REPORT §30.

30.12.2026 · **Bestätigt** · Ergänzung 4s, 0.15.1-stage04s auf NodeMCU-32S
geflasht und Wiedergabe über USB wieder gestartet. Beide Builds mit
Core 4.0.0 erfolgreich. S2 nur gebaut, 624 Byte statische DRAM-Reserve.
**Offen** · Ursache der Ausfälle und automatische Wiederaufnahme am Gerät.
USB-Dauermessung seit 08:54:10 MEZ, nach 24 Stunden auf Lücken und
Trennungen prüfen (TEST_REPORT §29).

21.12.2026 · 14:54:41 MEZ · **Bestätigt** · Erneuter Verbindungsverlust
nach manuellem Radiostart. RX-Stillstand vor Schreibfehler, siehe §28.

21.12.2026 · 07:18:10 MEZ · **Bestätigt** · COM5 verlor die Sitzung
nach längerem SlimProto-RX-Stillstand. Zeitfolge in TEST_REPORT §28.

21.12.2026 · **Bestätigt** · Ab 06:59:31 erweiterter Monitor auf COM5.
Kein Abbruch im Kurztest. Ursache offen, siehe TEST_REPORT §28 und TOOLS.

21.12.2026 · **Bestätigt** · USB-Langzeitmonitor für 4s auf COM5
um 06:55:08 MEZ gestartet. Neue TCP-Verbindung um 06:55:19 erfasst.
Vor Flash oder SCPI auf COM5 Monitor beenden, siehe docs/TOOLS.md.

21.12.2026 · **Bestätigt** · 4s am NodeMCU-32S abgenommen. API und
Wiedergabe zusammen geprüft, Testzugang widerrufen. Auf Nutzerwunsch
zusätzlich S2-Build mit D-073 erfolgreich. **Blockiert** · COM6
antwortet nicht mehr. Nur den S2 mit BOOT neu anschließen, Chip
prüfen, Sicherung und Flash nachholen. Siehe TEST_REPORT §28.

20.12.2026 · **Bestätigt** · 4r nach Rechnerwechsel auf COM5 mit IP.
Gerätetest und Chrome auch bei Wiedergabe bestanden (TEST_REPORT §27).
Später Player-Verbindung verloren. 4s implementiert, gebaut und geflasht,
0.15.0-stage04s. Hosttests bestanden. Nach Neustart ohne IP, daher
Gerätetest für API und Logitech-Sitzung blockiert. Als Nächstes
`NET:IP?` prüfen, siehe PROJECT_STATUS und TEST_REPORT §28.

19.12.2026 · 4r implementiert, kompiliert und auf ESP32 verifiziert
(Version und Datenbestand). Browser- und Hosttests bestanden. Keine IP
unter 4r und beim Gegenversuch mit 4j. Aktuell wieder 4r. Zuerst nach
IP-Zuweisung Gerätetest gemäß TEST_REPORT §27 nachholen, dann 4s.

19.12.2026 · 4q abgeschlossen. Architektur, Vertragsprüfung und Baseline
siehe TEST_REPORT §26. Keine Webfunktion aktiviert. Weiter mit 4r, zunächst
synthetische Ansichten und Gzip-Build. Alte GET-Aktionen gesperrt lassen.

19.12.2026 · 4j gebaut und geflasht, Anzeigeprüfung am Radio offen (§25).

Stand 19.12.2026 · 4h und 4i geflasht (0.12.0, D-067/068). Namenssuche am ESP32 per simuliertem Menürequest und Streamstart bestätigt. Physische Eingabe, Mehr-Taste und NVS-Neuschreiben offen. 4f zurückgestellt, kein Dauertest.

**4b – Radio Browser am Radio** · D-059, 0.6.0-stage04b geflasht. Menüabruf und Wiedergabe über HTTPS-Proxy am Gerät bestätigt. Ein Verbindungsabbruch beim ersten SCPI-Lauf, siehe TEST_REPORT §14.

**4a – Radio Browser per SCPI.** *Bestätigt* am 18.12.2026: D-057/D-058 auf ESP32 geflasht, Web-UI aus, 97 % Flash, 31 % RAM, C++ 1.325/0, Python 25/25, acht API-Replays. Alle zehn Befehle, Direkt- und HTTPS-Kurztests bestanden. Siehe [PROJECT_STATUS.md](PROJECT_STATUS.md) und TEST_REPORT §13.

## Vorheriger Hardwarestand
**Etappe 3d – Erweiterte Streaming-Unterstützung: abgeschlossen (Abgleich 2026-12-17, H4 bestanden, H3 und H9 teilweise belegt).**
3c ist abgeschlossen/committet (`60122e9`, s. u.). 3d umgesetzt: zentraler
`StreamResolver` (Redirects ≤5 + Schleifenerkennung, M3U/PLS ≤8 KB, HLS
abgelehnt, MP3/AAC-ADTS, MP4-Container abgelehnt), Einzel-Stream-Proxy
9001 (AUTO/DIRECT/PROXY, Direkt bevorzugt; Ringpuffer Default 16 KB aus
`Config.h`, TLS nur mit CA-Bundle+NTP, Zertifikat=1012 nicht retryfähig,
Token+Radio-IP-Bindung), ICY-Filter (fragmentierte Blöcke, PassThrough,
Titel/Interpret), begrenzte Wiederverbindung (Controller+Proxy je max. 5),
Senderdatenbank v2 (v1-kompatibel, Status nur RAM), SCPI/Web-Diagnose
(`PLAY:MODE/FORMAT/BITR/TITLE/ARTIST/BUF/RX/TX/RECON/URL:RES`,
`SYST:HEAP:MIN/MAXBLOCK`). **Automatisiert belegt:** Host-C++ **1.204/0**,
Python **25/25**, Arduino-Compile Exit 0 (**1.289.483 B (98 %)**, global
101.156 B (30 %), `0.4.0-stage03d`). Etappe **abgeschlossen und lokal committet**
(`Stage 03d - Extended streaming support` in `git log`).
**WLAN steht** (ESP32 `192.0.2.42`, Radio `192.0.2.65`). **Hardwarematrix
2026-12-14/15/16:** H1/H2/H3 (MP3)/H5/H6/H8 *bestätigt* (Log; H3 DLF-HTTPS
vom Nutzer hörbar bestätigt), **H7 *bestätigt*** (Radio-Display 2026-12-16
vom Nutzer bestätigt; SCPI/Web zuvor), H11 *bestätigt* (Fixes
D-049/D-050, Retest bestanden), **H10 *bestanden*** (SomaFM HTTPS
65,5 min durchgehend PLAYING, 0 Abbrüche/Disconnects, `serial_3d_h10j.log`),
**H12/H13 *bestätigt*** (LMS aus; Heap/Ring final in MEMORY_USAGE §4.1).
**H4 bestanden am 17.12.** (`ice.abradio.cz`, HTTP → HTTPS, hörbar,
RECON 0). *Teilweise:* H3 (HTTPS-AAC am Gerät offen, kein neuer
Sendereintrag gewünscht) und H9
(DNS-Fall ohne Schleife; Upstream-TLS-Reconnect im h10h-Lauf belegt;
WLAN-Unterbrechung nicht gezielt ausgelöst; Reconnect nach Radio-Trennung
funktionierte).
TLS-Fixes D-046/D-047, H4-Fix D-048, H11-Fixes D-049/D-050
und H10-Fixes D-051/D-052/D-053/D-054 im Gerät (s. u.).
**Flash 2026-12-13 erfolgt (Freigabe erteilt):** Erster Boot zeigte eine
Panic-Schleife (`StationStore::deserialize`, ~9-KB-Pending-Array sprengte den
loopTask-Stack beim NVS-v1-Load) – behoben durch Zweipass-Deserialisierung
(Host-Tests 1.204/0), erneut geflasht, Boot + SCPI-Neubefehle laufen
(Heap 125.020/min 121.412/MaxBlock 63.476).
**Zweiter Hardwarebefund (2026-12-13):** Beim ersten Senderstart aus dem
Radio-Menü Stack-Canary-Panic im loopTask (8-KB-Stack; Kette
`ResolverSession::begin → canonicalKey → std::string` im HTTP-Pfad) –
behoben mit `SET_LOOP_TASK_STACK_SIZE(16 KB)`, erneut geflasht
(1.289.411 B/98 %, Host 1.204/0), Boot + SCPI ok. Die damalige
WLAN-Blockade ohne IP (Ursache *unbelegt*) ist nicht mehr
aufgetreten; ESP32 läuft seit 2026-12-14 stabil im Netz.
Umgesetzt (3c): Senderdatenbank
mit 10 HTTP-Sendern (8× SomaFM, DLF, MDR Jump – header-verifiziert), Favoriten/
MRU-10, SlimBrowse-Menüs am Radio, Web-Senderliste, SCPI `STAT:*`, NVS-Persistenz
(D-030…D-034). **Hardwaretest 3c bestanden (2026-12-13):** Lesend per SCPI *bestätigt*: `0.3.0-stage03c` läuft,
Auswahl `soma-dronezone-mp3`, Hörbarkeit nutzerbestätigt. Serien-Logs
`serial_3c_menu6–12.log` (Temp, nicht im Repo): 59× „Sender gesetzt“+`STMs`
(menu11+12: 32; u. a. CometD `radios playlist play`) → ≥30 Wechsel belegt;
menu11: 131× `mixer volume`→`audg`, 2× `pause`, 1× Favoriten-Play. **≥30 min
mit Drone Zone erreicht:** Startfenster 10:11:33–10:14:42, Logsegment
10:30:31–10:56:31 lückenlos (`STMt`, kein HELO/DSCO), Endcheck 10:56:51
weiterhin Drone Zone; Nutzer: „läuft, keine Unterbrechung“. Der frühere
Groove-Salad-Versuch brach bei ~15,9 min ab (menu12; Muster wie 3b,
*plausibel*, Ursache *unbelegt*). **Pause/Play am Gerät belegt:** 2 Zyklen
im Log (Pause → `strm s` + `STMs` PLAYING), Nutzer: „pause ok, play ok“;
ein separates `stop`-Kommando nutzt die Taste nicht (Pause = Stopp,
Playlist bleibt). **Favoriten belegt:** Drone Zone per Web-Oberfläche neu
gesetzt (`STAT:FAV:LIST?` danach Groove Salad, Drone Zone, DLF) und über
das Radio-Menü Favoriten hörbar gespielt (Auswahlwechsel per `STAT:SEL?`
belegt). **Persistenz belegt:** Nach freigegebenem ESP32-Neustart
`SYST:UPT?` 444 s (vorher 7.657 s), `STAT:SEL?` und `STAT:FAV:LIST?`
unverändert, `STMt` wieder fließend. HELO nach Factory-Reset erneut
belegt (Model baby, Firmware 7.7.3-r16676). Details TEST_REPORT §11.3–§11.8.

## Zuletzt committet (Branch `main`, kein Remote)

- Etappe 1 `1e09225`, 2a `8beb35a`, 2b `b6096fe`, 02c `492a03a`, 3a `d7f7bf4`, 3b `c02ccd1`, 3c `60122e9` (`Stage 03c - Native radio menu station control`), 3d im Git-Log (`Stage 03d - Extended streaming support`).
- `captures/` und lokale `Secrets.h` sind gitignoriert, nie committen/loggen. Serien-Logs liegen nur in Temp (nicht im Repo).

## Erledigt (abgeschlossene Aufgaben)

- **Etappe 1:** Gerüst, `docs/RESEARCH.md`/`PROTOCOL.md`/`TESTPLAN.md` (Commit `1e09225`).
- **Etappe 2a:** Umgebung lesend geprüft (Win11, Python 3.13.17, Git, Wireshark 4.6.10); `tools/radio_tools/` + CLIs (`env_check`, `list_adapters`, `capture`, `analyze_pcap`, `make_testdata`); synthetische Fixtures in `tests/fixtures/synthetic/` (kein Gerätebeleg, Regel 27); **25/25 Python-Tests**; `docs/NETWORK_SETUP.md`/`TOOLS.md`/`TEST_REPORT.md`/`FIRST_HARDWARE_CONNECTION.md`; Regeln 25–30 in AGENTS.md.
- **Etappe 2b + 02c:** Npcap installiert, ICS aktiv (Ethernet `198.51.100.1/24`, WLAN bleibt Uplink). Versuche 2–5 *bestätigt*: Radioverkehr, LMS 9.1.1 als Referenz (D-017), HELO/Discovery/CometD dekodiert, Auslöser war Serverauswahl im Radio-Menü; Direkt-Streaming HTTP-MP3/AAC *bestätigt*, HTTPS nur via LMS-Proxy (`docs/DIRECT_STREAMING.md`, D-018).
- **Etappe 3a:** ESP32-Firmware (NodeMCU-32S): Discovery, SlimProto, CometD ohne Wiedergabe; Hardware: 777 s stabil, Reconnects verarbeitet (D-022…D-025, TEST_REPORT §9).
- **Etappe 3b:** Direkt-Streaming SomaFM Groove Salad hörbar am Radio (SCPI + Web, Nutzerbestätigung), ≈16,4 min stabil, Stop/Restart/Lautstärke hörbar (D-026…D-029, TEST_REPORT §10).
- **Etappe 3c abgeschlossen (inkl. Hardware-Abnahme 2026-12-13):** `StationStore` (stabile IDs, Favoriten, MRU-10, Custom-Sender), NVS-Persistenz, Radio-Menü, Web-Senderliste, SCPI `STAT:*`, einziger Auswahlpfad `SlimProtoServer::selectStation()` (D-030…D-034).
- **Etappe 3d automatisiert (2026-12-13):** Resolver/Proxy/AAC/ICY/Reconnect/Senderdatenbank-v2/SCPI-Web-Diagnose wie oben (D-035…D-045); Hardwarematrix 2026-12-14/16 abgeschlossen (§12.2).
- **3d-Flash + Boot-Fix (2026-12-13):** `0.4.0-stage03d` geflasht (Hash verifiziert); Boot-Panic in `deserialize` gefunden und per Zweipass behoben, erneut geflasht; `*IDN?`/`SYST:HEAP:*`/`PLAY:*` antworten korrekt; NVS-Auswahl `soma-groovesalad-mp3` geladen. Die damalige WLAN-Blockade ohne IP trat später nicht mehr auf.
- **3d-Stack-Fix (2026-12-13):** Senderstart aus Radio-Menü löste Stack-Canary-Panic im loopTask aus (8-KB-Stack im Resolver-Pfad); `SET_LOOP_TASK_STACK_SIZE(16 KB)` in `main.cpp`, erneut geflasht, Boot ok.
- **3d-TLS-Fixes D-046/D-047 (2026-12-14/15):** TLS-Heap-Reserve nur kurz zwischen Resolver-Hops (RAII, 4-KB-Stufen, `MALLOC_CAP_DEFAULT`-Messung), keine Dauerreserve ab Boot (diese ließ `malloc` verhungern → wiederholte `abort()` beim CometD-`menustatus`; Zusammenhang *plausibel*, danach 0 Abbrüche); Playlist- (8 KB) und Ringpuffer vor TLS-Hops freigeben, lazy neu allozieren; Reserve beim Reconnect-Wiedereinstieg freigeben. Danach DLF-HTTPS (2 Hops + Proxy) und SomaFM-HTTPS PLAYING; DLF vom Nutzer hörbar bestätigt. MDR-HTTPS wird korrekt abgelehnt (Serverzertifikat `CN=dispatcher.rndfnk.com`, Hostname-Mismatch, 1012 ohne Retry).
- **3d-H4-Fix D-048 (2026-12-15):** `playInternal(..., forceResolve)` – nach Radio-RESP 301 auf HTTPS wird die Auflösung erzwungen statt denselben Direkt-`strm s` endlos zu wiederholen (Schleife >2 min beobachtet). `ice.abradio.cz`: 1× 301 → `HTTPS_PROXY redirects=1` → PLAYING; totes Ziel → FAILED nach 5 Reconnects.
- **3d-H11-Fixes D-049/D-050 (2026-12-15):** Zweimal `abort()` bei Weblast parallel zum Proxy (addr2line-Backtraces): `std::string`-`operator+` beim CometD-Flush und 32-KB-Wachstumsschritt der WebPage. `writeEventChunk()` allokationsfrei; die Seite wird jetzt fragmentweise per `PageSink` als chunked-Antwort geschrieben (512-B-Puffer) – ein behaltener 16-KB-Puffer hatte den TLS-Handshake-Block zerschnitten (PSA −141, D-050). Retest bestanden: PLAYING durchgehend, 8/8 GETs = 200 parallel zum Proxy, 0 Abbrüche.
- **3d-H10-Fixes D-051/D-052/D-053/D-054 (2026-12-15):** D-051: `abort()` ~0,4 s nach Proxy-Start durch allozierendes Log-`substr()` → printf-Präzision ohne Kopie. DLF-HTTPS danach 34,7 min stabil; Retest mit D-052 (Upstream-Timeout 100 ms) brach nach ~77 s ab. Eigentliche Blockade (*bestätigt*): Core-`NetworkClient::write()` friert bei gesättigtem Radio-Ausgangspuffer (Flusskontrolle) bis zu 10,0 s ein (10×1-s-`select()`-Retries; `setTimeout` wirkungslos) → Radio schließt die Proxy-Verbindung. D-053: nicht-blockierendes Schreiben (`select()` 0 + `lwip_send(MSG_DONTWAIT)`). Der h10g-Lauf abortierte nach ~67 s im CometD-Status-Push (`bad_alloc`, fragmentierter Heap); D-054: `try/catch`-Degradierung statt `abort()` in `HttpServer`, geflasht (Hash verifiziert). ≥60-min-Retest h10h brach nach 19,3 min ab: 0 ESP32-Abbrüche, Upstream-Reconnect bei ~94 s erfolgreich, aber Radio-Ausgangspuffer 99,8 % gesättigt, keine STMt mehr ab Sekunde 1.151, SlimProto-Keepalive-Write 9 s blockiert (0/30 B, D-053-Restrisikopfad eingetreten), Radio schloss SlimProto selbst → IDLE, kein Neuverbinden (Mitschnitt gestoppt). Details TEST_REPORT §12.2 H10. Nach dem D-054-Flash zeitweise keine DHCP-IP (Router-Transient *plausibel*); ESP32 (`192.0.2.42`) und Radio (`192.0.2.65`) danach wieder erreichbar, `PLAY:CONN? = 1`.

## Geänderte Dateien (Etappe 3d, Commit f938197)

- **Neu:** `StreamResolver.{h,cpp}`, `RingBuffer.h`, `HttpChunkedDecoder.{h,cpp}`, `IcyMetadata.{h,cpp}`, `StreamProxy.{h,cpp}` (alle `firmware/src/`); `docs/STREAM_RESOLVER.md`, `docs/HTTPS_PROXY.md`, `docs/ICY_METADATA.md`, `docs/AUDIO_FORMATS.md`, `docs/RECONNECTION.md`
- **Firmware geändert:** `Config.h`, `PlaybackController.{h,cpp}`, `SlimProtoServer.{h,cpp}` (inkl. TLS-Reserve-Fixes D-046/D-047), `StationStore.{h,cpp}`, `ScpiCommands.{h,cpp}`, `WebPage.{h,cpp}`, `HttpServer.cpp`, `main.cpp`, `firmware/test/host/test_main.cpp`, `firmware/test/run_host_tests.ps1`
- **Doku geändert:** `CHANGELOG.md`, `DECISIONS.md` (D-035…D-054), `ROADMAP.md` (3d), `docs/STREAMING_ARCHITECTURE.md`, `docs/SCPI_COMMANDS.md`, `docs/MEMORY_USAGE.md` (§4 mit Laufzeitwerten), `docs/PROTOCOL.md`, `docs/TESTED_RADIO_STATIONS.md`, `docs/TEST_REPORT.md` (§12.2 Matrixstand), diese `STATUS.md`
- Keine Dateien der Etappen 4–8 angefasst; Flash nur mit ausdrücklicher Freigabe (COM4, Hash verifiziert); keine Installation, keine Netz-/Radioänderung.

## Build- und Testergebnisse (zuletzt belegt, getrennt: automatisiert vs. Hardware)

| Stand | Host-C++ | Python | Arduino-Compile (ohne PSRAM) | Hardware |
|---|---|---|---|---|
| 3b `0.2.0-stage03b` | 602/0 | 25/25 | 1.039.709 B (79 %) / 69.248 B (21 %) | Wiedergabe hörbar, ≈16,4 min (TEST_REPORT §10) |
| 3c `0.3.0-stage03c` | 780/0 | 25/25 | 1.066.281 B (81 %) / 84.360 B (25 %) | ≥30 Wechsel, Volume, ≥30 min (Drone Zone) belegt; Groove-Versuch abgebrochen (§11.4/§11.5) |
| 3d `0.4.0-stage03d` | **1.204/0** | **25/25** | **1.289.483 B (98 %) / 101.156 B (30 %)**; nach Stack-Fix 1.289.411 B | **Ausgewertet:** H1–H2, H4–H8 und H10–H13 bestätigt, H3/H9 teilweise (§12.2, Messlücken in MEMORY_USAGE §4.1) |

- **Abschluss 2026-12-15 erneut ausgeführt:** Python 25/25, Host-C++ **1.204/0**, Arduino-Compile/Flash (COM4, mit Freigabe) je Exit 0, Hash verifiziert – zuletzt D-054-Build (`bad_alloc`-Schranke in `HttpServer`). Damals war die Hardwarematrix H1–H13 im Lauf (§12.2); Serien-Logs lokal in `%TEMP%\opencode\serial_3d_*.log`.
- Wiederholung 2026-12-17 (*bestätigt*): Python 25/25, Host-C++ 1.204 Checks ohne Fehler, Arduino-CLI für NodeMCU-32S ohne PSRAM erfolgreich (1.283.307 B Flash, 97 %, 27.413 B frei, globale Variablen 101.164 B, 30 %). Kein Upload, kein neuer Hardwaretest.
- Testaufrufe: `& $py tests\run_tests.py`, `powershell -ExecutionPolicy Bypass -File firmware\test\run_host_tests.ps1`, `firmware\tools\compile_arduino_cli.ps1` (optional `-Upload -Port COM4`). Vor jedem Commit ausführen und hier dokumentieren (Regel 13).

## Bekannte Fehler / Beobachtungen

- **3c-Radiomenü:** hardware-bestätigt (2026-12-13); `menustatus`-Push-Form weiterhin unbekannt, Stub `{}` (D-032). Pause/Play-Verhalten s. D-034.
- **3d-Grenzen (Hardware teilweise belegt):** TLS nur mit Mozilla-CA-Bundle (eigene Sender-CAs schlagen als 1012 fehl; MDR-HTTPS-Host präsentiert `CN=dispatcher.rndfnk.com` → korrekt abgelehnt); ICY-Anzeige am Radio-Display am 16.12. *bestätigt* (H7); Flash-Reserve im ersten 3d-Build nur 21.237 B (98 % belegt); RESP-Timeout 10 s gegenüber TLS-Erstaufbau mit NTP-Warten in den Matrixläufen ohne Beobachtung eines Timeouts; TLS-Handshakes hängen am größten zusammenhängenden `MALLOC_CAP_DEFAULT`-Block (D-046/D-047, MEMORY_USAGE §4.1).
- **Langzeit-Abbruch ~16 min nur bei Groove Salad beobachtet (*plausibel* Muster, Ursache *unbelegt*):** 3b ≈16,4 min, 3c menu12 ≈15,9 min (`STMt`-Ende, 885-s-Lücke, HELOs). Dagegen Drone Zone 2026-12-13 >40 min ohne Abbruch (s. o.). Heap unauffällig (aktuell frei 193.692 B, min. 122.636 B).
- **Kosmetik:** Radio meldet Playername als `nil`, Server stellt `Squeezebox Radio` dar.
- **Umfeld (kein Firmwarefehler):** Router-DHCP hing einmal (Neustart half); Radio fällt gelegentlich aus dem WLAN und hängt nach Störungen ggf. am parallelen PC-LMS – vor Hardwaretests prüfen: Radio im selben WLAN mit DHCP-IP (kein APIPA), `ESP32 Radio Server` gewählt, kein Firmware-Update annehmen.
- **HELO-Re-Check erledigt:** Firmware 7.7.3-r16676 nach Factory-Reset am 2026-12-13 erneut per HELO belegt (§11.8).

## Blockiert / Offene Aufgaben

- **Abgleich vor 4 (17.12., TEST_REPORT §8):** T2-13 Ogg/FLAC vertagt. T2-15/17/18 am LMS weiter offen bzw. teilweise belegt, nur Discovery im Nachtest. Test-LMS beendet. ESP32 auf ursprünglichem Sender, AUTO, STOPPED, 18 Einträge.

1. **Etappe 3d abgeschlossen und committet** (`Stage 03d - Extended streaming support`). *Bestätigt:* H1–H2, H4–H8, H10 (SomaFM HTTPS 65,5 min), H11, H12, H13; H3 nur für HTTPS-MP3 belegt, H9 ohne gezielte WLAN-Unterbrechung (DNS-Fall, Upstream-Reconnect, Reconnect nach Radio-Trennung belegt).
2. **Offene Risiken (nicht 3d-blockierend, TEST_REPORT §12.3):** DLF-Stillstand im h10h-Lauf (Radio friert Zähler ein, *unbelegt*); ESP32-Netzwerk-Stack-Hänger (Reset half, *unbelegt*); Core-Schreib-Retry in SlimProto/HTTP (Restrisiko D-053); TLS-Speicherdruck bei H4 am 16.12. plausibel (PSA −141).
3. Bekannt aus 3b/3c: Groove-Salad-Langzeitabbruch ~16 min (*unbelegt*, kein Kriterium mehr); Versuch-1-Stille *unbelegt*.

## Offene Fragen (nur ungelöste; Rest s. DECISIONS/PROTOCOL)

- Ursache des Radio-Stillstands bei DLF-HTTPS (h10h) und des ESP32-Netzwerk-Stack-Hängers?
- Behält das konkrete Radio alle SlimBrowse-Feldpfade aus D-032?
- Ungeklärtes DHCP-Paar (chaddr ohne lokalen Adapter): ICS-intern ist *plausibel*, nicht belegt.

## Nächste konkrete Arbeitsschritte

1. Stillstand gezielt mit kontrollierter Quelle auslösen und Wiederanlauf am Gerät prüfen. Automatischer Mirror-Wechsel am Gerät offen.
2. Optional nicht-blockierendes Schreiben auch in `SlimProtoServer`/`HttpServer` prüfen (D-053-Restrisiko).

## Übergabe-Hinweis Kontextmanagement (für Modell/Sessionwechsel)

- **Start:** Pflichtdateien vollständig gemäß AGENTS.md lesen. PROJECT_STATUS.md enthält die aktuelle Übergabe.
- **Pfade:** Python `$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"` (nicht `python`-Stub); Git `C:\Program Files\Git\cmd\git.exe`. Serienzugriff COM4 ohne pyserial: `.NET`-SerialPort-Skript `%TEMP%\opencode\serial_tool.ps1` (nicht versioniert).
- **Verboten ohne Freigabe:** Installation, Netz-/ICS-Änderung, Aufnahme, Flash/Radioeingriff, Remote/Push. Keine Secrets committen. Fakten kennzeichnen (*bestätigt/plausibel/unbelegt*), nichts erfinden.
- ICS ist aktiv (`198.51.100.1/24`). Generelle Flash-Freigabe vom 18.12.2026 für den Projekt-ESP32. Die Logitech-Firmware bleibt unangetastet.

## 4w · 30.12.2026
Installer für die aktuelle Version vorbereitet. Siehe PROJECT_STATE.md
und TEST_REPORT §32. Browser-Schreibtest offen.
