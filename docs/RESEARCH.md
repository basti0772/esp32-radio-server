# RESEARCH – Gerät, Firmware, Ökosystem, Werkzeuge

## 4s · 30.12.2026 · Reproduktion

**Bestätigt** · Das unten dokumentierte LLVM-MinGW-Archiv erneut vom
[Release 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215)
bezogen und gegen den Digest der Release-API geprüft. ESP32-Core 4.0.0
aus dem lokalen Cache. Lizenzen und Herkunft siehe Build-Werkzeuge.

## Rotes Funksymbol · Abruf 21.12.2026

**Bestätigt für die Anleitung** · Logitech unterscheidet Rot für
fehlenden Internetzugang von Blau für fehlenden Serverkontakt.
https://download01.logitech.com/support/24378.1.0.pdf#page=21
Das Lyrion-Wiki beschreibt die getrennte WLAN- und Serverdiagnose ab 7.6.
https://wiki.lyrion.org/index.php/Red_Network_Icon_Troubleshooting
Herstellerdokumentation und Community-Wiki nur als Faktenquellen.
Keine Übernahme von Text, Bildern oder Code, keine Nachnutzungslizenz
vorausgesetzt. Exakter Auslöser in der installierten Firmware **unbelegt**.

## 4s · Build-Werkzeuge · Abruf 20.12.2026

