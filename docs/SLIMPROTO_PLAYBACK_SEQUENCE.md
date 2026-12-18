# SLIMPROTO_PLAYBACK_SEQUENCE – minimaler Senderstart

**Stand:** 2026-12-10  
**Zweck:** Technische Spezifikation, mit der ein Ersatzserver (Python in
den Etappen 3–5, später ESP32) einen festen Internetradio-Sender auf dem
Squeezebox Radio (Firmware 7.7.3 r16676) starten kann – im Direktmodus,
ohne dass der Server Audiodaten weiterleitet.

**Vertrauensgrade:** *bestätigt* = in Versuch 4/5 gemessen oder in der
lokalen LMS-Quelle (9.1.1) eindeutig belegt; *plausibel* = aus Quelle
abgeleitet; *unbelegt* = noch zu testen (Etappe 5). Die vollständige
Nachweisdiskussion steht in `docs/DIRECT_STREAMING.md`.

**Notation:** Mehrbyte-Ganzzahlen Big Endian. Zeichenangaben
(`'s'`, `'3'`, `'m'`, `'?'`) sind **ASCII-Bytes**, keine Zahlen.
`<Radio-IP>`, `<MAC>`, `<ext-IP>` sind Pseudonyme (Werte lokal in
`captures/`).

---

## 1. Framing (beide Richtungen)

| Richtung | Aufbau |
|----------|--------|
| Radio → Server | `opcode[4] ‖ u32BE payload_len ‖ payload[payload_len]` |
| Server → Radio | `u16BE (4 + payload_len) ‖ opcode[4] ‖ payload[payload_len]` |

✅ Quelle: `Slim/Player/Squeezebox.pm::sendFrame` packt
`pack('n', length+4) . type . data`; `Slim/Networking/Slimproto.pm`
liest Client-Frames mit `unpack 'N'` der Länge ab Offset 4. Für den
Server genügt ein Puffer für Teilframes; Frames können TCP-segmentübergreifend
ankommen (Partial-Handling wie in LMS).

---

## 2. Voraussetzungen vor dem Senderstart

1. **Discovery** (Etappe 3): UDP-Broadcast `e` beantworten mit
   `E` + TLVs `NAME/JSON/VERS/UUID`, `VERS=7.999.999` (*bestätigt*,
   `docs/PROTOCOL.md` §8). Das Radio baut die SlimProto-Verbindung nach
   Serverauswahl im Menü auf (Versuch 4); ein bereits verbundener Player
   (Versuch 5, Midstream-Mitschnitt) kann ohne erneutes HELO angesteuert
   werden.
2. **HELO parsen** (Client→Server, Opcode `HELO`). Payloadlayout
   (*bestätigt*, LMS `_hello_handler` + Versuch 4):

   | Offset | Feld | Typ |
   |--------|------|-----|
   | 0 | Geräte-ID | u8 (= 9 gemessen) |
   | 1 | Revision | u8 (= 0 gemessen) |
   | 2–7 | MAC | 6 Byte (Client-Schlüssel; hier nie dokumentieren) |
   | 8–23 | UUID | 16 Byte (nur vorhanden, Wert nie dokumentieren) |
   | 24–25 | WLAN-Kanalmaske | u16BE (gemessen `0x0000`; Bit `0x8000` bitmapped, `0x4000` Reconnect) |
   | 26–29 | bytes_received_H | u32BE |
   | 30–33 | bytes_received_L | u32BE |
   | 34–35 | Sprache | 2 ASCII (`DE` gemessen) |
   | 36… | Capabilities | ASCII, komma-getrennt |

   Gemessene Capabilities (Versuch 4, *bestätigt*):
   `Model=baby,ModelName=Squeezebox Radio,Firmware=7.7.3-r16676,Rhap,alc,wma,wmap,wmal,aac,spt,ogg,flc,aif,pcm,mp3,MaxSampleRate=48000,AccuratePlayPoints,spdr,Spdirect=spotify,ImmediateCrossfade,test,Rtmp=2,Proxy=<ICS-Host>:9001`.
   ** Kein `CanHTTPS`-Eintrag** → für diesen Player keine HTTPS-Direktstreams
   (s. §7). Codec-Menge für Direktentscheidungen aus den Einträgen
   `mp3/aac/ogg/flc/wma/pcm/aif/alc` ableiten.
