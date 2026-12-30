# PROTOCOL – SlimProto, Discovery, HTTP/JSON-RPC, CometD

**Stationstasten, 19.12.2026** · *Bestätigt* im lokalen LMS-Mitschnitt
vom 10.12.2026, 00:12:48. Der Server liefert `preset_loop`, `preset_data`
und Aktionen wie `set-preset-3` mit `["jivefavorites","set_preset","key:3"]`
und `itemsParams` gleich `presetParams`. Das belegt angebotene Aktionen.
Das tatsächliche Verhalten beim kurzen oder langen Drücken der Tasten
1 bis 6 ist hier *unbelegt*. Im ESP32 bislang keine Preset-Verwaltung.

**Nachtrag 19.12.2026** · *Bestätigt* in den lokalen LMS-Mitschnitten
vom 10.12.2026 und im Statusformat aus §10 ist der Kanal
`/<clientId>/slim/playerstatus/<playerId>`. Dass der Player nach
ESP-Neustart auch ohne neue Anmeldung auf diesem Kanal empfängt,
ist *plausibel*, siehe D-063 und TEST_REPORT §19.

**Nachtrag 4c, 19.12.2026** · *Bestätigt am Server* durch simulierte
CometD-Anfragen und serielle Diagnose (TEST_REPORT §18). Das ACK auf
dem POST und die spätere Antwort über den Streaming-Kanal erlauben
das Nachladen zwischen Schleifendurchläufen. Eine volle 50er-Seite
enthält zusätzlich Navigationseinträge, die im count mitgezählt werden.
Die Fenstergröße 200 ist in diesem Versuch ein gewählter Testwert.

**Nachtrag 4b, 18.12.2026** · *Bestätigt* im seriellen ESP32-Protokoll
(TEST_REPORT §14). Im Menütest folgten auf eine CometD-Anfrage
`radios` ein API-Abruf und nach der Senderwahl `STAT STMs` vom Player.
Die `rb.*`-Menüwerte und seitengebundenen IDs sind eigene Serverwerte
(D-059), keine Vorgabe von LMS.

**Stand:** 2026-12-10
**Grundlage:** Öffentliche Protokolldokumentation und Quellcode-Sichtung
(LMS 9.2, SqueezePlay) sowie eigene Mitschnitte aus Etappe 2b (Versuche 2
bis 4 vom 2026-12-09/10 ausgewertet: DHCP/DNS/Discovery, CometD-Handshake,
SlimProto-HELO/STAT/SETD, Menü-Interaktion und MP3-Wiedergabe via
LMS-Proxy *bestätigt*). Gerätespezifische
Aussagen sind entsprechend markiert.

**Legende:** ✅ bestätigt · ◐ plausibel · ○ unbelegt/offen

**Notation:** Mehrbyte-Ganzzahlen sind, wo nicht anders angegeben,
**Big Endian**. `u8` = 1 Byte, `u16` = 2 Byte, `u32` = 4 Byte, `u64` = 8 Byte.

---

## 1. Transportübersicht

| Kanal | Transport | Port | Richtung | Zweck |
|-------|-----------|------|----------|-------|
| SlimProto | TCP | 3483 | beide | Steuerung, Status, Stream-Anweisungen |
| Discovery | UDP | 3483 | Broadcast/Unicast | Server finden |
| Discovery (parallel) | UDP | 17784 | Broadcast | ○ beobachtet (eigene Messung §8.3), Zweck offen |
| HTTP | TCP | 9000 | Client → Server | JSON-RPC, CometD, Artwork, Audio |
| CLI | TCP | 9090 | Client → Server | Text-CLI (nicht nötig für das Radio) |

✅ Der Server lauscht auf TCP 3483 (`Slim::Networking::Slimproto`) und
UDP 3483 (`Slim::Networking::UDP`); HTTP/JSON-RPC/CometD laufen auf 9000.

```
Radio ──UDP:3483 Discovery──► Server
Radio ──TCP:3483 HELO/STAT──► Server
Server ──TCP:3483 strm/aude──► Radio
Radio ──HTTP:9000 /jsonrpc.js, /cometd──► Server
Radio ──HTTP(S) externe URL──► Internetradio (Direct Streaming)
```

---

## 2. SlimProto-Framing

### 2.1 Client → Server (Radio → Server)

```
+--------+--------+--------+--------+-------------------+
| opcode (4 ASCII) | length (u32 BE) | payload (length) |
+--------+--------+--------+--------+-------------------+
```

✅ 4-Byte-ASCII-Opcode, danach `u32` Big-Endian-Länge des Payloads.

### 2.2 Server → Client (Server → Radio)

```
+-------------+--------+---------------------+
| length (u16)| opcode | payload             |
|  BE, inkl.  | (4)    | (length - 4 Bytes)  |
|  4 Byte     |        |                     |
+-------------+--------+---------------------+
```

✅ Die Länge ist ein `u16` Big-Endian und **enthält** die 4 Opcode-Bytes.
Maximale Nutzlast pro Frame daher 65535 − 4 Bytes.

**Wichtig:** Die beiden Richtungen haben unterschiedliche Längenfelder
(4 Byte vs. 2 Byte). Das ist eine häufige Fehlerquelle.

### 2.3 Textkodierung

◐ Opcodes und Feldwerte sind ASCII. Bei Payloads mit Metadaten ist die
Kodierung nicht immer sauber spezifiziert (oft ISO-8859-1, teils UTF-8).
Für Etappe 3/4: Bytes unverändert durchreichen, nicht raten.

---

## 3. Client-Opcodes (Radio → Server)

✅ Quelle: SlimProto-Dokumentation (Q10/Q11) und LMS-Quellcode.

