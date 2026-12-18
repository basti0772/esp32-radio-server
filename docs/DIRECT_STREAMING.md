# DIRECT_STREAMING – Nachweis und Spezifikation

**Stand:** 2026-12-10  
**Anlass:** Zwischenetappe nach Etappe 2b, vor Etappe 3.  
**Ziel:** Belegen, ob das Squeezebox Radio Internetradio direkt vom
Streamingserver empfangen kann, ohne dass LMS die Audiodaten weiterleitet
(Proxy), und daraus eine umsetzbare Spezifikation für den späteren
ESP32-Ersatzserver ableiten.

**Vertrauensgrade:** *bestätigt* = im Mitschnitt beobachtet oder in der
lokalen LMS-Quelle eindeutig belegt; *plausibel* = aus Quelle/Messung
abgeleitet, aber nicht direkt getestet; *unbelegt* = offen.

**Datenschutz:** Alle Adressen in diesem Dokument sind Pseudonyme.
`<Radio-IP>` und `<Radio-MAC>` bezeichnen das Radio im ICS-Subnetz
`198.51.100.0/24`; die konkreten Werte bleiben lokal in `captures/` und
werden nicht versioniert. `<LMS-IP>` ist der ICS-Host
(`198.51.100.1`, bereits in `STATUS.md` dokumentiert). `<ext-001>` ist die
per DNS aufgelöste IPv4-Adresse des Test-Streamingservers.

---

## 1. Kurzantwort

✅ **Direktes Streaming ist *bestätigt* möglich – für HTTP-MP3 und
HTTP-AAC.** In Versuch 5 (2026-12-09/10) baute das Radio nach einem
`strm s` mit Autostart **`3`** selbst eine TCP-Verbindung zum externen
Stationserver (`<ext-001>:80`) auf, sendete dort die vom LMS vorgebene
HTTP-Anfrage, meldete die Antwortkopfzeilen per `RESP` an LMS zurück und
spielte hörbar, nachdem LMS mit `cont` (ICY-Metaint 45000) fortgesetzt
hatte. Die Audiodaten kamen in beiden HTTP-Fällen vom Stationserver, nicht
vom LMS.

**HTTPS-MP3 lief dagegen über den LMS-Proxy** (*bestätigt*): LMS wählte
Autostart **`1`** mit `GET /stream.mp3`, das Radio holte den Stream beim
LMS ab (802.679 Byte TCP-Nutzlast LMS→Radio in der Segmentzählung), es gab
**kein** TLS zum Radio und keine Verbindung des Radios zu Port 443. Grund
(*bestätigt*): Die HELO-Capabilities des Radios deklarieren **kein**
`CanHTTPS`; LMS darf HTTPS-Adressen für diesen Player deshalb nicht direkt
vergeben.

Für den ESP32 folgt daraus die zentrale Empfehlung: **HTTP-Direktstreams
als reine Steuerung implementieren** (Discovery auflösen, `strm s`/`cont`
senden, `RESP`/`STAT` auswerten). Der ESP32 muss dafür **keine Audiodaten
empfangen, puffern oder weiterleiten**. HTTPS-Streams sind auf diesem
Radio ohne `CanHTTPS` nicht als Direktstream zu versprechen; ein
ESP32-Proxy für HTTPS wäre ein separates, RAM-hungriges Projekt und wird
nicht empfohlen (Details §7).

---

## 2. Methode und vorhandene Mitschnitte

Nur das vorgesehene ICS-Testnetz und die vorhandenen Werkzeuge wurden
genutzt (`tools/capture.py`, `tools/analyze_pcap.py --redact`, lokale
Inspektionsskripte in `captures/`). Keine Firmwareänderung am Radio, keine
Scans, keine Firewall-/Routeränderung. Rohmitschnitte bleiben lokal und
nicht versioniert.