3. **Initiale Serverantwort** (Server→Radio, beim Verbindungsaufbau in
   Versuch 4 beobachtet): `setd` (1 Byte, `0x00`, danach `0x04`),
   `aude` (2 Byte), `audg` (Lautstärke). Das Radio meldet den Namen
   zusätzlich selbst per Client-`SETD` (`0x00 ‖ "Squeezebox Radio"`,
   17 Byte). Für den Senderstart in §4 sind `aude`/`audg` nicht zwingend;
   ein minimaler Server sollte `setd` (Anzeige-Helligkeit ◐) und –
   sobald Lautstärke-Stufen gebraucht werden – `audg` unterstützen.
   Das Radio quittiert Server-`setd`/`aude`/`audg` mit `STAT`-Events
   gleichen Namens (*bestätigt*).

---

## 3. Der `strm`-Frame (Server→Radio) exakt

Alle `strm`-Kommandos (`s/p/u/q/f/t/a`) nutzen denselben **24-Byte festen
Header**; nur `s` hängt zusätzlich den Request-String an. ✅ Quelle:
LMS-Kommentar + `pack`-Formate in `Slim/Player/Squeezebox.pm`
(`aaaaaaaCCCaCCCNnN` für `s`, gleiches Layout in `stream` für die übrigen
Kommandos).

| # | Feld | Typ | Werte / Bedeutung |
|---|------|-----|-------------------|
| 0 | command | ASCII | `s` start, `p` pause, `u` unpause, `q` stop/flush, `f` flush, `t` keepalive/timer, `a` status |
| 1 | autostart | ASCII `'0'..'3'` | `0` kein Autostart, `1` Autostart (Proxy), `2` Direct Streaming, `3` Direct + Autostart |
| 2 | mode/format | ASCII | `m` MP3, `a` AAC, `o` Ogg, `f` FLAC (bzw. Ogg-FLAC), `u` Opus, `l` ALAC, `p` PCM, `w` WMA, `d` DFF/DSF, `n` Test-Ton, `s` SqueezePlayDirect (`spdr://`) |
| 3 | pcm_sample_size / Container | ASCII | Bei MP3/AAC etc. meist `'?'` (0x3f). **AAC: `'2'` = ADTS** bzw. `'5'` = MP4-FF (gemessen `'2'`). WMA: Chunking-Flag (0/1). Ogg-FLAC: `'o'` |
| 4 | pcm_sample_rate | ASCII | Meist `'?'`; PCM: `'0'`=11k … `'4'`=48k, `'9'`=96k |
| 5 | pcm_channels | ASCII | Meist `'?'`; PCM: `'1'` mono, `'2'` stereo. WMA: Metadata-Stream-Nr. |
| 6 | pcm_endianness | ASCII | Meist `'?'`; PCM: `'0'` big, `'1'` little |
| 7 | threshold | u8 | Eingabepuffer-Schwelle in **KiB** bis Autostart/Meldung. Gemessen: MP3 **48**, AAC **20**, `q`/`t` **0** |
| 8 | spdif_enable | u8 | `0` = auto (gemessen immer 0) |
| 9 | transition_period | u8 | Sekunden. Gemessen bei `s`: **10** (auch bei Typ `0`), bei `q`/`t`: 0 |
| 10 | transition_type | ASCII | `'0'` none, `'1'` crossfade, `'2'` fade-in, `'3'` fade-out, `'4'` beides, `'5'` crossfade-immediate (gemessen `'0'`) |
| 11 | flags | u8 | `0x80` Loop, `0x40` ohne Decoder-Neustart weiterstreamen (Reconnect), `0x20` SSL-Socket nötig (nur mit `CanHTTPS`), `0x10` SqueezePlayDirect-Handler, `0x08` nur rechts mono, `0x04` nur links mono, `0x02/0x01` Polarität rechts/links invertiert. Gemessene Direktframes: **0x00** |
| 12 | output_threshold | u8 | Ausgabepuffer in 0,1-s-Schritten vor Start. Gemessen: MP3 **1**, AAC **0**, `q`/`t` 0; FLAC/Ogg lt. LMS 20, WMA 10 |
| 13 | slaves | u8 | Anzahl Proxy-Verbindungen (Sync-Fall); gemessen 0 |
| 14–17 | replay_gain | u32BE (16.16) | 0 = keiner (gemessen immer 0; bei `p`/`a`/`u` als Zeitstempel-Feld zweckentfremdet) |
| 18–19 | server_port | u16BE | Zielport des **Datenkanals** (Station bzw. Steuerungsserver) |
| 20–23 | server_ip | u32BE IPv4 | Ziel-IP des Datenkanals; **`0.0.0.0` = IP des SlimProto-Steuerungsservers verwenden** |
| 24… | request | ASCII | Nur bei `s`: der wörtlich zu sendende HTTP-Request (s. §3.2) |