| Opcode | Name | Zweck | Payload |
|--------|------|-------|---------|
| `HELO` | Hello | Verbindung anmelden | Geräte-ID, Revision, MAC, UUID, WLAN, Empfangsbytes, Sprache, Capabilities |
| `BYE!` | Bye | Verbindung trennen | – |
| `STAT` | Status | Wiedergabestatus | Event, Timestamps, Bytes, Signal, u. a. |
| `RESP` | Response | HTTP-Antwortheader eines Direct-Streams | roher HTTP-Header |
| `BODY` | Body | Body-Bytes (bei Proxy-Streaming) | Audiodaten |
| `META` | Metadata | ICY-Metadaten | Metadatenblock |
| `DSCO` | Disconnect | Verbindung verloren | – |
| `DBUG` | Debug | Debug-Text | Text |
| `IR  ` | IR | Infrarot-Code | 4-Byte-Code (Radio sendet IR lokal, i. d. R. nicht) |
| `RAWI` | Raw IR | Roh-IR | Binärdaten |
| `ANIC` | Animation | Animation | Binärdaten |
| `BUTN` | Button | Tastendruck | Button-Code |
| `KNOB` | Knob | Drehregler | 2 Bytes (Delta, Zeit) |
| `SETD` | Set Display/Name | Client meldet Namen (gemessen: `0x00` + `Squeezebox Radio`), Server antwortet mit `setd` (gemessen: 1 Byte Payload, `0x00`/`0x04`, ◐ Helligkeit) | Client 17 Byte; Server 1 Byte |
| `UREQ` | URL Request | Player fragt URL an | URL |

◐ `STAT`-Payload: mindestens Event-Code und Zähler; die exakte Länge hängt
vom Gerät ab (squeezelite sendet 53 Bytes). Die Feldbelegung wird in Etappe 2
aus dem Mitschnitt abgeleitet, nicht geraten.

---

## 4. Server-Opcodes (Server → Radio)

✅ Quelle: SlimProto-Dokumentation; ○ = in der Doku nicht vollständig
beschrieben, im LMS-Quellcode aber vorhanden.

| Opcode | Zweck | Payload (Auszug) |
|--------|-------|------------------|
| `strm` | Stream starten/pausieren/stoppen | `s/p/u/q/t/f/a`, Autostart, Format, Port, IP, HTTP-Request |
| `aude` | Audio aktivieren/deaktivieren | 1 Byte Enable |
| `audg` | Digital Gain / Lautstärke | Gain, Preamp, absolute Lautstärke |
| `audp` ○ | Audio-Parameter | gerätespezifisch |
| `audc` ○ | Audio-Konfiguration | gerätespezifisch |
| `grfb` | Display-Helligkeit | 1 Byte (−1 … 5) |
| `grfe` | Display-Bitmap | Breite, Höhe, Pixel, optional LZF |
| `grfd` ○ | Display-Definition | u. a. |
| `i2cc` | I2C-Kommando | gerätespezifisch |
| `serv` | Server-Info | – |
| `stat` | Serverstatus an Player | – |
| `vfdc` | VFD-Display | Text |
| `vers` | Versions-/Kompatibilitätsmeldung | Versionsstring (u. a. `7.999.999`) |
| `visu` | Visualizer | Binärdaten |
| `body` ○ | Body-Weiterleitung | Audiodaten |
| `cont` | Continue | ICY-Metaint, Stream-Fortsetzung |
| `rsps` ○ | Response-Anforderung | – |
| `rstx` ○ | Response-Text | – |
| `setd` ○ | Display setzen | – |
| `upda`/`updn` ○ | Update | – |
| `ureq` ○ | URL-Request | – |
| `irtm` ○ | IR-Timer | – |
| `knoa`/`knob` ○ | Knob-Konfiguration | – |
| `rhap` ○ | Rhapsody | – |

**Für einen minimalen Server nötig:** `strm`, `aude`, `audg`, `cont`,
`vers` (Kompatibilität), optional `grfb`/`grfe` für Display, `serv`.

---

## 5. HELO

✅ Reihenfolge der Felder ist dokumentiert; die Gesamtlänge variiert je nach
Gerät (verschiedene Quellen nennen 10, 20 und 36 Byte Grundlänge).

| Feld | Größe | Bedeutung |
|------|-------|-----------|
| Device ID | 1 | Gerätetyp (LMS-Tabelle: 2 Squeezebox, 3 SoftSqueeze, 4 Squeezebox 2, 5 Transporter, 6 SoftSqueeze 3, 7 Receiver, 8 SqueezeSlave, 9 Controller, 10 Boom, 11 SoftBoom, 12 SqueezePlay) |
| Firmware Revision | 1 | Player-Revision |
| MAC | 6 | MAC-Adresse, oft als Hex-String genutzt |
| UUID | 16 | optional, geräteabhängig |
| WLAN-Kanalliste | 2 | Bitmaske; `0x4000` = Reconnect-Flag (squeezelite) |
| Empfangene Bytes | 8 (u64) | Byte-Zähler |
| Sprache | 2 | Sprachcode |
| Capabilities | Rest | kommaseparierte Strings |

✅ LMS-`@deviceids` endet bei 12 (`squeezeplay`). **`baby` ist dort nicht
enthalten** – `baby` ist eine Modell-Capability und wird der Klasse
`Slim::Player::SqueezePlay` zugeordnet.

✅ **Eigene Messung (Versuch 4, HELO-Payload 265 Byte):** Geräte-ID-Byte
**9**, Revisions-Byte **0**, MAC identisch zur Ethernet-Quelle, UUID
(16 Byte) vorhanden, WLAN-Maske `0x0000` (ohne Reconnect-Flag `0x4000`),
Empfangsbytes 0, Sprache `DE`, Capabilities ab **Offset 36** (Gesamt-Grundlänge
36 Byte). ◐ Die Deutung „Geräte-ID 9“ folgt der dokumentierten Feldreihenfolge;
die LMS-Tabelle nennt für 9 „Controller“ – die Einordnung als `baby` erfolgt
über die Capabilities, nicht über dieses Byte. Firmware- und Modellangaben
stecken zusätzlich in den Capabilities.

✅ **Capabilities des Radios (vollständig gemessen):**