| Versuch | Fenster (UTC) | Pakete | Befund für Audio/Direct Streaming |
|---------|---------------|--------|-----------------------------------|
| 1 | 2026-12-09 22:21:33Z, 300 s | 119 | Nur PC-Eigenverkehr; kein Radioverkehr, kein Audio. |
| 2 | 2026-12-09 22:44:08Z, 300 s | 469 | Radio-Boot ohne LMS: DHCP/DNS/Discovery; kein TCP, kein Audio. |
| 3 | 2026-12-09 22:59:53Z, 300 s | 587 | LMS-Discovery-Antwort + CometD-Bootfolge; kein SlimProto, kein HELO, kein Audio. |
| 4 | 2026-12-09 23:12:49Z, 600 s | 9.412 | Interaktiv: HELO/SETD/STAT, Menü, **MP3 über LMS-Proxy** (`strm s` Autostart `1`, 4.447.280 Byte LMS→Radio auf der Streamverbindung); kein `cont`, kein TLS, kein Direktstream. |
| 5 | 2026-12-09 23:54:46Z, 300 s | 4.462 | **Gezielter Test dieser Zwischenetappe** (s. §3): HTTP-MP3 direkt, HTTP-AAC direkt, HTTPS-MP3 via Proxy; alle drei vom Nutzer hörbar bestätigt. |

Details zu den Versuchen 1–4: `docs/TEST_REPORT.md` §8. Details zum
Play‑back‑Ablauf: `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`. Streamliste:
`docs/TESTED_RADIO_STATIONS.md`.

### Geräte- und Netzlogik (lokal ermittelt, hier pseudonym)

- **LMS:** `<LMS-IP>` = `198.51.100.1` (ICS-Host, dieser PC), Dienste
  TCP/UDP 3483, TCP 9000/9090. LMS 9.1.1, Dienst `squeezesvc` *bestätigt*.
- **Radio:** `<Radio-IP>` im Subnetz `198.51.100.0/24` per ICS-DHCP;
  `<Radio-MAC>` ist die in HELO gemeldete MAC und identisch zur
  Ethernetquelle. Die MAC-Übereinstimmung HELO↔Ethernet wurde in Versuch 4
  verifiziert (*bestätigt*, `docs/PROTOCOL.md` §5). DHCP-Hostname
  `SqueezeboxRadio` (*bestätigt* in Versuch 2).
- ICS leitet den Verkehr des Radios per NAT über den WLAN-Uplink – auch
  Direktstreams zum Internet durchlaufen den PC auf IP-Ebene, werden aber
  **nicht** vom LMS-Prozess angefasst.

---

## 3. Versuch 5 – kontrollierte Tests (2026-12-09/10)

**Setup:** Aufnahme ab 2026-12-09T23:54:46Z (300 s, Adapter Ethernet,
kein Filter) → `captures/radio_20261210_005444.pcapng` (3.319.928 Byte,
4.462 Pakete, 23:54:46.539–23:59:45.097 UTC), redigierte Auswertung mit
`analyze_pcap.py --redact` (4462 Pakete, 9 TCP-Verbindungen, 16
HTTP-Ereignisse, 0 TLS-Ereignisse) plus lokaler Frame-/Stream-Inspektion
(nur Pseudonyme). Vor dem ersten Test spielte noch eine übergebliebene
LMS-Proxy-Wiedergabe (LMS→Radio 326.784 Byte bis 23:55:06.659Z); sie wurde
durch den ersten Testbefehl ersetzt und ist kein Testergebnis.

**Ablauf:** Nach ausdrücklicher Bestätigung des Nutzers („Bereit“) wurden
über die LMS-CLI (TCP 9090, lokal) nacheinander drei URLs als Playlist auf
das bereits verbundene Radio gespielt, je ca. 35 s:

| # | Start (UTC) | Stream | Ergebnis | Hörbar (Nutzer) |
|---|-------------|--------|----------|-----------------|
| 1 | 23:55:06Z | `http://ice1.somafm.com/groovesalad-128-mp3` | **Direkt** zu `<ext-001>:80`, Autostart `3`, `RESP` + `cont` | ✅ |
| 2 | 23:55:42Z | `http://ice1.somafm.com/groovesalad-128-aac` | **Direkt** zu `<ext-001>:80`, Autostart `3`, `RESP` + `cont` | ✅ |
| 3 | 23:56:17Z | `https://ice1.somafm.com/groovesalad-128-mp3` | **Proxy** über LMS (`/stream.mp3`), Autostart `1`, kein `cont`, kein TLS | ✅ |