### 3.1 Kommandos `q` und `t`

Für `q` (Stop) und `t` (Keepalive-Antwort auf `STMt`) ist der Header
vollständig mit Defaults zu füllen: command `q`/`t`, autostart `'0'`,
format `'m'`, Felder 3–6 `'?'`, threshold 0, spdif 0, Transition 0/`'0'`,
flags 0, output_threshold 0, slaves 0, replay_gain 0, port 0, IP 0 –
**kein** Request. ✅ (LMS `stream()`; in Versuch 5: 7× `q`, 76× `t`
innerhalb des Fensters.)

### 3.2 Request-String bei `strm s` (Direkt)

✅ Quelle `Slim/Player/Protocols/HTTP.pm::requestString`; wörtlich so in
Versuch 5 gemessen (300 Byte). Zeilen mit CRLF, Abschluss CRLF+CRLF:

```http
GET <Pfad inkl. Query> HTTP/1.0
Cache-Control: no-cache
Connection: close
Accept: */*
Host: <hostname[:port]>
[Authorization: Basic <base64(user:password)>]
Range: bytes=0-
User-Agent: iTunes/4.7.1 (Windows; N; Windows 11 (64-bit); 8664; DE; cp1252) SqueezeCenter, Squeezebox Server, Lyrion Music Server/9.1.1/1779815526
Icy-MetaData: 1

```

Regeln:

- `<Pfad>` aus der Stations-URL (gewöhnlich `/…`); `<hostname[:port]>`
  ohne Port bei Standard 80 (HTTP) bzw. 443, sonst mit Port.
- `Authorization` nur bei Userinfo in der URL (*plausibel*, aus Quelle;
  ungetestet).
- `Range: bytes=0-` für Live-Streams immer (Quelle hängt sie für jeden
  `GET` an; bei Dateien mit Seekdaten entsprechend angepasst).
- `User-Agent`: exakt die gemessene LMS-Legacy-Form ist *bestätigt*
  gesendet worden. Für den Ersatzserver wird dieselbe Vorlage mit eigener
  Versionsangabe empfohlen (konfigurierbar); ob eine Station ohne diese UA
  abweist, ist stationsabhängig (*plausibel*, SomaFM-Vorabtest s.
  `DIRECT_STREAMING.md` §6).
- `Icy-MetaData: 1` löst `icy-metaint`-Auslieferung aus (außer bei der
  LMS-internen Alarmdatei, hier irrelevant).

### 3.3 Gemessene `s`-Beispiele (Templates)

**HTTP-MP3 direkt** (Versuch 5, Request gekürzt dargestellt):