```
Model=baby,ModelName=Squeezebox Radio,Firmware=7.7.3-r16676,Rhap,alc,wma,wmap,wmal,aac,spt,ogg,flc,aif,pcm,mp3,MaxSampleRate=48000,AccuratePlayPoints,spdr,Spdirect=spotify,ImmediateCrossfade,test,Rtmp=2,Proxy=<ICS-Host-IP>:9001
```

Wichtig: **Kein** `CanHTTPS` deklariert (siehe unten). `Proxy=<IP>:9001`
zeigt den vom Radio genutzten Proxy-Pfad für Streams über den Server.

---

## 6. STAT

✅ Der Player meldet Events wie Start, Pause, Stop, Heartbeat (`t`),
Timer-/Underrun-Ereignisse. LMS verarbeitet die Felder u. a. für
Position, Pufferstand und Signalstärke.

◐ Feldbelegung (typisch): Event (1 Byte bzw. 4-Byte-`STM*`-Code),
3 Reserved/Timestamp-Bytes, Server-Timestamp (u32), Elapsed (u32),
Bytes received (u64), Signal (u16), Flags, Output buffer size, fullness,
bytes rate.

✅ **Eigene Messung (Versuch 4):** STAT-Payload konstant **51 Byte**. Die
ersten 4 Payload-Bytes sind der Ereigniscode. Gemessen (380 Frames):
`STMt` 319 (Timer-/Statusmeldung, ab ~23:17:37Z auch vor der Wiedergabe,
im Sekundentakt mit fortschreitenden Zählern), `audg` 54, `setd` 2,
`aude` 1 (jeweils als Rückmeldung auf Server-`setd`/`aude`/`audg`),
sowie `STMf` (Flush), `STMc` (Connected) und `STMs` (Streaming) um den
Streamstart. ◐ Die `STM*`-Codes sind die dokumentierten 4-Byte-Events
(`STMt` = Timer); die exakten Byte-Offsets der Zählerfelder (Timestamp,
Bytes) sind weiterhin offen (P2) – die Payloads wachsen monoton wie
erwartet.

**Heartbeat:** Das `strm t` ist **proaktiv-periodisch**, kein
Sofort-Reply auf `STAT STMt`: Der Server sendet `strm t` regelmäßig
aus eigenem Takt (≈ alle 5 s; LMS sendet es in `check_all_clients`),
das Radio antwortet mit `STAT STMt`. ✅ *Bestätigt* durch den
ESP32-Hardwaretest 3a: Ein sofortiges `strm t` je `STMt` erzeugte einen
Ping-Pong mit ~15 `STMt`/s; mit periodischem 5-s-`strm t` (ohne
Sofort-Reply) blieb die Verbindung stabil (~1 `STMt`-Antwort je
`strm t`). In Versuch 4 hielt LMS die Verbindung über das ganze
Fenster mit `strm t` am Leben (64 × gemessen, Payload 22 Byte, Beginn
`t`,`0`,`m`,`0x3f³`…), sonst trennt der Player die Verbindung nach
einiger Zeit.

---

## 7. strm

✅ Quelle: LMS-Kommentar in `Slim/Player/Squeezebox.pm` und SlimProto-Doku.

| Feld | Größe | Werte |
|------|-------|-------|
| Command | 1 | `s` start, `p` pause, `u` unpause, `q` stop, `f` flush, `t` keepalive, `a` status |
| Autostart | 1 | `0` kein Autostart, `1` Autostart, `2` Direct Streaming, `3` Direct Streaming + Autostart |
| Format | 1 | `p` PCM, `m` MP3, `f` FLAC, `w` WMA, `o` Ogg, `a` AAC, `l` ALAC |
| Server-Port | 2 | HTTP-Port, Standard 9000 |
| Server-IP | 4 | `0.0.0.0` = Steuerungsserver verwenden |
| HTTP-Request | Rest | wörtlich zu sendender Request |

**Beispiel (Direct Streaming):**

```
opcode: "strm"
payload: 's' '2' 'm' 0x2328 <ip> "GET /stream.mp3?player=<mac> HTTP/1.0\r\n\r\n"
```

✅ Bei Autostart 2/3 baut der **Player** die HTTP-Verbindung selbst auf.
Der Server erhält anschließend `RESP` mit den Antwortheadern und sendet
`cont` (inkl. ICY-Metaint), damit die Wiedergabe startet.

◐ Zusätzliche Felder (Replay Gain, Flags, Buffer-Größe, Samples pro Frame)
sind Teil des Frames, für den Minimalbetrieb aber nicht zwingend. Flags:
`0x20` = SSL erforderlich (wenn `CanHTTPS`), `0x10` = SqueezePlay-Direct-
Handler, `0x08`/`0x04` = nur rechter/linker Kanal mono.

**Keepalive:** `strm t` wird vom Server periodisch proaktiv gesendet
(≈ 5 s) und vom Player mit `STAT STMt` beantwortet; ein Sofort-Reply
auf jedes `STMt` ist zu vermeiden (Ping-Pong, s. §6 Heartbeat).

✅ **Eigene Messung (Versuch 4):** LMS sendet `strm q` (Stop),
danach `strm s` mit Autostart-Byte ASCII **`1`** (nicht 2/3), Format
`m` (MP3), Port 9000, Request
`GET /stream.mp3?player=<MAC> HTTP/1.0` **an den LMS-Host selbst**.
Das Radio holt den Stream also beim Server ab (LMS proxied den
Internet-Sender; ◐ das erklärt Autostart `1` und die `Proxy=`-Capability
aus dem HELO). `RESP` (480 Byte, `200 OK`, `audio/mpeg`) kam zurück;
ein `cont`-Frame wurde **nicht** beobachtet, die Wiedergabe lief
trotzdem (◐ `cont` ist für den Proxy-Fall offenbar entbehrlich).
Kein echter Direct-Stream zum Internet-Sender in diesem Mitschnitt.

**✅ Ergänzung durch Zwischenetappe (Versuch 5, 2026-12-09/10):**  
`docs/DIRECT_STREAMING.md`, `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md` und
`docs/TESTED_RADIO_STATIONS.md` dokumentieren den direkten HTTP-MP3- und
HTTP-AAC-Stream (`strm s` Autostart `3`, Server-IP extern, `RESP` +
`cont` + `META`; hörbar) sowie HTTPS-MP3 via Proxy (Autostart `1`, kein
TLS). Siehe auch die aktualisierte Tabelle in §14 (P5).

