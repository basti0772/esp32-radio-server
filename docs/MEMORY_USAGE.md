# MEMORY_USAGE – Speicher- und Ressourcenwerte (bis 4s)

## 4s · 30.12.2026 · 0.15.1

**Bestätigt** · Arduino-ESP32 4.0.0, min_spiffs, jeweils 1.966.080 Byte
App-Platz. NodeMCU-32S 1.331.231 Byte Programm und 89.500 Byte globale
Daten. ESP32-S2 1.309.296 und 114.956 Byte. Laut S2-Linkerkarte bleiben
zwischen BSS-Ende 0x3ffddd90 und Segmentende 0x3ffde000 nur 624 Byte.
Das ist keine Messung des freien Laufzeit-Heaps.

## 4g · 19.12.2026

*Bestätigt* durch die Arduino-CLI-Builds für NodeMCU-32S.

| Version | Profil | App-Slot | Programm | Frei pro Slot | Globale Variablen |
|---|---|---:|---:|---:|---:|
| 0.9.0 | default | 1.310.720 | 1.301.391 | 9.329 | 86.420 |
| 0.10.0 | min_spiffs | 1.966.080 | 1.300.087 | 665.993 | 86.420 |

Alle Werte in Byte. Die Reserve wächst um 656.664 Byte. Beide App-Slots
sind einzeln nutzbar, ihre Kapazitäten werden nicht addiert. SPIFFS
schrumpft von 1.441.792 auf 131.072 Byte. NVS bleibt bei 0x9000 mit
20.480 Byte. Auch otadata und coredump behalten Lage und Größe.
Keine zusätzliche RAM-Kapazität. Migration siehe [Buildhinweise](../firmware/README.md#flash-aufteilung-ab-4g).

## 4b bis 4d · 18./19.12.2026

*Bestätigt* durch Arduino CLI für NodeMCU-32S ohne PSRAM.

| Version | Programm (Byte) | Globale Variablen (Byte) |
|---|---:|---:|
| 0.6.0 | 1.289.359 | 103.404 |
| 0.6.1 | 1.289.999 | 82.572 |
| 0.6.2 | 1.290.443 | 82.572 |
| 0.7.0 | 1.293.823 | 83.076 |
| 0.7.1 | 1.294.751 | 83.132 |
| 0.8.0 | 1.298.247 | 83.236 |

12.473 Byte Programmreserve bei 0.8.0. Sender- und Logo-URLs belegen abhängig
vom Inhalt Heap. Für TLS zählt die tatsächliche Verfügbarkeit vor dem
Handshake, siehe TEST_REPORT §15. Web-UI weiterhin aus.

## Frühere Messungen

Stand: 2026-12-15. 3a–3c-Werte *bestätigt* durch Compile-Ausgaben bzw.
Hardware-Messungen; 3d-Compilewerte *bestätigt* (Compile
2026-12-13/14); 3d-Laufzeit-Heaps aus der laufenden Hardwarematrix
(§12 TEST_REPORT), Belege in lokalen Serien-Logs
(`%TEMP%\opencode\serial_3d_*.log`, nicht im Repo).
Board: NodeMCU ESP32 (ESP32-WROOM-32, 4 MB Flash,
520 KB SRAM, **keine PSRAM**, Arduino-ESP32-Core 4.0.0).

## 1. Flash / statischer RAM (Compile)

| Stand | Programm (Sketch) | Globale Variablen |
|-------|-------------------|-------------------|
| 3a (2026-12-11) | 1.010.657 Bytes (77 % von 1.310.720) | 64.600 Bytes (19 % von 327.680) |
| 3b (2026-12-12) | **1.039.709 Bytes (79 %)** | **69.248 Bytes (21 %)** |
| 3c (2026-12-12) | **1.066.281 Bytes (81 %)** | **84.360 Bytes (25 %)** |
| 3d (2026-12-13) | **1.289.483 Bytes (98 %)** | **101.156 Bytes (30 %)** |
| 3d nach 16-KB-loopTask-Stack-Fix (2026-12-13) | **1.289.411 Bytes (98 %)** | **101.156 Bytes (30 %)** |
| 3d Vergleichsbuild (2026-12-17) | 1.283.307 B (97 %) | 101.164 B (30 %) |
| 4a Radio Browser (2026-12-17) | 1.290.967 B (98 %) | 106.300 B (32 %) |

Der 3d-Flash-Zuwachs (~215 KB gegenüber 3c) umfasst das TLS-
Subsystem (`WiFiClientSecure`, mbedTLS, Mozilla-CA-Bundle) sowie
Resolver/Proxy/ICY; die verbleibende Reserve zur 1,4-MB-Partition
(1.310.720 Bytes) beträgt nur noch **21.237 Bytes**. Globale
Variablen wachsen nur um ~17 KB, weil Proxy-Objekt und Ring-
speicher bewusst auf dem **Heap** liegen (s. §4; statisches DRAM
war nach der Integration um ~24,7 KB über seinem Segmentlimit,
D-045). Jede weitere Feature-Erweiterung muss Partitions- und
DRAM-Grenzen vorab prüfen (keine PSRAM-Annahme).

Der 3c-Zuwachs der globalen Variablen (~15 KB) ist die globale
`StationStore`-Instanz (max. 24 Sender à ~620 Byte plus MRU); der
Programm-Zuwachs umfasst Menü-/SCPI-/Web-Erweiterungen und das
NVS-Glue. Heap-Laufzeitwerte der 3c-Firmware liegen erst nach dem
Hardwaretest vor (offen, §11 TEST_REPORT).

## 2. Heap zur Laufzeit (Hardwaretest 3b, `SYST:HEAP?`)

| Zeitpunkt | Frei | Min. frei | Größter freier Block |
|-----------|------|-----------|----------------------|
| Nach Boot/WLAN (vor Player) | 214.196 Byte | 210.864 Byte | 110.580 Byte |
| Player verbunden, vor Play | 198.064 Byte | 179.452 Byte | 110.580 Byte |
| Während Wiedergabe (15-min-Aufzeichnung) | 198.292 Byte | 179.452 Byte (konstant) | 110.580 Byte |
| Nach SCPI-Stop (Funktionstests) | 181.884 Byte | 163.596 Byte | 110.580 Byte |
| Nach vielen Web-UI-Aufrufen (Tiefststand seit Boot) | 172.552 Byte | 146.328 Byte | 110.580 Byte |

„Min. frei“ ist der Tiefststand seit dem Boot (monoton fallend); der
freie Heap selbst schwankt mit den Sitzungen (z. B. 209.424 Byte in
einer späteren Messung). Die weitere Absenkung des Tiefststands
entsteht durch die transienten Allokationen beim Bau der Web-UI-Seite
(`WebPage`) über viele Aufrufe hinweg, nicht durch die Wiedergabe;
Reserve bleibt > 140 KB, größter Block unverändert 110.580 Byte.

Die Wiedergabe selbst (Direkt-Streaming) belegt keinen nennenswerten
Heap: Der ESP32 hält nur Steuerdaten; Audiodaten fließen direkt vom
Stationsserver zum Radio. Der Abfall zwischen Boot und Player-
Verbindung entsteht durch die SlimProto-/CometD-Sitzungen (3a-Stand),
nicht durch die Wiedergabe.

## 3. Begrenzte Puffer der Etappe 3b

| Puffer | Größe | Zweck |
|--------|-------|-------|
| `SlimProtoServer::txBuf_` | 1024 Byte | größtes Sende-Frame (`strm s` = 24 + Request < 768) |
| `requestBuf_` / `startPayload_` | 768 / 24+768 Byte | HTTP-Request bzw. `strm-s`-Nutzlast |
| `StreamUrl`-Felder | Host 128, Pfad 256, URL 512, Request 768 | URL-Zerlegung/-Bau ohne dynamische Strings |
| SCPI-Zeile (`main.cpp`) | 256 Byte | begrenzte Eingabelänge |
| Parser (3a) | 8192 Byte Gesamtspeicher | SlimProto-Framing |

Die Weboberfläche (`WebPage`) baut die Seite einmalig als
`std::string` pro Request (typ. wenige KB, transient); es gibt keine
externen JS/CSS-Ressourcen und keine wiederkehrenden Allokationen im
Wiedergabepfad. DNS (`WiFi.hostByName`) blockiert kurz (typ. < 1 s im
Heim-WLAN), während keine Wiedergabe läuft bzw. einmalig beim Start;
der 5-s-Heartbeat und der Watchdog bleiben davon unberührt
(Hardwaretest 3b, s. `docs/TEST_REPORT.md` §10).

## 4. Etappe 3d: Heap-Allokationen und Laufzeitmessung (Hardwarematrix läuft)

Alle 3d-Großpuffer werden fest dimensioniert alloziert und nie
wachsend - Allokationsfehler lassen den Direktpfad funktionsfähig
(Proxy dann unverfügbar, Fehler 1014). Playlist- und Ringpuffer
werden seit den Hardware-Fixes D-046/D-047 vor TLS-Hops gezielt
freigegeben und nach dem Handshake lazy neu alloziert (s. Tabelle):

| Allokation | Größe | Zeitpunkt |
|---|---|---|
| `StreamProxy`-Objekt (Clients, Kopf-/IO-Puffer, Filter) | festes Objekt (Header/Kopf 2×2 KB, IO 4×1 KB, Pending 2 KB u. a.) | `SlimProtoServer::begin()` |
| Ringpuffer-Speicher | `config::kProxyBufferBytes` (4096/8192/16384/32768; Default 16384, Fallback absteigend) | lazy in der Proxy-Session nach Upstream-Connect; vor TLS-Auflösung freigegeben (`releaseRingStorage()`, D-047) |
| Resolver-Kopfpuffer `fetchHead_` | 2048 Byte | `SlimProtoServer::begin()` |
| Playlistpuffer `playlistBuf_` | 8193 Byte | `SlimProtoServer::begin()`; vor TLS-Hops freigegeben, nach dem Handshake bei Playlists neu alloziert (D-047) |
| TLS-Heap-Reserve (temporär) | 16.384–65.536 Byte, feine 4-KB-Stufen | nur kurz zwischen Resolver-Hops des TLS-Fetches, nie ab Boot/dauerhaft (D-046) |

### 4.1 Laufzeitwerte aus der Hardwarematrix (2026-12-14/15, *bestätigt* aus Logs)

Gemessen wird mit zwei verschiedenen Blickwinkeln, die nicht
vermischt werden dürfen:

- `ESP.getFreeHeap()` / `ESP.getMaxAllocHeap()` (`MALLOC_CAP_INTERNAL`)
  melden laufend ~106–116 KB frei und einen größten internen Block
  von 53.236 Byte. Dieser Block ist für `malloc` **nicht** nutzbar.
- `tlsreserve::logHeap()` (`MALLOC_CAP_DEFAULT`) meldet den für
  `malloc`/mbedTLS maßgeblichen Wert: zusammenhängender Block
  typisch 36.852–53.236 Byte je nach Phase; nach einer
  Proxy-Session 42.996 Byte (SomaFM-HTTPS-Test).

| Phase | Freier Heap (INTERNAL) | Min. frei | Größter DEFAULT-Block | Beleg |
|---|---|---|---|---|
| Boot + WLAN + Radio verbunden (Leerlauf) | 110.228–110.944 B | 94.024 B | 53.236 B | `serial_3d_plfree_wait.log` |
| Vor TLS-Connect (DLF-Hop 1/2, SomaFM-HTTPS) | 113.972–115.896 B | 54.464–61.784 B | 53.236 B (INTERNAL-Anzeige); DEFAULT nach Reserve-Freigabe 36.852–51.188 B | `serial_3d_h3plfree1.log`, `serial_3d_somahttps1.log` |
| TLS-Handshake (Reserve belegt/freigegeben) | – | – | Reserve 32.768–49.152 B belegt, danach freigegeben: freier DEFAULT-Block 36.852–51.188 B; SomaFM-HTTPS: Reserve 40.960 B | `serial_3d_h3plfree1.log`, `serial_3d_somahttps1.log` |
| Proxy-Wiedergabe HTTPS | 115.132 B vor Connect | 56.520 B | 42.996 B nach Sitzungsende | `serial_3d_h3plfree1.log` |
| Direkt-Wiedergabe (MP3/AAC/PLS) | ~106–110 KB | ≥54 KB | – | `serial_3d_h5h2.log`, `serial_3d_h6h3h1.log` |
| 10 Senderwechsel gemischt (H8) | kein Absinken unter ~54 KB Min. | 54.464 B | Ring-Freigabe vor MDR-TLS-Hop: 8.192 B (Fallback-Größe dieser Session) | `serial_3d_h8switch.log` |
| H4 Proxy aktiv (17.12., SCPI) | 73.356 B | 55.228 B | – | INTERNAL-Maximum 53.236 B, Ring 8.192 B, RECON 0 |
| H4 nach STOPPED (17.12., SCPI) | 110.972 B | 54.052 B | – | INTERNAL-Maximum 53.236 B, Ring 0/8.192 B |
| H11 Web parallel zum Proxy (HTTP-Zähler 3 bis 11, 0 SlimProto-Trennungen) | 63.108–73.728 B | 54.060 B | – | `serial_3d_h11fix5.log`, 175–210 s ESP-Uptime |
| Stopp nach PLAYING (0 SlimProto-Trennungen) | 104.272 B | 56.008 B | – | `serial_3d_h3plfree1.log`, STOPPED bei 153.743 ms |
| SomaFM-HTTPS-Dauerbetrieb 65,5 min (H10/H13, final) | 72.776–73.036 B stabil (66.508 B kurzzeitig) | 54.576 B | 53.236 B (INTERNAL-Anzeige); DEFAULT nach Reserve-Freigabe 51.188 B (malloc-frei 62.680 B); Ring-Fallback 8.192 B; `PLAY:BUF?` = `0,8192`; RX 11,2 MB/10 min, TX 20,8 MB/20 min; 0 Abbrüche | `serial_3d_h10j.log`, `serial_3d_h10j_start.log` |

Erkenntnisse (*bestätigt* durch die Messreihe): Der Gesamt-Heap
ist nicht der Engpass, sondern der größte zusammenhängende
`MALLOC_CAP_DEFAULT`-Block. Eine Dauerreserve ab Boot
(49.152 B) ließ für `malloc` nur ~14 KB in Fragmenten übrig und
führte zu wiederholten `abort()`-Abbrüchen (Zusammenhang mit
Heap-Verhungerung *plausibel*); nach Entfernung der
Dauerreserve und mit der Kurzzeit-Reserve (D-046) plus
Playlist-/Ring-Freigabe vor TLS-Hops (D-047) traten in den damaligen TLS-
Folgelogs keine Abbrüche mehr auf. Spätere Abbrüche sind in D-049 bis D-054 dokumentiert. Die finalen
H13-Werte (alle Phasen inkl. paralleler Web-Nutzung, H11, und
65,5-min-Dauerbetrieb, H10) stehen in der Tabelle (*bestätigt*, Logabgleich 2026-12-17). Boot, WLAN und Player sind als gemeinsamer Leerlauf erfasst. Striche und fehlende Einzelwerte etwa für Ringgröße und Verbindungszähler bedeuten *unbelegt* für diese Phase; Abfragemittel
sind `SYST:HEAP?`, `SYST:HEAP:MIN?`, `SYST:HEAP:MAXBLOCK?`,
`PLAY:BUF?`, `PLAY:RX?`/`PLAY:TX?`.

## 5. Radio Browser (4a, 17.12.2026)

*Bestätigt* durch die beiden Builds vom 17.12. sind 7.660 B zusätzlicher
Flash und 5.136 B zusätzliche globale Variablen. Im App-Slot bleiben
19.753 B frei. Die 221.380 B rechnerisch verbleibender RAM sind kein
Messwert für den tatsächlich freien Heap.

*Bestätigt* durch den Quellcode: Zehn Stationen mit je 435 Byte für
Name, Ländercode, Codec und URL, dazu der Zähler. Während des Abrufs
liegt eine zweite begrenzte Seite auf dem Stack, damit nach einem
Fehler die vorige Seite lesbar bleibt. 256 B Empfangsblock, maximal
8 KiB Header und 64 KiB dekodierter Body, ohne vollständigen JSON-Puffer.
Der aktuelle loopTask ist mit 32 KiB konfiguriert. Seine verbleibende
Reserve beim TLS-Handshake ist *unbelegt*.

### Hardwarekorrekturen am 18.12.2026

*Bestätigt* durch Arduino CLI, NodeMCU-32S, unveränderte Partition:

| Stand | Programm | Globale Variablen | Freier App-Slot |
|---|---:|---:|---:|
| D-057 mit Web-UI | 1.291.331 B | 106.300 B | 19.389 B |
| D-058 ohne Web-UI, kompaktere Redirect-Historie | 1.281.923 B | 103.372 B | 28.797 B |

Die Differenz enthält beide Änderungen aus D-058. D-057 betrifft
zusätzlich dynamischen Speicher, der nicht in den globalen Variablen
enthalten ist. Der gemeinsame 2-KiB-Kopfpuffer und vier nur in
pollStream benötigte 1-KiB-Felder verkleinern die dauerhaften
Proxy-Puffer um 6 KiB. Laufzeitmessungen siehe TEST_REPORT §13.

## 4r · 19.12.2026 · Gemeinsame Weboberfläche

Bestätigt mit Arduino CLI, NodeMCU-32S, min_spiffs, alle Angaben in Byte.

| Stand | Programm | Frei pro Slot | Globale Variablen |
|---|---:|---:|---:|
| 4q | 1.309.991 | 656.089 | 89.076 |
| 4r | 1.319.399 | 646.681 | 89.092 |

Differenz +9.408 Programm und +16 statisches RAM. Die fünf Gzip-Dateien
belegen zusammen 6.862 Byte innerhalb des Programms. Beide Ziele
(25 KiB Gzip und 2 KiB zusätzliches statisches RAM) eingehalten.
238.588 Byte rechnerische RAM-Reserve sind kein Laufzeitmesswert.
Heap unter paralleler Wiedergabe und Browserlast bleibt offen.

## 4s · 20.12.2026 · API

**Bestätigt** · Arduino CLI, Core 4.0.0, NodeMCU-32S, min_spiffs.
1.328.835 Byte Programm, 637.245 Byte frei pro Slot. 89.388 Byte
globale Variablen, 238.292 Byte rechnerische RAM-Reserve. Gegenüber
4r +9.436 Byte Programm und +296 Byte statisches RAM. Gegenüber 4q
+312 Byte statisches RAM, Gzip unverändert bei 6.862 Byte.

## 4s · 21.12.2026 · ESP32-S2

**Bestätigt** · Erstes Linken mit unverändertem Katalog scheiterte
um 800 Byte in dram0_0_seg. Nur auf S2 je 32 statt 96 Byte für
den flüchtigen Stationsstatus. 24 × 64 = 1.536 Byte frei geworden.
Im zweiten Build liegt _bss_end bei 0x3ffddd20, das Segment endet
exklusiv bei 0x3ffde000. Somit verbleiben 736 Byte in diesem Segment.
Das ist keine Messung des Laufzeit-Heaps.

| Arduino CLI, min_spiffs | Programm | Frei pro Slot | Globale Variablen |
|---|---:|---:|---:|
| NodeMCU-32S | 1.328.835 | 637.245 | 89.388 |
| ESP32-S2 ohne PSRAM | 1.306.956 | 659.124 | 114.844 |

Die CLI meldet auf dem S2 212.836 Byte rechnerische RAM-Reserve.
Zusätzliche statische Daten müssen trotzdem in das jeweilige Segment passen.

## 4t – Referenz vor dem Umbau, 30.12.2026

Bestätigt, Stand 6a1b042. Arduino-CLI mit ESP32-Core 4.0.0, min_spiffs,
je ein leeres TEMP-Verzeichnis und firmware/tools/compile_arduino_cli.ps1
-Target nodemcu-32s bzw. esp32s2. Sketch / globale Daten in Byte
1.332.651 / 89.500 bzw. 1.310.644 / 114.956.

COM5, installierte 0.16.0-usb. SYST:HEAP? (frei / bisheriges Minimum /
größter Block, Byte). WLAN ohne Player bei 100 s 133460 / 127164 / 77812.
HTTP direkt bei 226 s 127840 / 96616 / 69620, RX/TX und Ring null.
Beim Senderwechsel Uptime zurückgesetzt, Ursache unbelegt. Nach erneutem
Start HTTPS bei 68 s 80700 / 56736 / 53236, TX 606285, Ring 16384,
RECON 0. Unterschiedliche Bootzyklen. loopTask 32768 Byte reserviert,
Hochwassermarke in der installierten Referenz nicht abrufbar.

### 4t – Vergleich in Byte

Bestätigt, identischer Core und identische Partitionen, lokale Builds.
Die Zahlen beziehen sich auf Sketch und globale Variablen der CLI.

| Ziel | Flash vorher | Flash 4t | gespart | RAM vorher | RAM 4t | gespart |
|---|---:|---:|---:|---:|---:|---:|
| ESP32 | 1332651 | 1316799 | 15852 | 89500 | 86956 | 2544 |
| ESP32-S2 | 1310644 | 1294908 | 15736 | 114956 | 113948 | 1008 |

Der S2 hatte bereits kleinere Statuskopien. Auf dem klassischen ESP32
entfallen 24 × 64 Byte. Beide sparen den separaten 768-Byte-Request.
Das Frontend umfasst Assets, WebResponse, API-Dispatcher, Limits und
ausstehende Webaktionen. WebPage war bereits eine ältere Hilfsklasse.
WebPolicy bleibt für die HTTP-Validierung erforderlich. WebAccess bleibt
für USB-Kopplung erhalten. Webdateien der Pages-Werkzeuge belegen keinen
Gerätespeicher.

### Speichergrenzen

- Die bestehende Obergrenze von 4096 Byte für eingehendes HTTP und die
  zwei 8192-Byte-Ausgabepuffer schützen die unabhängigen Antwortkanäle.
  Ohne belastbare Maximalwerte bleiben sie erhalten. Der POST-Body nutzt
  nach der Headerprüfung denselben String. Für JSON bleiben getrennte
  Ergebnisse und ausstehende Ereignisse wegen ihrer Lebensdauer erhalten.
- Der 8193-Byte-Playlistpuffer entfällt beim Start und bei reinen
  Audiostreams. Bei Playlists legt ihn fetchOnce bei Bedarf an. Vor TLS
  bleibt der Freigabepfad aktiv. Die Radio-Browser-Seite speichert zehn
  vollständige Treffer und bis zu 40 kompakte Einträge nach Bedarf.
  clear lässt die Vektorkapazität für den nächsten Abruf stehen. Der
  Vorteil einer Freigabe gegenüber erneuter Allokation ist unbelegt.
  Keine zusätzliche Kopie der Stationstabelle und keine neuen Caches.
- Zwei lokale 1024-Byte-Arrays im Proxy entfallen. Dies senkt den
  Quellcodebedarf an temporärem Speicher, gibt aber keinen reservierten
  Task-Stack an den Heap zurück. Der gemeinsame loopTask führt HTTP,
  SlimProto, USB und Proxy aus. Der reservierte Stack bleibt 32768 Byte.
- SYST:HEAP? umfasst internen Speicher, den malloc nicht vollständig
  verwenden kann. SYST:HEAP:DEFAULT? ist für den Ring aussagekräftiger.
  Minima gelten seit Boot einschließlich temporärer TLS-Reservierungen.
  Einzelwerte sind kein Fragmentierungs- oder Lecknachweis. PSRAM auf
  COM5 0/0. Die Standardgröße bleibt bei 16384 Byte.

### Laufzeit auf dem klassischen ESP32

Bestätigte Momentaufnahmen in Byte. In jeder Dreiergruppe stehen frei,
Minimum seit Boot und größter Block. Die Referenz enthält keine Abfrage
für DEFAULT oder Stackreserve. Unterschiedliche Uptime, Verbindungsphase
und Reihenfolge der Sender begrenzen die Vergleichbarkeit.

| Szenario | 0.16.0-usb intern | 4t intern | 4t DEFAULT | 4t Stackspitze |
|---|---|---|---|---:|
| Start ohne Player (11 bzw. 7 s) | 133600 / 129716 / 77812 | 145220 / 141656 / 86004 | 91416 / 87900 / 86004 | 4932 |
| IDLE mit Player (39 s) | offen | 142912 / 136028 / 81908 | 89108 / 82272 / 81908 | 5060 |
| HTTP direkt (226 bzw. 55 s) | 127840 / 96616 / 69620 | 139712 / 110632 / 81908 | 85908 / 56876 / 81908 | 7304 |
| HTTP-Proxy (79 s) | offen | 117280 / 101340 / 59380 | 63476 / 47584 / 59380 | 11320 |
| HTTPS-Proxy (68 bzw. 103 s) | 80700 / 56736 / 53236 | 81248 / 61808 / 53236 | 27444 / 8052 / 8692 | 13460 |

Gemessene Differenz frei am Start +11620, direkt +11872, bei HTTPS
+548 Byte. Der größte interne Block unter HTTPS blieb gleich. Kein
Nachweis, dass jeder TLS-Handshake mehr Reserve hat. Die größten
DEFAULT-Blöcke waren deutlich kleiner als die internen Werte.

### Fester Ring, Kurztest COM5

| Soll KiB | Ist HTTP / HTTPS KiB | DEFAULT frei / Min / Block HTTP | DEFAULT frei / Min / Block HTTPS |
|---:|---|---|---|
| 16 | 16 / 16 | 63476 / 47584 / 59380 | 27444 / 8052 / 8692 |
| 32 | 32 / 16 | 45772 / 26388 / 34804 | 20672 / 5100 / 9716 |
| 48 | 48 / 16 | 30048 / 11712 / 25588 | 27780 / 3608 / 14836 |
| 64 | nicht messbar / offen | Neustart | nicht ausgeführt |

Bei 32 und 48 KiB nach Wechsel HTTPS → direkt 135896 bzw. 136316
Byte intern frei, größte DEFAULT-Blöcke 40948 bzw. 31732 Byte. Beim
Vorversuch blieben direkt nach einem solchen Wechsel nur 120032 Byte
intern frei. Der Direktstart gibt jetzt den inaktiven Ring frei.
Plausibel sind unterschiedliche Heap-Aufteilungen nach den Wechseln.
Die Werte belegen weder ein Leck noch die Ursache des Neustarts.
Siehe [Gerätetest](TEST_REPORT.md) für die Antwortzeiten.

Im HTTPS-Dauerlauf lag das interne Heap-Minimum bis zum letzten
Fortschrittsbericht bei 61808 Byte, danach bei 58872 Byte. Die
Stackreserve blieb bis zum Messende bei 19308 Byte. Der größte interne
Block lag während der Wiedergabe bei 53236 Byte. Diese Werte erklären
den Abbruch nicht. Der Logger erfasste DEFAULT in diesem Lauf nicht
fortlaufend. Die Reserve ist kein Freigabebeleg für einen kleineren Stack.

### HTTPS-Wiederholung bis 31.12.2026, 00:43 Uhr

Über 60 Minuten Fortschritt, 73552–83840 Byte intern frei, Minimum
seit Boot am Ende 56048 Byte, größter interner Block konstant 53236.
Stackspitze 13476, Reserve 19292 Byte. Danach DEFAULT 29768 frei,
2292 Minimum und 11764 größter Block. Der DEFAULT-Tiefstwert ist ein
weiterer Grund, bei 16 KiB zu bleiben. Nur direkte USB-Messwerte,
kein Nachweis eines Dauerlecks.