```text
73 31 6d 3f 3f 3f 3f | 30 00 0a 30 00 01 00 | 00000000 | 0050 <ext-IP>
's' '3' 'm' '?' '?' '?' '?'   thr=48 period=10 typ='0' flags=0 out=1 slaves=0
"GET /groovesalad-128-mp3 HTTP/1.0\r\n…Icy-MetaData: 1\r\n\r\n"
```

**HTTP-AAC direkt:** `'s' '3' 'a' '2' '?' '?' '?'`, thr=20, out=0, sonst
gleich, Pfad `/groovesalad-128-aac`.

**Proxy (Referenz):** `'s' '1' 'm' '?'×4`, thr=48, out=1,
Port 9000, IP `0.0.0.0`, Request nur
`GET /stream.mp3?player=<MAC> HTTP/1.0\r\n\r\n`.

---

## 4. Minimale Sequenz für einen festen Sender (Direkt)

Gilt für einen bereits mit dem Server verbundenen Player (Versuch-5-Lage).
Beim Neuaufbau kommen §2 Schritte 2–3 davor.

| Schritt | Von → An | Frame / Aktion | Erwartung / Hinweis |
|---------|----------|----------------|---------------------|
| 1 | Server löst auf | DNS: Stations-Hostname → IPv4 (nur IPv4 nötig) | Das Radio sendet **keine** Stations-DNS-Anfrage (*bestätigt*: keine SomaFM-DNS-Abfrage in Versuch 5). Ohne Auflösung kein Direktstart |
| 2 | Server → Radio | `strm q` (24-Byte-Header, s. §3.1) | Stoppt/flusht einen laufenden Titel. LMS sendete im Versuch 5 **2× q** im Abstand ~7 ms (Controller-Wechsel); **1× q ist die Minimalempfehlung** (*plausibel*), 2× ist der belegte LMS-Rhythmus bei Senderwechsel |
| 3 | Server → Radio | `strm s` Autostart `'3'`, Formatbyte nach Codec, `server_ip=<Stations-IP>`, `server_port=<Stations-Port>`, Request nach §3.2 | Radio baut jetzt **selbst** die TCP-Verbindung zur Station auf und sendet den Request wörtlich. Kein Audio zum Server |
| 4 | Radio → Server | `RESP` mit dem rohen HTTP-Antwortkopf der Station (Statuszeile + Header bis zur Leerzeile) | Server parst wie LMS `directHeaders`: Status 200–399 ok; `Location` bei 3xx → Schritt 2/3 mit Ziel-URL wiederholen (max. weniger Redirects, *plausibel*); sonst Fehlerpfad §6. Extrahieren: `icy-metaint`, `Content-Type`, `icy-name/br` (Anzeige/Logs) |
| 5 | Server → Radio | **`cont`**: `u32BE icy-metaint ‖ u16BE loop ‖ u8 guid_count ‖ guid…` | Freigabe für den Decoder des Radios. Live-Radio: metaint aus `RESP` (0 wenn keines), loop 0, guids 0. Gemessen: `0000afc8000000` (45000/0/0), ~5–10 ms nach `RESP`. **Ohne `cont` startet die Direktwiedergabe nicht** (LMS-Pfad; *bestätigt* durch Quelle + Zeitfolge) |
| 6 | Radio → Server | `STAT` `STMc` (Connect), `STMs` (Track gestartet), danach laufend `STMt` (Timer); ggf. `META` (s. §5) | `STMs` ist das „spielt“-Signal. `STMt` muss der Server mit `strm t` beantworten (Schritt 7), sonst trennt das Radio die SlimProto-Verbindung nach einiger Zeit (*bestätigt* aus LMS-Verhalten/Versuch 4) |
| 7 | Server ↔ Radio | Loop: `STAT STMt` → `strm t`; `audg`/`setd` nach Bedarf; `META` entgegennehmen/loggen | Keepalive + Anzeige. Für reines Audio genügt der `strm t`-Loop |
| 8 | Server → Radio | `strm q` zum Stoppen/Senderschalten; danach ggf. Schritt 3 für den nächsten Sender | Das Radio schließt die Stations-Verbindung (in Versuch 5 als RST auf TCP-Ebene sichtbar, kein `DSCO` im SlimProto-Strom beobachtet) |