**◐ ESP32-Proxy (Etappe 3d, 2026-12-13, implementiert – nicht beobachtet):**
Der ESP32 sendet für HTTPS-/PROXY-Sender `strm s` (Autostart `3` wie
im Direktpfad; Formatbyte folgt der Auflösung) an die **eigene**
IP:9001 mit Tokenpfad statt an die Stations-IP; das Radio baut die
HTTP-Verbindung zum ESP32 auf, dieser leitet komprimierte Daten
einer Upstreamverbindung (HTTP oder TLS mit CA-Prüfung) über einen
festen Ringpuffer durch. `RESP`/`cont` laufen unverändert über
SlimProto; ICY-Blöcke werden (mit `icy-metaint` im Kopf) unverändert
durchgereicht. Abweichung zur LMS-Beobachtung: dort Autostart `1`
und kein `cont` im Proxy-Fall. Ob `cont` und die durchgereichten
Metadaten im ESP32-Proxy-Fall vom Radio wie erwartet verwendet
werden, ist *unbelegt*, bis die 3d.4-Hardwarematrix (TEST_REPORT
§12.2) läuft; Details `docs/HTTPS_PROXY.md`, Entscheidungen D-037/D-040.

---

## 8. Discovery (UDP 3483)

✅ Quelle: LMS `Slim::Networking::Discovery`/`UDP` und SqueezePlay
`SlimDiscoveryApplet.lua`; Detailbeschreibung in streamdock-linux (Q15).

### 8.1 Ablauf

1. Player sendet **ein Byte** `e` (0x65) als Broadcast an
   `255.255.255.255:3483`.
   ○ Manche Clients senden zusätzlich `e` + `NAME\0` + `JSON\0`.
2. Server antwortet **unicast** an die Absenderadresse mit `E` (0x45),
   gefolgt von TLVs.
3. Die Server-IP ergibt sich aus dem UDP-Absender; der Port wird als 3483
   angenommen (im TLV `JSON` steckt der HTTP-Port).

### 8.2 TLV-Format

```
+----------------+----------+------------------+
| tag (4 ASCII)  | len (u8) | value (len Byte) |
+----------------+----------+------------------+
```

| Tag | Bedeutung |
|-----|-----------|
| `NAME` | Anzeigename des Servers (max. 16 Zeichen für alte Displays) |
| `JSON` | HTTP-/JSON-RPC-Port (z. B. „9000“) |
| `IPAD` | Server-IP als 4 Bytes |
| `UUID` | Server-UUID |
| `VERS` | Serverversion; bei Jive-Geräten `JVID` als Kennung |

✅ LMS begrenzt die Discovery-Antwort auf 1450 Byte und verwirft längere
Antworten. Der Anzeigename wird auf 16 Zeichen gekürzt (ISO-8859-1), damit
ältere Displays ihn darstellen können.

◐ Ältere Protokollvariante: `d`/`D` mit fester Feldbelegung. Für das
Squeezebox Radio ist `e`/`E` maßgeblich.

○ Die exakte TLV-Menge, die LMS an ein Radio sendet, und ob `NAME`/`JSON`
zwingend sind, wird in Etappe 2 gemessen.

### 8.3 Eigene Messung vom 2026-12-09 (Etappe 2b, Versuch 2)

✅ Quelle: eigener Mitschnitt `captures/radio_20261209_234408.pcapng`
(lokal; für diese Dokumentation nur redigierte Auszüge). Gerät:
Squeezebox Radio, Firmware 7.7.3 r16676, am ICS-Host ohne LMS.

- ✅ **Discovery-Anfrage:** UDP-Broadcast an `255.255.255.255:3483`,
  37 Byte: `0x65` (`e`), danach TLVs (Tag 4 ASCII + Länge u8 + Wert)
  mit den Tags `IPAD`, `NAME`, `JSON`, `VERS`, `UUID`, `JVID` in dieser
  Reihenfolge. Das Radio fordert diese Felder in der Antwort also an;
  die Antwortseite (LMS-TLV-Menge) ist ○ offen.
- ✅ **Parallelkanal:** UDP-Broadcast auf Port 17784 (Quellport =
  Zielport = 17784), 27 Byte, erstes Byte `0x01`, wenige ms vor jedem
  3483-Paket im gleichen Takt; ○ Zweck und Feldbelegung nicht dekodiert.
- ✅ **Wiederholung:** alle ~10 s ein Paketpaar (3483 + 17784), solange
  keine Discovery-Antwort eingeht (24 Paare in ~290 s beobachtet).
- ✅ **Bootfolge ohne LMS:** DHCP (Hostname `SqueezeboxRadio`,
  Router/DNS = ICS-Host) → DNS-A-Abfragen auf
  `baby.squeezenetwork.com` → NXDOMAIN → Discovery-Schleife. Der
  Factory-Servername ist nicht mehr auflösbar; ohne LMS kommt es zu
  keinem TCP-Verbindungsaufbau und keinem HELO. ○ Ob das Radio nach
  der NXDOMAIN-Kaskade irgendwann aufhört oder taktet sich ändert,
  ist über das 300-s-Fenster hinaus unbeobachtet.

### 8.4 Discovery-Antwort und Boot-Verhalten mit LMS (eigene Messung)

✅ Quelle: eigener Mitschnitt `captures/radio_20261209_235952.pcapng`
(Versuch 3, LMS 9.1.1 auf demselben PC im ICS-Subnetz; nur redigierte
Auszüge dokumentiert).