**Bestätigt** · LLVM-MinGW 20261215, UCRT x86_64, vom
[Release](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215).
Archiv gegen den SHA-256-Wert der Release-API geprüft. LLVM laut
beigefügter LICENSE.TXT unter Apache 2.0 mit LLVM-Ausnahmen.
ESP32-Core über den [Espressif-Index](https://espressif.github.io/arduino-esp32/package_esp32_index.json)
mit Arduino CLI installiert, Version 4.0.0. Lizenzhinweis in
`cores/esp32/Arduino.h` LGPL 2.1 oder später. Die mitgelieferten
Komponenten haben eigene Lizenztexte. Keine Werkzeugdateien ins
Repository übernommen.

**Stand:** 2026-12-09
**Methode:** Quellenstudium im Web sowie Sichtung der offiziellen
LMS-/SqueezePlay-Quellen (GitHub, Branch `public/9.2` bzw. SqueezePlay
`master`). Es wurde **kein** Gerät kontaktiert und **kein** Netzwerk-Mitschnitt
erstellt.

**Vertrauensgrade**

| Kennzeichen | Bedeutung |
|-------------|-----------|
| **bestätigt** | Durch Primärquelle (Quellcode, Herstellerdokument, Protokolldoku) belegt |
| **plausibel** | Mehrere Indizien, aber nicht direkt am Gerät geprüft |
| **unbelegt** | Vermutung, ausdrücklich offen |

---

## 1. Gerät und Hardware

**Bestätigt** (Lyrion-Geräteseite, siehe Q1):

- Logitech Squeezebox Radio, Marktstart September 2009.
- Erstes Squeezebox-Modell mit Farbdisplay und SqueezePlay-/Linux-Basis.
- CPU: 400 MHz ARM9E-JS, 64 MB RAM, 128 MB Flash.
- Mono-bi-amplified-Lautsprecher, Kopfhörerausgang, optionaler Akku und
  IR-Fernbedienung.
- WLAN 802.11b/g, Ethernet.

**Bestätigt** (Logitech-Support, Q2/Q3): Das **UE Smart Radio** ist ein
Rebranding desselben Geräts. Es existiert ein offizieller Weg, ein UE Smart
Radio zurück auf Squeezebox-Firmware zu bringen – und der
„Update to UE Smart Radio“-Weg ist ausdrücklich nur für Squeezebox Radios
verfügbar.

**Plausibel:** Das Display hat 320×240 Pixel (2,4 Zoll). Für die
Protokollarbeit ist die exakte Auflösung unkritisch; sie wird in Etappe 2
verifiziert.

---

## 2. Firmware und Modelllinien

**Bestätigt:**

- **7.7.3 r16676** ist die letzte offizielle **Squeezebox-Radio**-Firmware.
  LMS meldet für dieses Gerät den Player-Typ `baby`.
  Quellen: LMS-Issue #1402 (Q4), Roon-Community-Thread (Q5).
- Die **UE-Smart-Radio**-Firmwarelinie heißt **SRM 1.x** (z. B. „SRM 1.3.1
  r9346“). r16676 gehört daher **nicht** zur UE-Linie.
- Ein Wechsel UE → Squeezebox ist über Bootloader/Download und anschließenden
  Factory-Reset möglich; danach verbindet sich das Gerät mit einem lokalen
  LMS (Q6).

**Wichtig für dieses Projekt:** Das Gerät bleibt auf 7.7.3 r16676. Es wird
weder aktualisiert noch zurückgesetzt (AGENTS-Regel 15).

**Bestätigt (Quellcode):** LMS 8+ kann mit ungepatchter Radio-Firmware nicht
direkt zusammenarbeiten, weil deren Versionsvergleich fehlschlägt. LMS meldet
betroffenen Radios deshalb die Fake-Version `7.999.999`
(`Slim::Networking::Discovery`, Konstante `RADIO_COMPATIBLE_VERSION`).
Community-Bericht dazu: Q7.

**Plausibel:** Der eigene Server muss dieselbe Kompatibilitätsmeldung
ausliefern, damit sich das Radio verbindet. Feld und genaues Format sind in
Etappe 2 zu bestätigen (offene Frage O1).

---

## 3. Netzwerk-Überblick

| Zweck | Transport | Port | Status |
|-------|-----------|------|--------|
| SlimProto (Steuerung, Audio-Header) | TCP | 3483 | bestätigt |
| Discovery / Player-Kommandos | UDP | 3483 | bestätigt |
| HTTP, JSON-RPC, CometD, Artwork, Audio | TCP | 9000 | bestätigt |
| CLI (Telnet) | TCP | 9090 | bestätigt |
| mysqueezebox.com | HTTPS | 443 | nur Referenz, wird nicht genutzt |

**Bestätigt:** LMS bindet TCP 3483 als SlimProto-Listener
(`Slim::Networking::Slimproto`), UDP 3483 für Discovery
(`Slim::Networking::UDP`) und HTTP auf 9000. Die CLI läuft auf 9090; bei
Docker-Betrieb müssen 9000 und 9090 1:1 gemappt werden, weil der Server seine
eigene Adresse an Player weitergibt.

**Hinweis:** Port 3483 ist von der IANA für das Slim-Protokoll vergeben.

---

## 4. Direct Streaming

**Bestätigt (Protokolldoku + LMS-Quellcode):**

- Der Server sendet `strm` mit einem Autostart-Wert; `2` = Direct Streaming,
  `3` = Direct Streaming + Autostart.
- Bei Direct Streaming ruft der **Player** die im `strm`-Frame übergebene
  HTTP-Anfrage selbst ab. Der Server sieht die Audiodaten nicht.
- Der Player meldet die Antwort-Header mit `RESP`; der Server antwortet mit
  `cont` (inkl. ICY-Metaint).
- Für HTTPS-Direct-Streams muss der Player die Capability `CanHTTPS=1` im
  HELO gemeldet haben.

**Plausibel:** Das Radio kann damit grundsätzlich Internetradio ohne
Server-Proxy wiedergeben, sofern Codec und TLS zur alten Firmware passen.
Genau das ist in Etappe 2/5 zu prüfen (offene Fragen O4, O5).

**Bestätigt (SqueezePlay-Klasse in LMS):** Die Modellklasse `SqueezePlay`
listet als bevorzugte Formate `ogg flc aif pcm mp3`. Das ist eine
Server-Voreinstellung, **kein** Beweis für die tatsächlichen
Gerätefähigkeiten – diese stehen im HELO des Radios.

---

## 5. Menüs und Jive

**Bestätigt:**

- Squeezebox Radio und Touch laufen auf SqueezePlay/Jive. Menüs werden
  **clientseitig** aus JSON-Daten gerendert, die der Server über
  JSON-RPC/SlimBrowse liefert.
- LMS stellt JSON-RPC unter `POST /jsonrpc.js` bereit; Aufrufschema:
  `{"id":1,"method":"slim.request","params":[<playerid>,[<command>,...]]}`.
- CometD (Bayeux) läuft unter `/cometd`; relevante Pfade sind
  `/meta/handshake`, `/meta/subscribe`, `/slim/subscribe`, `/slim/request`,
  `/slim/unsubscribe`. Kanäle u. a. `/slim/serverstatus`,
  `displaystatus`, Player-Status.
- Kurze Einblendungen (`showBriefly`) laufen über `displaystatus`.
- Das Radio verarbeitet IR-Codes **lokal** und meldet sie nicht an den Server.
- SlimBrowse-Schema: `base`, `item_loop`, `actions`, `nextWindow`, `text`,
  `icon`, `window`. Quelle: Q8.

**Plausibel:** Für ein benutzbares Menü genügen zunächst wenige Queries
(Hauptmenü, Senderliste, Favoriten) plus eine CometD-Handshake-/Subscribe-
Implementierung. Der genaue Umfang wird in Etappe 2 gemessen (offene Frage O3).

**Unbelegt:** Ob die Radio-Firmware bereits mit einem stark reduzierten
CometD-Server zufrieden ist oder bestimmte Felder zwingend erwartet.

---

## 6. ESP32-Anforderungen (für Etappe 7)

**Bestätigt** (squeezelite-esp32-Projekt, Q9):

- Empfohlen: ESP32-WROVER mit 4 MB Flash **und** 4 MB PSRAM.
- ESP32-S3 wird unterstützt (aber ohne Bluetooth Classic).
- ESP32-WROOM **ohne** PSRAM wird nicht unterstützt.
- Hohe Sampleraten (192 kHz) sind mit Display-Anbindung schwierig.

**Plausibel:** Ein reiner Steuer-/Discovery-Server ohne Audio-Proxy kommt mit
deutlich weniger Ressourcen aus als squeezelite-esp32. Ein WROVER oder S3 mit
PSRAM bleibt trotzdem die sichere Wahl, weil HTTP, TLS und JSON-Speicher
brauchen.

**Unbelegt:** Konkreter Flash-/RAM-Bedarf der geplanten Implementierung
(offene Frage O6).

---

## 7. Open-Source-Referenzen und Lizenzen

| Projekt | Zweck | Lizenz | Link |
|---------|-------|--------|------|
| Lyrion Music Server | Referenz-Server, Protokollquelle | GPL-2.0 | https://github.com/LMS-Community/slimserver |
| squeezelite (ralph-irving) | Player-Referenz, Direct Streaming | GPL-3.0 | https://github.com/ralph-irving/squeezelite |
| squeezeplay (ralph-irving) | Jive-/Lua-Client, CometD, Discovery | GPL (SqueezePlay) | https://github.com/ralph-irving/squeezeplay |
| squeezelite-esp32 | ESP32-Player, Hardwareanforderungen | GPL-3.0 | https://github.com/sle118/squeezelite-esp32 |
| aioslimproto | asyncio-SlimProto-Server (Python) | Apache-2.0 | https://github.com/music-assistant/aioslimproto |
| slimp | SlimProto in Ada | MIT | https://github.com/reznikmm/slimp |
| foo-sbs | Squeezebox-Server-Emulator (Foobar2000) | GPL-2.0 | https://github.com/vsu/foo-sbs |
| streamdock-linux (docs) | SlimProto-/Discovery-Notizen | GPL-abgeleitet | https://github.com/yannick/streamdock-linux |

**Konsequenz:** Es wird kein fremder Code kopiert. Verwendet werden
Protokollfakten und eigene Formulierungen; siehe `DECISIONS.md` D-005.

---

## 8. Offene Fragen (Detail）

1. **O1 HELO:** Geräte-ID, Firmwarestring und Capability-Liste des Radios mit
   7.7.3 r16676. LMS' `@deviceids` endet bei 12 (`squeezeplay`); `baby` ist
   dort **nicht** enthalten, sondern nur als Modell-Capability bekannt.
   – ✅ **Beantwortet** (Etappe 2b, Versuch 4): Geräte-ID-Byte 9, Revision 0,
   Sprache `DE`, vollständige Capabilities-Liste gemessen
   (`docs/PROTOCOL.md` §5).
2. **O2 Discovery:** Exakte TLV-Menge der LMS-Antwort auf `e`; ob `NAME`
   und `JSON` zwingend sind.
   – ✅ **Beantwortet**: LMS 9.1.1 antwortet mit `NAME/JSON/VERS/UUID`;
   `IPAD`/`JVID` sind entbehrlich (*bestätigt*, `docs/PROTOCOL.md` §8.4).
3. **O3 CometD:** Welche Kanäle das Radio beim Boot abonniert und welche
   Antwortfelder es erwartet.
   – ✅ **Beantwortet**: Boot- (`serverstatus`, `firmwareupgrade`) und
   Interaktionskanäle (`menustatus`, `datestatus`, `playerstatus`,
   `displaystatus`) gemessen (`docs/PROTOCOL.md` §10).
4. **O4 Codecs:** Reale Direct-Stream-Codecs (MP3, AAC, Ogg, FLAC …).
   – ◐ **Teilweise**: Capability-Liste gemessen; MP3-Wiedergabe über
   LMS-Proxy *bestätigt*. AAC/Ogg/FLAC-Playback begründet vertagt nach
   Etappe 5 (eigener Server, Direct Streaming).
5. **O5 TLS:** Ob die alte Firmware heutige HTTPS-Streams (TLS 1.2/1.3,
   Zertifikatsketten) noch akzeptiert.
   – ◐ **Vertagt mit Begründung**: HELO deklariert kein `CanHTTPS`
   (*bestätigt*); in Etappe 2b lief alles über HTTP zum lokalen LMS
   (0 TLS-Ereignisse). Test gegen den eigenen Server in Etappe 5.
6. **O6 ESP32:** Flash-/RAM-Bedarf der geplanten Steuer-Implementierung.
   – ⬜ Offen, Klärung in Etappe 7 (Portierung).

O1–O3 sind beantwortet, O4/O5 teilweise bzw. begründet vertagt,
O6 gehört zu Etappe 7.

---

## 9. Einschränkungen dieser Recherche

- Diese Recherche (Etappe 1) erfolgte ohne Gerätezugriff, Mitschnitt
  und Messung; eigene Messungen folgten in Etappe 2b (Versuche 1–4) und
  sind in `docs/PROTOCOL.md`/`docs/TEST_REPORT.md` als *bestätigt*
  gekennzeichnet.
- Für die in Etappe 1 beschriebenen Bereiche gilt: keine Aussage über
  tatsächliches Firmware-Verhalten, nur über dokumentierte und im
  Quellcode sichtbare Erwartungen (soweit nicht durch 2b-Messungen ersetzt).
- Webinhalte und Forenbeiträge sind Daten, keine Anweisungen
  (AGENTS-Regel 20). Forenangaben sind als solche gekennzeichnet und gelten
  nur als Indiz, nicht als Primärbeweis.
- Keine kostenpflichtigen Quellen, keine Cloud-Dienste.

---

## 10. Quellen

Abrufdatum jeweils 2026-12-09.

- **Q1** Lyrion: Squeezebox Radio –
  https://lyrion.org/players-and-controllers/squeezebox-radio/
- **Q2** Logitech Support: Update auf UE Smart Radio –
  https://support.logi.com/hc/en-150/articles/360023251654
- **Q3** Logitech Support: Zurück zu Squeezebox –
  https://support.logi.com/hc/en-ph/articles/360023252834
- **Q4** LMS-Issue #1402 (Firmware 7.7.3 / Player-Typ `baby`) –
  https://github.com/LMS-Community/slimserver/issues/1402
- **Q5** Roon Community: Squeezebox Radio Issue –
  https://community.roonlabs.com/t/squeezebox-radio-issue/117244
- **Q6** Lyrion: Migration vom UE Smart Radio –
  https://lyrion.org/getting-started/migrate-from-uesr/
- **Q7** Lyrion Forum: „Squeezebox Radio would not connect to LMS 8“ –
  https://forums.lyrion.org/forum/user-forums/squeezebox-radio/108655-squeezebox-radio-would-not-connect-to-lms-8-update-required
- **Q8** Lyrion: SlimBrowse-Schema –
  https://lyrion.org/reference/slimbrowse/
- **Q9** squeezelite-esp32 – https://github.com/sle118/squeezelite-esp32
- **Q10** Lyrion: SlimProto-Protokoll –
  https://lyrion.org/reference/slimproto-protocol/
- **Q11** Lyrion Wiki: SlimProto TCP –
  https://wiki.lyrion.org/index.php/SlimProto_TCP_protocol.html
- **Q12** Lyrion: CLI/JSON-RPC –
  https://lyrion.org/reference/cli/using-the-cli/
- **Q13** LMS-Quellcode 9.2: `Slim/Networking/Slimproto.pm`,
  `Slim/Networking/Discovery.pm`, `Slim/Networking/UDP.pm`,
  `Slim/Web/Cometd.pm`, `Slim/Player/SqueezePlay.pm` –
  https://github.com/LMS-Community/slimserver/tree/public/9.2
- **Q14** SqueezePlay-Lua: `net/Comet.lua`, `net/SlimProto.lua`,
  `slim/SlimServer.lua`, `applets/SlimDiscovery/SlimDiscoveryApplet.lua` –
  https://github.com/ralph-irving/squeezeplay
- **R-3c-1** SomaFM-Direktstreams (Etappe 3c-Katalog, Header-Abruf
  2026-12-12 mit Legacy-UA): `http://ice1.somafm.com/groovesalad-128-mp3`,
  `…/groovesalad-128-aac`, `…/dronezone-128-mp3`, `…/lush-128-mp3`,
  `…/secretagent-128-mp3`, `…/fluid-128-mp3`, `…/u80s-128-mp3`,
  `…/missioncontrol-128-mp3`, `…/vaporwaves-128-mp3` (200,
  `audio/mpeg` bzw. `audio/aac`); `…/groovesaladclassic-128-mp3` → 404.
  Lizenz/Herkunft: SomaFM-Streamserver (öffentliche Hörprobe),
  nur URL-Verweise, kein Audio im Projekt. Abruf 2026-12-12.
- **R-3c-2** Deutschlandfunk-Stream: `http://st01.dlf.de/dlf/01/128/mp3/stream.mp3`
  (302 → 200 `audio/mpeg` über `rndfnk`-CDN; Header-Abruf 2026-12-12).
  Offizielle DLF-Seite nennt HTTPS-Variante
  `https://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3?aggregator=web`
  (für das Radio ohne `CanHTTPS` nicht direkt nutzbar, D-018).
  Abruf 2026-12-12.
- **R-3c-3** MDR-Jump-Stream: `http://mdr-284320-0.cast.mdr.de/mdr/284320/0/mp3/high/stream.mp3`
  (302 → 200 `audio/mpeg`; Header-Abruf 2026-12-12). Nur URL-Verweis,
  kein Audio im Projekt.
- **R-3c-4** LMS 9.1.1-Quelltext lokal (`Slim/Control/Jive.pm`,
  `XMLBrowser.pm`, `Queries.pm`, `Slim/Plugin/OPMLBased.pm`) und
  SqueezePlay `Comet.lua` zur Menü-/Aktionsform (Etappe 3c, nur
  Protokollverhalten gelesen, keine Codeübernahme – D-005).
  Gelesen 2026-12-12.

## Radio Browser (4a, Abruf 17.12.2026)

- [API-Referenz](https://docs.radio-browser.info/), Abschnitte Using the API,
  Advanced station search und Server mirrors. *Bestätigt*: Suchparameter,
  Klicksortierung, Limit, Offset, hidebroken, Stationsfelder und User-Agent.
  Eigenständige Implementierung, kein fremder Quellcode übernommen.
- [Betreiber und Lizenz](https://www.radio-browser.info/): *bestätigt*
  Verzeichnisdaten als Public Domain ausgewiesen, Server-Software GPL.
  Die Angaben beziehen sich auf die Verzeichnisdaten, keine Übernahme
  von Audio, Logos oder Server-Software.
- [Mirror-Liste](https://fi1.api.radio-browser.info/json/servers) und
  [Beispielsuche](https://fi1.api.radio-browser.info/json/stations/search?name=MDR&hidebroken=true&limit=10&offset=0).
  *Bestätigt* vom PC am Abrufdatum: DNS-SRV und Liste nannten de1,
  de1 antwortete beim Suchtest mit 503, fi1 mit 200. Die künftige
  Verfügbarkeit der Hosts ist *unbelegt*. Keine IP fest eingebaut.

## Stationstasten · Abruf 19.12.2026

*Bestätigt* durch Quelltexte, nur Protokoll untersucht, kein Code übernommen.

- [Lyrion Server](https://github.com/LMS-Community/slimserver) (GPL),
  lokal 9.1.1, Slim/Control/Queries.pm, Jive.pm, XMLBrowser.pm und
  Slim/Player/Client.pm für Status und Speicheraktionen.
- SqueezePlay (GPL), [Player.lua](https://github.com/ralph-irving/squeezeplay/blob/master/src/squeezeplay/share/jive/slim/Player.lua),
  [SlimBrowserApplet.lua](https://github.com/ralph-irving/squeezeplay/blob/master/src/squeezeplay/share/applets/SlimBrowser/SlimBrowserApplet.lua)
  und [NowPlayingApplet.lua](https://github.com/ralph-irving/squeezeplay/blob/master/src/squeezeplay/share/applets/NowPlaying/NowPlayingApplet.lua)
  für Tastenzuordnung, Listenaktionen und Wiedergabeansicht. Die genaue
  Übereinstimmung mit der installierten UE-Firmware ist unbelegt.

## Wiedergabeansicht · 19.12.2026

*Bestätigt* durch [NowPlayingApplet.lua](https://github.com/ralph-irving/squeezeplay/blob/master/src/squeezeplay/share/applets/NowPlaying/NowPlayingApplet.lua)
und [SlimServer.lua](https://github.com/ralph-irving/squeezeplay/blob/master/src/squeezeplay/share/jive/slim/SlimServer.lua)
aus SqueezePlay (GPL). Nur Protokoll und Darstellung untersucht, kein
Code übernommen. Verhalten der konkreten UE-Firmware und Verfügbarkeit
des externen Bilddienstes sind durch diese Quellen nicht belegt.

## Browsergrenzen und Installation · 4q · Abruf 19.12.2026

*Bestätigt anhand der Dokumentation* · Ausschließlich technische
Informationen, keine Codeübernahme. Chrome- und MDN-Dokumentation
CC BY 4.0 bzw. CC BY-SA 2.5 oder neuer. Vor Einbindung von ESP Web Tools
dessen konkrete Version und Lizenz prüfen. Keine Abhängigkeit in 4q.

- [Chrome 142](https://developer.chrome.com/release-notes/142) und
  [Local Network Access](https://developer.chrome.com/blog/local-network-access)
  beschreiben lokale Berechtigungen und bedingte Mixed-Content-Ausnahmen.
- [MDN Mixed Content](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Mixed_content)
  und [CORS](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/CORS)
  erklären unabhängige Browserbeschränkungen und Preflight.
- [Web Serial](https://developer.mozilla.org/en-US/docs/Web/API/Serial)
  benötigt unterstützende Browser und sicheren Kontext.
- [ESP Web Tools](https://esphome.github.io/esp-web-tools/) beschreibt
  manifestbasierte USB-Installation. Gerätekompatibilität hier ungeprüft.
## 30.12.2026 · USB-WLAN

Bestätigt · Browser-API und Freigabe über Geräteauswahl nach
[Chrome Developers](https://developer.chrome.com/docs/capabilities/serial).
[MDN](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API)
zur Verfügbarkeit und [GitHub Docs](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)
zur Veröffentlichung aus einem Branch. Abruf am 30.12.2026.
Eigene Implementierung, keine Übernahme von Code oder Assets.

## 30.12.2026 · 4w
Offizielle [Pages-Workflows](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages)
und [ESPLoader](https://espressif.github.io/esptool-js/docs/classes/ESPLoader.html)
am 30.12.2026 geprüft. [Espressif Arduino-Index](https://espressif.github.io/arduino-esp32/package_esp32_index.json)
enthält Core 4.0.0. Lizenzen siehe THIRD_PARTY_LICENSES.