**Zeitfolge Versuch 5 (MP3, *bestätigt*):**
`strm s` 23:55:07.658Z → Stations-TCP/Open ab ~07.685Z, GET
23:55:08.340Z → Stationsantwort ab 08.614Z → `RESP` 08.765Z →
`cont` 08.772Z → `META` 10.408Z; `STMs` im selben Sekundenfenster.
AAC analog (s 23:55:42.716Z, `RESP` 43.845Z, `cont` 43.850Z,
`META` 45.592Z). Der GET-Abstand (~0,65 s nach `s`) enthält
Verbindungsaufbau/Decoder-Setup des Radios – kein Server-Timeout sollte
daraus abgeleitet werden.

**Proxy-Variante (nur zur Abgrenzung):** Schritte 1–2 entfallen/ersetzen
sich: `strm q`, dann `strm s` Autostart `'1'`, IP `0.0.0.0`, Port
HTTP-Port des Servers, `/stream.mp3?player=<MAC>`; `RESP` ist dann der
Kopf des **Steuerungsservers**; **kein `cont`** – `STMs` folgt ohne.
So liefen Versuch 4 und der HTTPS-Test in Versuch 5 (*bestätigt*).

---

## 5. STAT, RESP, META, DSCO – was der Server braucht

Gilt für Client→Server-Frames (Codec s. §1).

### 5.1 `STAT`

Gemessene Payloadlänge **51 Byte** (Versuche 4/5, *bestätigt*). LMS
unpackt `a4CCCNNNNnNNNNnNNn` (53 Byte Soll, s. `Slimproto.pm`); bei
Abweichung setzt LMS `error_code=0`. Für den ESP32 genügt:

| Offset | Feld | Typ | Verwendung |
|--------|------|-----|------------|
| 0–3 | event_code | 4 ASCII | s. Tabelle unten |
| 4 | num_crlf | u8 | nur Header-Parsing des Radios, ignorieren |
| 5–6 | mas_initialized / mode | u8 | ignorieren |
| 7–10 | fullness_A | u32BE | Eingabepuffer-Größe (SqueezePlay) – Logging |
| 11–14 | fullness_B | u32BE | (bei alten Playern rptr) – Logging |
| 15–22 | bytes_received | u64BE (H/L) | Fortschritt/Statistik |
| 23–24 | signal_strength | u16BE | WLAN-Anzeige (Ethernet: 0) |
| 25–28 | jiffies | u32BE | Zeitbasis für Position/Sync |
| 29–32 | output_buffer_size | u32BE | Logging |
| 33–36 | output_buffer_fullness | u32BE | Logging |
| 37–40 | elapsed_seconds | u32BE | Position |
| 41–42 | voltage | u16BE | ignorieren |
| 43–46 | elapsed_milliseconds | u32BE | Position (fein) |
| 47–50 | server_timestamp | u32BE | Echo-Zeitbasis |
| (51–52) | error_code | u16BE, falls vorhanden | Fehlercode |

**Event-Codes** (Payload-Bytes 0–3): `STMa` Autostart, `STMc` Connect,
`STMe` Establish, `STMf` Close, `STMh` End-of-Headers, `STMp` Pause,
`STMr` Resume, `STMs` Track gestartet, `STMt` Timer, `STMu` Underrun,
`STMl` Buffer full, `STMd` Decode-ready (keine Daten mehr),
`STMn` Format nicht unterstützt. Zusätzlich melden sich
`setd`/`aude`/`audg` als Echo auf Server-Kommandos. In Versuch 5
zusätzlich 2× Event **`cont`** um die beiden `cont`-Freigaben
(*bestätigt* gezählt; Semantik ◐ „Fortsetzung quittiert“ – für den
Minimalserver nur loggen, nicht als Fehler werten).