- ✅ **Discovery-Antwort:** Unicast `E` (85 Byte) mit genau vier TLVs:
  `NAME` (PC-Name), `JSON` (`9000`), `VERS` (`7.999.999`), `UUID`
  (36 Zeichen ASCII). Das Radio hatte `IPAD` und `JVID` mit
  angefordert (§8.3) – LMS 9.1.1 sendet sie in dieser Konstellation
  nicht. ✅ **Versuch 4 klärt das (P3 beantwortet):** Das Radio baute
  die SlimProto-Verbindung auch **ohne** `IPAD`/`JVID` erfolgreich auf –
  beide TLVs sind für den Verbindungsaufbau zu LMS 9.1.1 entbehrlich
  (*bestätigt*).
- ✅ **Kein SlimProto beim Boot:** Nach der Discovery-Antwort öffnet
  das Radio **keine** TCP-Verbindung auf Port 3483 (0 Pakete in
  587 erfassten Paketen über ~296 s inkl. vollständigem Neustart).
  Stattdessen CometD über HTTP 9000 (§10). Der `serverstatus` meldet
  `player count` 0; die Discovery- und DNS-Schleifen laufen
  unverändert weiter. ✅ **Versuch 4 klärt den Auslöser:** Erst die
  Auswahl des lokalen LMS-Servers im Radio-Menü (statt des noch
  gewählten Factory-Servers `mysqueezebox.com`) löste den
  TCP-3483-Aufbau aus (23:17:33Z); der Streamstart folgte ~43 s
  später nach Senderauswahl. HELO-Feldbelegung: §5 (P1 beantwortet).

---

## 9. HTTP, JSON-RPC und CLI

✅ JSON-RPC 1.0 über HTTP:

```
POST http://<server>:9000/jsonrpc.js
Content-Type: application/json

{"id":1,"method":"slim.request","params":["<playerid>",["<command>",...]]}
```

- `<playerid>` ist die MAC-Adresse des Players (oft mit Doppelpunkten) oder
  `-` für serverweite Befehle.
- Antwort: `{"id":1,"result":{...},"error":null}`.
- ✅ **Eigene Messung (Versuch 4):** Das Radio (SqueezePlay) nutzt
  `/jsonrpc.js` **nicht** – alle Menü-/Status-Anfragen liefen als
  CometD-Publishes auf `/slim/request` (§10). JSON-RPC bleibt für
  Web-UI/CLI relevant, ist aber nicht der Radio-Menüpfad.

✅ CLI auf TCP 9090: zeilenbasiert, gleiche Befehlssprache wie JSON-RPC.
Für das Radio nicht erforderlich, aber zum Debuggen nützlich.

✅ LMS gibt seine eigene Adresse an Player weiter; deshalb müssen beim
Docker-Betrieb 9000 und 9090 1:1 gemappt werden.

---

## 10. CometD (Bayeux)

✅ LMS implementiert CometD unter `http://<server>:9000/cometd`.

| Pfad | Zweck |
|------|-------|
| `/meta/handshake` | Sitzung eröffnen, Client-ID erhalten |
| `/meta/connect` | Long-Polling-Verbindung |
| `/meta/subscribe` | Kanal abonnieren |
| `/meta/unsubscribe` | Kanal abbestellen |
| `/slim/subscribe` | Slim-spezifisches Abonnement (Request/Response-Zuordnung) |
| `/slim/request` | einmalige Anfrage über CometD |
| `/slim/unsubscribe` | Abonnement beenden |

◐ Typische Nachricht (Beispiel aus der LMS-/SqueezePlay-Dokumentation):

```json
{
  "channel": "/slim/subscribe",
  "data": {
    "request": ["", ["serverstatus", 0, 50, "subscribe:60"]],
    "response": "/slim/serverstatus"
  }
}
```

✅ **Eigene Messung (Versuch 3):** Beim Boot sendet das Radio
(User-Agent `SqueezePlay-baby/7.7.3-r16676 (armv5tejl)`):
`/meta/handshake` mit Extension `{mac, uuid, rev}` (`rev` =
`7.7.3 r16676`), dann `/meta/connect` und `/meta/subscribe` auf
`/<clientId>/**`. Zusätzlich zwei `/slim/subscribe`-Requests:
`serverstatus` (Parameter u. a. `subscribe:60`) mit Antwortkanal
`/<clientId>/slim/serverstatus`, und `firmwareupgrade`
(u. a. `machine:baby`, `firmwareVersion:7.7.3 r16676`, `inSetup:0`,
`subscribe:0`) mit `firmwarestatus`-Antwort (`firmwareUpgrade` = 0,
Firmware-URL `/firmware/baby_7.7.3_r16676.bin`). Der Server meldet im
`serverstatus` u. a. `version` = `7.999.999` und `httpport` = `9000`.
Die `/meta/connect`-Long-Polling-Verbindung bleibt bestehen
(Server-Pushes im ~60-s-Takt).

✅ **Streaming-Verhalten (Versuch 3, LMS; ESP32-Hardwaretest 3a):**
Die `/meta/connect`-Antwort mit `connectionType: streaming` bleibt
als chunked HTTP-Verbindung dauerhaft offen (LMS: 85,70 s → 266,04 s
beobachtet); die `/slim/subscribe`-POST-Antwort enthält nur die
Bestätigungen (Acks), die eigentlichen Daten kommen als **Pushes auf
der Streaming-Verbindung**: `serverstatus` initial beim Subscribe,
danach ca. alle 60 s (`subscribe:60`) und bei Player-Statuswechsel,
`firmwarestatus` einmalig. Die Slim-Abonnements gehören zur
CometD-Sitzung (`clientId`), nicht zum Streaming-Transport: Nach
einem Streaming-Abbruch reconnectet das Radio nur mit
`/meta/reconnect` + `/meta/subscribe` **ohne** erneutes
`/slim/subscribe`; der Server muss das bestehende Abonnement
behalten und beim Reconnect den aktuellen `serverstatus` sofort
pushen (ESP32-Hardwaretest 3a, *bestätigt*: Löschen der Abos beim
Transport-Abbruch ergab ~70-s-Zyklen mit null Pushes). Ein
`/slim/unsubscribe` nennt in `data.unsubscribe` den **genauen**
Kanal (z. B. `/<clientId>/slim/playerstatus/<MAC>`); nur dieser Kanal
endet, ein `serverstatus`-Abo bleibt bestehen (3a, *bestätigt*).
`serverstatus` mit `player count` > 0 / Player-Eintrag ist erst nach
HELO + Init gültig; vorher steht der Player auf 0 (3a, *bestätigt*:
Ein Eintrag mit Null-MAC vor dem HELO löste Reconnects aus).