Alle drei URLs wurden vorher per HTTP-Range-GET mit LMS-User-Agent
geprüft (206 Partial Content; `Content-Type` `audio/mpeg` bzw.
`audio/aac`, `icy-metaint: 45000`). Die gleiche Stationsfamilie
(Groove Salad) isoliert den Codec-/Scheme-Unterschied.

### 3.1 HTTP-MP3 direkt (*bestätigt*)

- `23:55:07.658Z` Server→Radio `strm s`, Autostart **`3`**, Format **`m`**
  (MP3), `server_port=80`, `server_ip=<ext-001>` (Auflösung
  `ice1.somafm.com` durch LMS; im Ethernet-Mitschnitt **keine**
  SomaFM-DNS-Abfrage des Radios), Puffer-Schwelle **48** (KiB),
  Output-Schwelle `1`, Flags `0x00`, Transition Periode `10`/Typ `'0'`.
- Request im `strm`-Frame (vom Radio wörtlich an `<ext-001>:80` gesendet,
  300 Byte):
  `GET /groovesalad-128-mp3 HTTP/1.0`, `Cache-Control: no-cache`,
  `Connection: close`, `Accept: */*`, `Host: ice1.somafm.com`,
  `Range: bytes=0-`, `User-Agent: iTunes/4.7.1 (…Windows 11…) Lyrion Music Server/9.1.1/…`,
  `Icy-MetaData: 1`.
- Radio→Station: `23:55:08.340Z` GET; Station→Radio ab `23:55:08.614Z`
  `HTTP/1.0 200 OK`, `Content-Type: audio/mpeg`, `icy-br: 128`,
  `icy-metaint: 45000`.
- `23:55:08.765Z` Radio→Server `RESP` (729 Byte, u. a. `200 OK`,
  `audio/mpeg`, `icy-metaint: 45000`); `23:55:08.772Z` Server→Radio
  **`cont`**, Payload `0000afc8000000` (Metaint 45000, Loop 0, GUIDs 0).
- `23:55:10.408Z` Radio→Server `META` (112 Byte,
  `StreamTitle='Oine & Thomas Lemmer - About You';…`).
- Datenmenge: Station→Radio **803.520 Byte** TCP-Nutzlast (Segmentzählung,
  559 Payload-Pakete, 23:55:08.340–23:55:42.403Z), Radio→Station 300 Byte.
  **Vom LMS kam in diesem Test kein Audio.**
- STAT im Fenster: `STMt` (Keepalive), `STMc`, `STMs`, `STMf`, `audg`
  sowie 2× STAT-Ereignis `cont` (Semantik ◐ s. Playback-Spezifikation).

### 3.2 HTTP-AAC direkt (*bestätigt*)

- `23:55:42.716Z` `strm s`, Autostart **`3`**, Format **`a`** (AAC),
  `pcm_sample_size='2'` (0x32 = ADTS), übrige PCM-Felder `'?'` (0x3f),
  Schwelle **20**, Output-Schwelle `0`, sonst wie MP3; Ziel erneut
  `<ext-001>:80`, Request `GET /groovesalad-128-aac HTTP/1.0` mit
  denselben Headern (300 Byte).
- `23:55:43.845Z` `RESP` (675 Byte, `200 OK`, `Content-Type: audio/aac`,
  `icy-br: 128`, `icy-metaint: 45000`); `23:55:43.850Z` `cont`
  (identisches Payload `0000afc8000000`); `23:55:45.592Z` `META`
  (112 Byte, gleicher Titel wie bei MP3).
- Datenmenge: Station→Radio **804.960 Byte** (560 Payload-Pakete).
  **AAC-Direktwiedergabe ist damit einschließlich ADTS-Container
  *bestätigt*.**

### 3.3 HTTPS-MP3 über LMS-Proxy (*bestätigt*)

- `23:56:19.154Z` `strm s`, Autostart **`1`**, Format `m`, Schwelle 48,
  `server_port=9000`, `server_ip=0.0.0.0` (= Steuerungsserver verwenden),
  Request `GET /stream.mp3?player=<MAC> HTTP/1.0`.