**Pflichtreaktion:** Auf `STMt` mit `strm t` (§3.1) antworten.
`STMn` → Format-/Stationsfehler behandeln (Stop + Anzeige).
`STMu` → Pufferwarnung (Logging; ggf. Schwelle für Folgestarts merken).

### 5.2 `RESP`

Payload = roher HTTP-Antwortkopf (Statuszeile + Header, gemessen
729 Byte MP3 / 675 Byte AAC / 480 Byte Proxy). Server-Verhalten:

- Status nicht in 200–399 → **kein** `cont`; Fehlerpfad (§6).
- `Location:` bei 3xx → neuen Direktversuch gegen diese URL (LMS tut
  das in `directHeaders`); HTTPS-Ziel ohne `CanHTTPS` → nicht direkt
  fortsetzen (*plausibel*, LMS-Proxy-Fallback).
- `icy-metaint:` → Wert (u32) in `cont` übernehmen (0, falls fehlend).
- `Content-Type`/`icy-name`/`icy-br` für Anzeige/Logging speichern;
  Plausibilität gegen das konfigurierte Format prüfen (Mismatch →
  Fehlerpfad *empfohlen*; LMS mappt MIME→Typ mit MP3-Default).

### 5.3 `META`

Payload = ICY-Metadatenblock als Text, NUL-aufgefüllt (gemessen
112 Byte: `StreamTitle='…';StreamUrl='…';` + NULs) nach jedem
Metaint-Intervall mit Titeländerung. Minimalserver: entgegennehmen,
Titel für Anzeige speichern (§Etappe 6), **nicht** als Fehler behandeln.
Ohne `Icy-MetaData: 1` im Request bzw. Metaint 0 kommen keine `META`.

### 5.4 `DSCO`

Opcode `DSCO`, Payload 1 Byte Grund (LMS `_disco_handler`):
`0` normal geschlossen, `1` lokal RST, `2` remote RST,
`3` unerreichbar, `4` Timeout. Im Versuch-5-Fenster wurde kein `DSCO`
beobachtet (Senderwechsel per `strm q`). Minimalserver: bei `DSCO`
mit Grund ≠ 0 den Direktversuch als fehlgeschlagen werten (ein
Wiederholungsversuch ist LMS-Politik und in Etappe 5 zu entscheiden);
bei Grund 0 als normales Ende behandeln.

Andere Client-Opcodes (`HELO`, `SETD`, `STAT`, `RESP`, `META`, `DSCO`)
sind zu kennen; Unbekannte ignorieren/loggen, nicht die Verbindung
schließen.

---

## 6. Zustandsautomat und Fehlerfälle (Empfehlung)

```text
IDLE
  └─ Sender gewählt ──────────────► STOPPING   (strm q; kurz warten/loggen)
                                      └─► START_SENT (strm s, Autostart 3, DNS-IP)
PORT/Stream:
  START_SENT ─ RESP 2xx/3xx-ok ────► CONTPENDING (icy-metaint parsen)
  START_SENT ─ RESP 3xx+Location ──► STOPPING (neue URL)   [max. Redirects, z. B. 5]
  START_SENT ─ RESP ≥400/Timeout ──► FAILED  (strm q, Anzeige „Sender nicht erreichbar“)
  START_SENT ─ DSCO(≠0)/STMn ─────► FAILED
  CONTPENDING ─ cont gesendet ─────► PLAYING
PLAYING: STMt→strm t; STMs/META/Buffer nur loggen/anzeigen
  └─ neuer Sender/Stop ────────────► STOPPING (strm q) ─► IDLE/START_SENT
  └─ DSCO(≠0) ─────────────────────► FAILED
```