✅ **Eigene Messung Interaktion (Versuch 4):** Zusätzlich abonniert das
Radio über `/slim/subscribe` (Antwortkanäle jeweils
`/<clientId>/slim/<name>/<MAC>`): `menustatus`,
`date` mit `subscribe:3600` (→ `datestatus`), `status` mit
`menu:menu`, `useContextMenu:1`, `subscribe:600` (→ `playerstatus`) und
`displaystatus` mit `subscribe:showbriefly`. Es publiziert Anfragen auf
`/slim/request`, u. a. `["menu",0,100,"direct:1"]`,
`["status",0,200,"menu:menu","useContextMenu:1"]` und
`["mixer","volume",36]`; LMS antwortet mit SlimBrowse-Strukturen
(§11) und Player-Status-Pushes (`mode: play`, `mixer volume`,
`player_connected: 1`). **Kein** `/jsonrpc.js` in diesem Betrieb –
SqueezePlay nutzt CometD. (O3 beantwortet, P4 beantwortet.)

✅ LMS 9.0 hat die teilweise CometD-/JSON-Unterstützung wiederhergestellt;
ältere Clients funktionieren damit weiter.

**Minimalanforderung (durch Messung eingegrenzt):** Handshake mit
`ext{mac,uuid,rev}`, `/meta/connect`, Subscribe auf `/<clientId>/**`,
`/slim/subscribe` für `serverstatus` und `firmwareupgrade` (Boot),
plus `menustatus`, `datestatus` (`subscribe:3600`), `playerstatus`
(`subscribe:600`) und `displaystatus` (`subscribe:showbriefly`) für
Menü-/Wiedergabe-Betrieb; Anfragen als Publishes auf `/slim/request`.
Ohne Serverauswahl im Radio-Menü baut das Radio kein SlimProto auf
(§8.4) – CometD allein registriert den Player bei LMS nicht
(`player count` blieb 0).

---

## 11. Menüs, SlimBrowse und displaystatus

✅ Menüs werden clientseitig gerendert. Der Server liefert JSON-Strukturen
mit:

- `base` – Basisfelder (u. a. `actions`, `window`)
- `item_loop` – Menüeinträge
- `actions` – auszuführende Kommandos
- `nextWindow` – Folgeseite
- `text`, `icon`, `window` – Darstellung

✅ `showBriefly`-Popups laufen über den `displaystatus`-Kanal.

✅ IR-Codes verarbeitet das Radio lokal; es meldet sie nicht an den Server.
Der Server steuert also über Menüaktionen und Player-Kommandos, nicht über
Fernbedienungscodes.

✅ **Eigene Messung (Versuch 4):** Hauptmenü über
`["menu",0,100,"direct:1"]`, Status über
`["status",0,200,"menu:menu","useContextMenu:1"]`, Lautstärke über
`["mixer","volume",36]`. Antworten enthalten `item_loop` mit
`actions.go` (`["local","items"]`), `playControl` und `contextmenu`;
die lokale Senderliste kam als `item_loop` mit `count` 193
(`title` „Alle Sender“). ○ Favoriten-Queries wurden in Etappe 2b
nicht gezielt geöffnet (T2-18 teilweise) – Klärung in Etappe 6.

---

## 12. Versionskompatibilität (wichtig für 7.7.3)

✅ LMS 8+ meldet ungepatchten Squeezebox Radios die Fake-Version
`7.999.999` (`Slim::Networking::Discovery`, `RADIO_COMPATIBLE_VERSION`),
weil der Versionsvergleich der Radio-Firmware 7.7.3 fehlerhaft ist.

**Konsequenz für den eigenen Server:** Beim HELO/`vers`/Discovery muss eine
kompatible Version gemeldet werden, sonst verweigert das Radio die
Verbindung. ✅ **Eigene Messung (Versuch 3):** Das Feld ist `VERS` in der
Discovery-Antwort (Wert `7.999.999`); denselben Wert meldet LMS
zusätzlich im CometD-`serverstatus` (`version`). ✅ **Versuch 4
beantwortet den Rest (P6 beantwortet):** In der SlimProto-Richtung
wurde **kein** `vers`-Frame gesendet (Server-Opcodes nur `setd`,
`aude`, `audg`, `strm`) – das Radio akzeptierte den Server allein
über Discovery-`VERS` (und Serverauswahl im Menü). Ein eigenes
`vers`-Framing ist für LMS 9.1.1 also nicht erforderlich;
◐ ob neuere LMS-Versionen eines senden, bleibt offen.

---

## 13. Minimaler Server – Funktionsliste

Für einen ersten lauffähigen Stand (Etappen 3–5):

1. UDP 3483: `e` empfangen, `E` + `NAME`/`JSON`/`UUID`/`VERS` antworten
   (`IPAD`/`JVID` *bestätigt* entbehrlich, LMS 9.1.1 sendet sie nicht).
2. TCP 3483: Verbindung annehmen, `HELO` parsen, Player registrieren.
3. `SETD` beantworten (Client meldet Namen; Server-`setd` 1 Byte).
4. Periodisch proaktiv `strm t` senden (≈ 5 s); kein Sofort-Reply auf
   `STMt` (Ping-Pong-Gefahr, §6).
5. `strm s` senden – gemessen: Autostart `1` mit LMS-Proxy-URL
   (`/stream.mp3?player=<MAC>`, Versuch 4); Direct-URL (Autostart `3`)
   durch den **ESP32** in Etappe 3b hardware-bestätigt (§7,
   `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md` §9).
6. `RESP` empfangen und `cont` mit icy-metaint senden – für
   Direkt-Streaming erforderlich (Versuch 5 und 3b *bestätigt*);
   im Proxy-Pfad (Versuch 4) war kein `cont` nötig.