- Radio→LMS `23:56:19.187Z` GET; LMS→Radio ab `23:56:19.209Z`
  `HTTP/1.1 200 OK`, `Content-Type: audio/mpeg` (Server-Kopf).
  `23:56:19.267Z` `RESP` (480 Byte, LMS-Kopf). **Kein `cont`** – die
  Wiedergabe startete ohne (wie schon in Versuch 4).
- Datenmenge: LMS→Radio **802.679 Byte** (Segmentzählung; reassembled
  795.438 Byte), Radio→LMS 53 Byte. Keine TCP-443-Verbindung, **0
  TLS-Ereignisse** im offiziellen Bericht. LMS holte den HTTPS-Stream über
  den WLAN-Uplink (nicht Teil des Ethernet-Mitschnitts) und lieferte ihn
  per HTTP an das Radio aus.

---

## 4. Warum LMS direkt oder Proxy wählt (lokale Quelle, LMS 9.1.1)

✅ Quelle: lokale LMS-Installation (`C:\Program Files\Lyrion\server`,
GPL v2), Funktionen s. u. Die beobachteten Frames in Versuch 5/4 decken
sich exakt mit dieser Logik.

1. **Song-Ebene** (`Slim/Player/Song.pm`, `open`): Direkt wird nur
   vorbereitet, wenn kein Transcoding nötig ist
   (`transcoder->{command} eq '-'`), `client->canDirectStream(url, song)`
   einen Ziel-URL liefert **und** (`!redir || client->canHTTPS`) gilt.
   Bei Redirect auf HTTPS ohne `CanHTTPS` fällt LMS auf Proxy zurück
   (*bestätigt* aus Quelle).
2. **HTTP-Handler** (`Slim/Player/Protocols/HTTP.pm`):
   `canDirectStream` liefert `0` bei aktiviertem Enhanced/Persistent HTTP
   (`useEnhancedHTTP`), bei synchronisiertem Player oder wenn die
   Player-Preference `mp3StreamingMethod == 1` („proxied“) gesetzt ist;
   sonst die URL selbst. `canDirectStreamSong` verlangt zusätzlich, dass
   kein Header-Strip/kein Prozessor nötig ist (sonst „Need to add header,
   cannot stream direct“).
3. **HTTPS-Handler** (`Slim/Player/Protocols/HTTPS.pm`):
   `canDirectStream[Song]` prüft `client->canHTTPS || url =~ /^http:/`.
   Ohne `CanHTTPS` ist ein HTTPS-Ziel also **nie** direkt; für direkte
   HTTPS-Streams setzt der Handler zusätzlich SlimProto-Flag `0x20`.
4. **`CanHTTPS` des Players** (`Slim/Player/SqueezePlay.pm`):
   `canHTTPS` gibt den aus den HELO-Capabilities gefüllten Wert
   `_canHTTPS` zurück. Unser Radio deklariert kein `CanHTTPS` (*bestätigt*,
   Versuch 4) → `canHTTPS` ist falsch → HTTPS immer Proxy.
5. **Frame-Erzeugung** (`Slim/Player/Squeezebox.pm`, `stream_s`):
   Im Direktzweig wird der Hostname per DNS in eine IPv4-Adresse
   aufgelöst, `server_ip/server_port` gesetzt, der Request-String vom
   Handler erzeugt (`HTTP::requestString`, s. Playback-Spezifikation) und
   `autostart += 2` ausgeführt (aus `1` wird `3`). Im Proxyzweig bleibt
   `server_ip=0`, Port = HTTP-Port des Servers, Request
   `GET /stream.mp3?player=<MAC> HTTP/1.0`, Autostart bleibt `1`
   (Ausnahme: Handler mit `handlesStreamHeaders`).
6. **Nach `RESP`** (`Slim/Player/Squeezebox2.pm`, `directHeaders`):
   Nur für Direktstreams parst LMS Status/Header (Titel, Bitrate,
   `icy-metaint`, `Location`, Content-Type/Länge). Bei `3xx` mit
   `Location` startet LMS den Stream neu gegen die Ziel-URL; bei Erfolg
   sendet es **`cont`** mit Metaint (und ggf. Loop/GUIDs). Bei Fehler
   (`>=400`) scheitert der Direktversuch (`failedDirectStream`), ohne
   `cont`.