Timeouts sind **Vorschläge** (*unbelegt*, in Etappe 5 zu kalibrieren):
`RESP` innerhalb weniger Sekunden nach `s` erwarten (gemessen < 1,2 s
inkl. Stationsantwort); Keepalive-Frist aus `STMt`-Takt ableiten
(gemessen ~1/s). Es wird **kein** `cont` vor einem gültigen `RESP`
gesendet.

---

## 7. Grenzen der Spezifikation

- **HTTPS:** Ohne `CanHTTPS` im HELO kein Direkt-`strm s` mit Autostart
  `2/3` + Port 443 + Flag `0x20` anbieten. Diese Kombination ist für
  dieses Radio *unbelegt* und nach LMS-Vertrag kontraindiziert.
- **Formatbytes** für Ogg (`o`), FLAC (`f`, ggf. mit `'o'` in Feld 3 für
  Ogg-FLAC), Opus (`u`), WMA (`w` mit Feldbelegung nach §3) sind aus der
  LMS-Quelle belegt, aber playback-seitig *ungetestet* (Etappe 5).
- **Auth/Redirects/IPv6-only/Non-Standard-Ports:** Request-Regeln s. §3.2;
  nur IPv4-Auflösung spezifizieren (LMS nutzt `gethostbyname`).
- **Mehrspieler/Sync, Crossfade, Gapless, ReplayGain ≠ 0, Seek:**
  außerhalb des minimalen Senderstarts.
- Die vollständige Feldbelegung wurde für `strm s/q/t` und `cont`
  gemessen; `p/u/f/a`-Kommandos folgen demselben Header (§3) mit
  ReplayGain als Zeitfeld (LMS `stream()`), sind aber für die
  Minimalsequenz nicht erforderlich.

---

## 8. Umsetzungshinweis ESP32 (NodeMCU-32)

Nur Steuerungssockets: UDP 3483 (Discovery, Etappe 3/7), TCP 3483
(SlimProto), DNS (IPv4). Zu puffern: ein SlimProto-Frame (Request-String
< 512 Byte), `RESP`-Kopf (Deckel z. B. 4 KiB, gemessen ≤ 729 Byte),
Stationsliste (Flash). **Kein** Audio-Socket, keine Audio-Puffer, kein
TLS-Stack im Direkt-Basismodul. Damit bleibt der Speicherbedarf im
WROOM-32 (4 MB Flash, kein PSRAM) im Rahmen der Etappe-7-Verifikation;
die HTTPS-Proxy-Alternative (Audioforwarding + TLS) wird bewusst nicht
als Basis gewählt (Begründung `docs/DIRECT_STREAMING.md` §7).

---

## 9. Nachtrag Etappe 3b – ESP32-Senderlauf hardware-verifiziert (2026-12-12)

*Bestätigt* (Firmware 0.2.0-stage03b, Logauszug redigiert; Details
`docs/TEST_REPORT.md` §10): Der ESP32 sendete exakt die Sequenz aus
§4 und erhielt deckungsgleiche Antworten wie LMS in Versuch 5:

- `strm q` (24 Byte), dann `strm s` (321 Byte gesamt; 24-Byte-Header
  §3.3 MP3-Template + 297-Byte-Request §3.2) an die per DNS aufgelöste
  Stations-IP, Port 80.
- Radio meldete vor `RESP` `STAT STMf`/`STMc` (wird vom Controller
  ignoriert), dann `RESP` **729 Byte**, Status 200, `audio/mpeg`,
  icy-metaint 45000.
- ESP32 sendete `cont` = `00 00 af c8 | 00 00 | 00` (45000/0/0);
  Radio bestätigte mit `STAT cont`, dann `STMs`; Zustand `PLAYING`.
- `META` (96 Byte) mit `StreamTitle='Saru - La Perla';…` wurde
  geparst und angezeigt. Kein `DSCO` im Erfolgspfad.

Keine Abweichung zur Spezifikation erforderlich; die in §6
empfohlenen Fehlerbehandlungen (Timeout 10 s, Redirect ≤3, DSCO≠0 →
FAILED) sind host-getestet implementiert.