7. `aude`/`audg` für Ton und Lautstärke.
8. HTTP 9000: `/cometd` (Handshake, `/slim/subscribe`, `/slim/request`)
   für Menü und Status; `/jsonrpc.js` im Radio-Betrieb nicht beobachtet.
9. Kompatibilität über Discovery-`VERS` = `7.999.999` (kein `vers`-Frame
   nötig, *bestätigt* für LMS 9.1.1).

---

## 14. Offene Protokollfragen

| Nr. | Frage | Klärung |
|-----|-------|---------|
| P1 | Device ID und Capabilities des Radios (7.7.3) | ✅ **Beantwortet** (Versuch 4, §5): ID-Byte 9, Caps-Liste vollständig, `DE` |
| P2 | Exakte STAT-Feldoffsets | ◐ Teilweise: Länge 51 Byte und Event-Codes gemessen (§6); Offsets der Zählerfelder vertagt (Etappe 4/5) |
| P3 | Zwingende Discovery-TLVs | ✅ **Beantwortet**: Antwort `NAME/JSON/VERS/UUID`; `IPAD`/`JVID` entbehrlich (§8.4) |
| P4 | Benötigte CometD-Kanäle und Felder | ✅ **Beantwortet** (§10): Boot- + Interaktionskanäle gemessen |
| P5 | Reale Codec-/TLS-Unterstützung | ◐ Teilweise: Caps-Liste gemessen; **HTTP-MP3 und HTTP-AAC direkt bestätigt** (`strm s` Autostart 3, Versuch 5; `docs/DIRECT_STREAMING.md`); Ogg/FLAC-Playback und HTTPS-Direct vertagt nach Etappe 5; kein `CanHTTPS` deklariert, HTTPS daher Proxy |
| P6 | Genaues Versionsfeld für Kompatibilität | ✅ **Beantwortet**: Discovery-`VERS` = `7.999.999`; kein `vers`-Frame (§12) |
| P7 | Verhalten bei `strm`-Fehlern (404/Timeout) | ◐ Fehlerpfade host-getestet implementiert (3b: RESP ≥400, Timeout 10 s, Redirects, DSCO, STMn); hardware-seitige Fehlertests (echte 404-Station) offen |

---

## 16. Radio-Menüsteuerung (Etappe 3c)

**Vertrauensgrade:** *bestätigt* = gemessen oder im LMS-/SqueezePlay-
Quelltext gelesen; *plausibel* = daraus für den ESP32-Nachbau abgeleitet,
Hardwareabnahme ausstehend; *unbelegt* = offen.

### 16.1 Was das Radio sendet (*bestätigt*, Versuch 4)

- `["menu",0,100,"direct:1"]` (Hauptmenü-Anfrage),
  `["status",0,200,"menu:menu","useContextMenu:1"]`,
  `["mixer","volume",36]` (Lautstärke vom Gerät).
- Abos: `menustatus`, `date` (`subscribe:3600`), `status`
  (`subscribe:600`), `displaystatus` (`subscribe:showbriefly`).
- Kein `/jsonrpc.js` vom Radio beobachtet → Menü läuft über
  `/slim/request` (CometD).

### 16.2 LMS-Muster, die der ESP32 nachbaut (*bestätigt* als LMS-Verhalten)

- Hauptmenü-Internetradio (LMS `Slim/Control/Jive.pm`,
  `internetRadioMenu`): `text=RADIO`, `id=radios`, `node=home`,
  `weight=20`, `actions.go.cmd=['radios']`,
  `params={menu:'radio'}`, `window={menuStyle:'album'}` – nur wenn die
  `radios`-Query gültig/nicht leer ist.
- SlimBrowse-Items (LMS `Slim/Control/XMLBrowser.pm`, OPMLBased):
  abspielbare Items mit `text`, `style=itemplay`, Play-Aktion
  `cmd=[<query>,'playlist','play']`, `params` des Items werden per
  `itemsParams='params'` in die Basis-Aktionen gemischt;
  `nextWindow='nowPlaying'`. Item-Aktionen haben Vorrang vor
  Basis-Aktionen (SqueezePlay `Comet.lua`: Item- vor Basis-Aktion,
  `itemsParams`/`playControlParams` werden in den ausgehenden Befehl
  gemischt – lokal gelesen).
- Status (LMS `Slim/Control/Queries.pm` `statusQuery`): bei
  Remote-Wiedergabe `remote=1` und `current_title`; `mixer volume`
  wird als Ergebnis `_volume` gemeldet (`mixerQuery`).

### 16.3 ESP32-Umsetzung in 3c (*plausibel*, Hardwaretest ausstehend)

| Radio-Anfrage (Tokens) | ESP32-Antwort / Wirkung |
|------------------------|-------------------------|
| `menu 0 100 direct:1` | Hauptmenü: Internetradio, Favoriten, Zuletzt gespielt (je `go` → `radios` mit `menu=radio|favorites|recent`) |
| `radios 0 200 menu:radio` | Senderliste (paginiert, `count`/`item_loop`/`base`) |
| `radios playlist play … item_id:<id>` | `SlimProtoServer::selectStation(id)` (ein Pfad wie Web/SCPI); Antwort = aktueller Status |
| `play` / `stop` / `pause` | Start bzw. Stop; Pause = Stop (Live-Stream, *plausibel*) |
| `mixer volume <0..100>` | `audg`-Lautstärke (D-029); Antwort `{"_volume":<wert>}` |
| `status …` | `mode/power/isplaying/player_connected/mixer volume` + `current_title` + `remote=1` (wenn spielend) |

Token- und Param-Extraktion (`key:value`-Tokens oder JSON-Objekt) ist
rein in `CometdProtocol` implementiert und host-getestet; die Menü-
Bausteine (`buildHomeMenuItemJson`, `buildStationMenuItemJson`,
`buildSlimBrowseData`) ebenfalls. Playerstatus wird bei Play-/
Volumenwechsel über den abonnierten Kanal gepusht.