Für Versuch 5 waren lokal wirksam: `authorize=0`, `httpport=9000`, kein
Webproxy gesetzt (*bestätigt* aus `server.prefs`); `mp3StreamingMethod`
und `useEnhancedHTTP` sind dort nicht gesetzt. Dass HTTP direkt lief,
belegt, dass die effektiven Werte Direkt erlauben (*bestätigt* durch die
Frames); die Default-Belegung in frischen LMS-Installationen ist
*plausibel* (0 = „direct“ lt. Settings-HTML), aber für den ESP32 ersetzt
die eigene Implementierung diese Prefs ohnehin.

**Wichtig für den ESP32:** Die Direkt-Entscheidung ist keine
Radio-Eigenschaft allein, sondern Serverpolitik. Der ESP32 muss sie selbst
treffen: HTTP + unterstütztes Format + auflösbarer Hostname ⇒ direkt;
HTTPS ⇒ (mit diesem Radio) kein Direktstream.

---

## 5. Direkt vs. Proxy im Vergleich

| Merkmal | Direkt (HTTP-MP3/AAC, Versuch 5) | Proxy über Steuerungsserver (Versuch 4/5) |
|---------|----------------------------------|-------------------------------------------|
| `strm s` Autostart | **`3`** (direct + autostart) | **`1`** (autostart, kein direct) |
| `server_ip` / `server_port` | Stations-IP / Stations-Port (`<ext-001>:80`) | `0.0.0.0` (Steuerungsserver) / `9000` |
| Request im Frame | Vollständiger Stations-Request (Pfad, Host, Range, UA, Icy) | `GET /stream.mp3?player=<MAC> HTTP/1.0` an den Server selbst |
| Wer verbindet zur Station? | **Radio** (TCP zu `<ext-001>`) | **Server** (hier: über WLAN-Uplink, im Ethernet-Mitschnitt unsichtbar) |
| Audioquelle am Radio | `<ext-001>:80` | `<LMS-IP>:9000` |
| Datenmenge Versuch 5 (≈35 s) | 803.520 B (MP3) / 804.960 B (AAC) Station→Radio | 802.679 B LMS→Radio (HTTPS-Test) |
| Datenmenge Versuch 4 (≈273 s) | — | 4.447.280 B LMS→Radio |
| `RESP` | Echter Stations-Kopf (Icecast, `icy-*`) | Kopf des Steuerungsservers (LMS) |
| `cont` | **Ja**, mit `icy-metaint` aus `RESP` | **Nein** beobachtet; Wiedergabe läuft ohne |
| ICY-Metadaten | Radio sendet `META` an den Server (Titel) | Keine `META` im Proxy-Fall beobachtet |
| TLS | Nur bei HTTPS-Direct (hier nicht genutzt) | Radio↔Server immer HTTP; Server↔Station ggf. HTTPS |
| Last für Ersatzserver | Nur Steuerung (Frames ≪ 1 KiB) | Audio-Durchsatz + Pufferung (bei 128 kbit/s ≈ 16 KiB/s, bei 320 kbit/s ≈ 40 KiB/s je Player) |

Die ähnliche Bytezahl in Versuch 5 ist kein Widerspruch: Das Radio puffert
in beiden Modi ungefähr gleich viel vor (Schwelle 48/20 KiB, danach läuft
der Decoder realtime-nachgefüllt). Entscheidend ist der **Pfad**: Direkt
fließen ~800 KiB je 35 s an Server/ESP32 und ESP32 vorbei; im Proxy müssen
sie durch den Server.

---

## 6. Was bewiesen ist – und was nicht

**Bestätigt:**

- Direktes HTTP-MP3-Streaming (Autostart `3`, externer Icecast, `RESP`+
  `cont`+`META`, hörbar).
- Direktes HTTP-AAC-Streaming im ADTS-Container
  (Formatbyte `a`, `pcm_sample_size='2'`, `RESP audio/aac`, hörbar).