**Offen:** Die genaue `menustatus`-Push-Form ist *unbelegt* (kein
Mitschnitt mit abspielendem Sender ausgewertet) – 3c antwortet auf
`menustatus`-Subscribe weiterhin mit `{}`. Ob das Radio jede o. g.
Feldform akzeptiert, entscheidet erst der Hardwaretest (Abnahme
≥30 Wechsel, ≥30 min, s. TEST_REPORT §11); bis dahin bleibt die
Bedienung am Gerät *plausibel*, nicht *bestätigt*.

---

## 17. Nachprüfung der LMS-Versionsmeldung (17.12.2026)

*Bestätigt* im lokalen Mitschnitt `radio_1217_220043.pcapng`:
Auf die Radio-Discovery antwortete LMS 9.1.1 zunächst mit
`VERS=9.1.1` (Frames 2/4/6/8), später mit `7.999.999` (10/12).
Dazwischen wurde eine lokale CometD-Anfrage mit dem User-Agent
von SqueezePlay 7.7.3 simuliert. Sie ist kein Gerätebeleg.
*Plausibel* nach dem lokalen LMS-Code (Q16, Queries.pm,
serverstatusQuery und Networking/Discovery.pm, getFakeVersion):
Der alte User-Agent löst die Umschaltung aus. Die Versionsmeldung
allein belegt keine Anmeldung. Der ESP32 bleibt bei D-020.

## 15. Quellen

- **Q10** https://lyrion.org/reference/slimproto-protocol/
- **Q11** https://wiki.lyrion.org/index.php/SlimProto_TCP_protocol.html
- **Q12** https://lyrion.org/reference/cli/using-the-cli/
- **Q13** https://github.com/LMS-Community/slimserver/tree/public/9.2
  (`Slim/Networking/Slimproto.pm`, `Discovery.pm`, `UDP.pm`,
  `Slim/Web/Cometd.pm`, `Slim/Player/Squeezebox.pm`,
  `Slim/Player/SqueezePlay.pm`)
- **Q14** https://github.com/ralph-irving/squeezeplay
  (`net/Comet.lua`, `net/SlimProto.lua`, `slim/SlimServer.lua`,
  `applets/SlimDiscovery/SlimDiscoveryApplet.lua`)
- **Q15** https://github.com/yannick/streamdock-linux/blob/main/docs/slimproto.md
- **Q8** https://lyrion.org/reference/slimbrowse/
- **Q16** Lokaler LMS 9.1.1-Quelltext (`Slim/Control/Jive.pm`
  `internetRadioMenu`/`menuQuery`, `Slim/Control/XMLBrowser.pm`
  SlimBrowse-Basis-/Item-Aktionen, `Slim/Control/Queries.pm`
  `statusQuery`/`mixerQuery`, `Slim/Plugin/OPMLBased.pm`
  `cliRadiosQuery`) – gelesen 2026-12-12, keine Codeübernahme (D-005)
- **Q17** SqueezePlay-Quelltext (`net/Comet.lua`:
  `_performJSONAction`, Aktionsvorrang/`itemsParams`) – gelesen
  2026-12-12 (nur Protokollverhalten, keine Übernahme)

## Stationstasten 1–6 · 4e · 19.12.2026

*Bestätigt* durch die LMS-Aufzeichnung vom 10.12. und den lokalen
LMS-Quelltext (siehe RESEARCH). Der Playerstatus signalisiert belegte
Tasten über zehn Zahlen in `preset_loop`, beginnend bei Taste 1.
Der ESP32 setzt Plätze 7 bis 10 auf null. Für die kurze Bestätigung
nutzt er `showbriefly` auf dem abonnierten displaystatus-Kanal.

*Bestätigt im SqueezePlay-Quelltext* · In der Wiedergabeansicht sendet
langes Drücken `jivefavorites set_preset playlist_index:0 key:1`.
Kurzes Drücken sendet `button preset_1.single`. In Listen bietet der
ESP32 `set-preset-1` bis `set-preset-6` als Basisaktionen mit
`itemsParams=params` an. Die übermittelte item_id wird lokal aufgelöst.
Gerätebelege gesondert in TEST_REPORT §21.

## 4h · 19.12.2026 · Kontextmenü

*Bestätigt im SqueezePlay-Quelltext* · SlimBrowserApplet wertet
`base.actions.more.window.isContextMenu` und `itemsParams` aus
(Quelle in RESEARCH unter Stationstasten). *Eigene Implementierung* ·
`radio_favorite menu` liefert eine explizite add- oder remove-Aktion.
Alle drei verwenden item_id auf /slim/request und die IP des verbundenen
Players. Diese Befehle sind projektspezifisch. Bedienprobe am Gerät offen.

## 4i · 19.12.2026 · Eingabe für die Namenssuche

*Bestätigt im SqueezePlay-Quelltext* · SlimBrowserApplet öffnet für
ein Item mit input die Eingabe und ruft bei Bestätigung go auf.
`__TAGGEDINPUT__` wird als Schlüssel und eingegebener Wert übertragen.
Quelle siehe RESEARCH, Stationstasten, SlimBrowserApplet.lua.

*Eigene Implementierung* · `radios items 0 10 menu:rb.search search:MDR`
ist ein synthetisches Beispiel. Weitere Fenster verwenden den bestehenden
Suchzustand. Eingabe am UE-Gerät separat prüfen.

## 4j · 19.12.2026 · Wiedergabeansicht

*Bestätigt im SqueezePlay-Quelltext* · _extractTrackInfo liest track,
artist und album. Bei zwei Zeilen werden artist und album kombiniert.
_getIcon berücksichtigt icon-id und icon. fetchArtwork kann HTTP(S)-
Adressen über einen externen Bilddienst auflösen (RESEARCH, Wiedergabeansicht).

*Eigene Umsetzung* · Im ersten item_loop-Eintrag enthält track den
Anzeigetitel, artist den Interpreten und album die Senderdaten. Alle
drei bleiben Strings. icon entfällt bei fehlender oder ungeeigneter URL.
Die tatsächliche Darstellung muss am Gerät bestätigt werden.