- LMS-Proxy für HTTPS-MP3 und für den Versuch-4-Sender (Autostart `1`,
  kein `cont`, kein TLS zum Radio).
- Der Radio-Request zum Stationserver ist wörtlich der vom Server im
  `strm`-Frame vorgegebene String (inkl. LMS-Legacy-User-Agent,
  `Range: bytes=0-`, `Icy-MetaData: 1`).
- `cont`-Payloadform `u32BE metaint | u16BE loop | u8 guid_count`
  (gemessen `0000afc8000000` = 45000/0/0).

**Plausibel (aus Quelle abgeleitet, nicht eigenständig getestet):**

- Redirect-Behandlung: Bei `3xx`+`Location` startet der Server einen neuen
  Direktversuch zur Ziel-URL; HTTPS-Redirects ohne `CanHTTPS` führen zu
  Proxy/Fallback statt Direkt.
- URL-Zuserinfo erzeugt einen `Authorization: Basic`-Header im Request
  (`HTTP::requestString`).
- Der Stationserver reagiert auf den Legacy-User-Agent (SomaFM lieferte
  mit curl-Standard-UA bei Vorabprüfungen 403/404 für einzelne Endpunkte,
  mit LMS-UA durchgehend 206). Ob die UA für alle Stationen erforderlich
  ist, bleibt *unbelegt* – als ESP32-Default wird die LMS-Form verwendet.

**Unbelegt / nicht getestet:**

- HTTPS-**Direkt**stream (durch `CanHTTPS`-Fehlen kontraindiziert; ein
  erzwungener Versuch mit Flag `0x20`/Port 443 auf einem eigenen Server
  gehört in Etappe 5, nicht in diesen Nachweis).
- Ogg/FLAC/WMA-Playback (nur Capabilities bekannt).
- Fehlerfälle: 404/Timeout/DSCO-Gründe auf der Datenseite, Redirects,
  Stationen mit IPv6-only-Hostnamen, Auth-Streams.

---

## 7. Empfehlung für den NodeMCU ESP32-WROOM-32 (4 MB Flash, ohne PSRAM)

**Empfehlung: Control-Plane mit HTTP-Direct – kein Audio-Proxy, kein
TLS-Client im Basisumfang.**

1. **Stationen als HTTP-URLs (MP3/AAC) führen.** Beim Start: Hostname per
   DNS in **IPv4** auflösen (LMS tut genau das; das Radio hat in Versuch 5
   keine Stations-DNS-Abfrage gesendet), `strm q` (Stop des Vorherigen),
   dann `strm s` mit Autostart `3`, Formatbyte nach Codec, Ziel-IP/Port und
   exakt dem Request-String aus der Playback-Spezifikation. Auf `RESP`
   antworten: Status prüfen, `icy-metaint` übernehmen, **`cont`** senden.
   Kein einziger Audiostrom läuft über den ESP32; RAM-Bedarf sind wenige
   KiB (Frames, Request < 512 Byte, `RESP`-Kopf gedeckelt z. B. 4 KiB),
   Flash-Bedarf für Discovery/SlimProto/DNS/HTTP-Header-Parsing ist klein.
2. **HTTPS-Stationen nicht als direkt ausweisen.** Ohne `CanHTTPS` im HELO
   darf der ESP32 für `https://`-URLs kein `strm s` mit Autostart `2/3`,
   Port 443 und Flag `0x20` senden (Verhalten des Radios dann *unbelegt*,
   Fehler *plausibel*). Optionen in dieser Reihenfolge:
   a) solche Sender in der Liste als „nicht direkt spielbar“ markieren bzw.
   nur HTTP-Alternativen anbieten; b) optional später einen Proxy-Modus
   (`autostart 1`, `/stream.mp3`) – der erfordert aber TLS-Client **und**
   Audio-Weiterleitung über den ESP32 und widerspricht dem Ziel
   (RAM/Durchsatz auf WROOM-32 ohne PSRAM). Erst mit einem Player mit
   `CanHTTPS` wäre HTTPS-Direct zu prüfen (Etappe 5/7).
3. **Keepalive/Status schlank halten:** Auf `STAT`/`STMt` mit `strm t`
   antworten; `STMc`/`STMs`/`STMf`/`audg`/`setd` nur loggen bzw. für
   Lautstärke/Anzeige minimal beantworten. `META` (ICY-Titel) entgegennehmen
   und für Anzeige/Logging speichern – für den Audio-Start nicht nötig.
4. **Fehlerpfade:** Kein `cont` bei `RESP` ≥ 400 oder Timeout; stattdessen
   `strm q` und Fehlerzustand (Anzeige Etappe 6). Bei `3xx` maximal wenige
   Redirects neu auflösen und erneut mit `strm s` starten (LMS-Verhalten,
   *plausibel*).
5. **Nicht im ESP32-Basisscope:** Audiodaten zwischenspeichern, TLS-Proxy,
   Transcoding, synchrone Mehrspieler-Wiedergabe (LMS verweigert Direkt
   bei Sync – für den Einzel-ESP32 irrelevant), SqueezePlayDirect-`spdr://`
   (Formatbyte `s`, Flag `0x10`) – außer als spätere Erweiterung.

Damit bleibt der ESP32 ein reiner Steuerungsserver: PDUs von wenigen
hundert Byte, keine Sample-Puffer, keine TLS-Stacks. Die Budgetfrage
(Flash/RAM im Detail) wird in Etappe 7 verifiziert; diese Zwischenetappe
belegt nur, dass der Direkttyp für die häufigsten Stationsformate
(HTTP-MP3/AAC) real funktioniert und der aufwendige Proxy-Pfad dafür nicht
gebraucht wird.

---

## 8. Artefakte und Grenzen dieser Aussage

- Rohmitschnitt Versuch 5: `captures/radio_20261210_005444.pcapng`
  (lokal, nicht versioniert); redigierte Berichte
  `captures/radio_20261210_005444.md/.json`; Frame-Inspektion lokal in
  `captures/_inspect12_direct2_out.txt` (nur Pseudonyme).
- LMS-Quellstellen (lokal, LMS 9.1.1): `Slim/Player/Song.pm`
  (Direct-Vorbereitung), `Slim/Player/Protocols/HTTP.pm`
  (`canDirectStream`, `canDirectStreamSong`, `requestString`,
  `parseDirectHeaders`), `Slim/Player/Protocols/HTTPS.pm`
  (`canDirectStream`, `slimprotoFlags`), `Slim/Player/SqueezePlay.pm`
  (`canHTTPS`), `Slim/Player/Squeezebox.pm` (`stream_s`, `stream`,
  `sendFrame`), `Slim/Player/Squeezebox2.pm` (`directHeaders`,
  `sendContCommand`), `Slim/Networking/Slimproto.pm` (`RESP`/`STAT`).
- Geänderte Systeme in dieser Zwischenetappe: keine. Gespielt wurde über
  LMS-CLI auf dem vorhandenen LMS; die Mitschnitte entstanden im
  vorgesehenen ICS-Testnetz. Am Radio wurde nichts aktualisiert oder
  zurückgesetzt.

---

## 9. Nachtrag Etappe 3b – ESP32-Direktstream im Hardwaretest bestätigt (2026-12-12)

*Bestätigt* (ESP32-Firmware 0.2.0-stage03b, Entscheidung D-026): Der
ESP32 steuert den Direktstart eigenständig – `strm q`, `strm s`
(Autostart `3`, MP3) an SomaFM Groove Salad
(`http://ice1.somafm.com/groovesalad-128-mp3`), DNS-Auflösung im ESP32,
`RESP` 200/`audio/mpeg`/icy-metaint 45000 (729 Byte – identisch zur
LMS-Messung in Versuch 5, §3.1), `cont` gesendet, `STMs`, `META`-Titel
empfangen. Die Wiedergabe war am Radio **hörbar** (Nutzerbestätigung),
im Finaltest ohne LMS (Radio am `ESP32 Radio Server` angemeldet).
Damit ist die Empfehlung aus §7 hardware-seitig umgesetzt: **kein
Proxy nötig**; der Proxy bleibt dokumentierter Fallback für später.
Details: `docs/TEST_REPORT.md` §10, Senderliste
`docs/TESTED_RADIO_STATIONS.md` §6.
