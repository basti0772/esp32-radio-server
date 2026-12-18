# STREAMING_ARCHITECTURE – Etappen 3b/3d (Direkt-Streaming + Proxy)

Stand: 2026-12-13 (3d: implementiert und automatisiert getestet,
Hardwarematrix offen). Diese Datei beschreibt die in Etappe 3b
umgesetzte und hardware-getestete Wiedergabe-Architektur sowie die
3d-Erweiterungen (zentrale Auflösung, Einzel-Stream-Proxy, ICY,
Wiederverbindung). Grundlage (Messungen/Befehlsformen):
`docs/SLIMPROTO_PLAYBACK_SEQUENCE.md` (Versuch 5),
`docs/DIRECT_STREAMING.md` (02c). Entscheidungen: D-018
(kein HTTPS ohne `CanHTTPS`), D-026 bis D-029, D-035 bis D-045 in
`DECISIONS.md`; Details: `docs/STREAM_RESOLVER.md`,
`docs/HTTPS_PROXY.md`, `docs/ICY_METADATA.md`,
`docs/AUDIO_FORMATS.md`, `docs/RECONNECTION.md`.

## 1. Prinzip (Direktpfad *bestätigt* 3b; 3d-Pfade hardware-offen)

Der ESP32 **steuert**; im Direktpfad holt das Radio den Stream selbst
direkt von der Station - es fließen **keine Audiodaten durch den
ESP32**. Seit 3d gibt es zusätzlich den Einzel-Stream-Proxy (nur
Bedarf: HTTPS oder explizit PROXY), der komprimierte Daten über einen
festen Ringpuffer durchleitet - weiterhin **kein Decoding und kein
Transcoding** auf dem ESP32. Ablauf (Direktpfad):

```
Web-UI (GET /) ──┐
SCPI (Serial) ───┴→ PlaybackController (reine Logik, Zustandsautomat)
                      │  Aktionen: SendCont / FollowRedirect / FailStop
SlimProtoServer (Glue): DNS (WiFi.hostByName) → strm q → strm s (Autostart '3')
                      ← RESP (200/3xx/Fehler), STAT (STMs/STMn/STMu), DSCO, META
                      → cont (icy-metaint) … Radio spielt direkt von der Station
```

- Zentrale Sender-Konfiguration: genau eine Stelle
  (`firmware/include/Config.h`: Name/URL/Format/Bitrate als Startwert;
  Laufzeitänderung über Web-UI oder SCPI `PLAY:URL`).
- Default-Sender: `http://ice1.somafm.com/groovesalad-128-mp3`
  (SomaFM Groove Salad, HTTP-MP3 128 kbit/s; in Versuch 5 per LMS
  als Direktstream nachgewiesen, in 3b per ESP32 nachgewiesen).
- Die IP-Adresse der Station löst der ESP32 per DNS auf und trägt sie
  als 4 Byte in den `strm s`-Rahmen ein (das Radio selbst macht kein
  DNS für den Stream). IPv4-Literale werden ohne DNS übernommen.
- **3d-Auflösung zuerst:** Bei PROXY-Modus, HTTPS-Ziel und Playlists
  löst der zentrale Resolver die URL vor dem Start auf (Redirects
  ≤5, M3U/PLS ≤8 KB, HLS abgelehnt, `docs/STREAM_RESOLVER.md`);
  danach wählt AUTO/DIRECT/PROXY den effektiven Weg
  (`DIRECT`/`HTTP_PROXY`/`HTTPS_PROXY`). Im HTTPS-Fall spricht der
  Proxy TLS mit dem Sender (CA-Bundle + NTP, `docs/HTTPS_PROXY.md`).
- **3d-Wiederverbindung:** Fehler mit retryfähigem Code planen
  begrenzte Versuche (max. 5, Backoff); deterministische Fehler
  (Zertifikat/Format/URL) nicht (`docs/RECONNECTION.md`).

## 2. Module

| Modul | Aufgabe | Testbarkeit |
|-------|---------|-------------|
| `StreamUrl.{h,cpp}` | URL parsen/formatieren, HTTP-Request in Messform bauen, Redirects auflösen, Query-Parameter dekodieren, Base64, IPv4-Literal | rein, Host-Tests |
| `SlimProtoParser` (Erweiterung) | `buildStreamStartCommand` (`m`/`a`-Templates), `parseRespHeaders`, `parseIcyStreamTitle`, `volumeToGain1616` (LMS-Mapping) | rein, Host-Tests |
| `PlaybackController.{h,cpp}` | Sender-Konfig (Laufzeit), Zustandsautomat inkl. 3d-Zustände (`RESOLVING/CONNECTING/BUFFERING/RECONNECTING/STOPPED`), RESP-/Redirect-/DSCO-/Timeout-Auswertung, Fehlercodes 1001–1015, Wiederverbindungs-Backoff | rein, Host-Tests |
| `StreamResolver.{h,cpp}` (3d) | Redirect-Session (≤5, Schleifenerkennung), M3U/PLS-Parser, Content-Type-/Format-/Containerklassifikation, Kopf-Auswertung | rein, Host-Tests |
| `RingBuffer.h`, `HttpChunkedDecoder.{h,cpp}`, `IcyMetadata.{h,cpp}` (3d) | Fester Ringpuffer (peek/consume), Chunked-Dekodierung, ICY-Filter (PassThrough/Strip) | rein, Host-Tests |
| `StreamProxy.{h,cpp}` (3d, Glue) | Einzel-Stream-Proxy 9001: Token-/IP-Bindung, Upstream HTTP/HTTPS (CA-Bundle/NTP), Ringpumpe, eigener Upstream-Reconnect | Arduino/TCP (Hardwaretest offen) |
| `SlimProtoServer` (Glue) | DNS, `strm q`/`s`/`cont`/`audg` senden, RESP-Aktionen ausführen (Redirect-Folge ≤5), 3d-Auflösung (`fetchOnce`), Proxy-Start, DSCO/META/STAT an Controller melden, Disconnect setzt Zustand zurück | Arduino/TCP (Hardwaretest) |
| `HttpServer` + `WebPage.{h,cpp}` | `GET /`-Seite (HTML ohne JS/externe Ressourcen), Aktionen `play/stop/restart/set/volume` per GET-Parameter | WebPage rein (Host-Tests); HTTP Hardwaretest |
| `ScpiCommands.{h,cpp}` + `main.cpp` | Serielle SCPI-Befehle (s. `docs/SCPI_COMMANDS.md`), begrenzte Zeilenlänge | Parser rein (Host-Tests); Serial Hardwaretest |

## 3. Startsequenz (wie gemessen, Versuch 5)

1. `strm q` (plain 24-Byte-Stopframe) – beendet einen evtl. alten Versuch.
2. `strm s`, Autostart `'3'`:
   - MP3: format `'m'`, PCM-Feld `'?'`, threshold 48, output_threshold 1
   - AAC (ADTS): format `'a'`, PCM-Feld `'2'`, threshold 20, output 0
   - Request-String woertlich in Messform (`Range: bytes=0-`,
     `Icy-MetaData: 1`, Legacy-User-Agent aus `Config.h`).
3. Radio verbindet sich zur Station; ESP32 wartet auf `RESP` (Timeout
   10 s, `kRespTimeoutMs`).
4. `RESP` 2xx → `cont` mit `icy-metaint` (ohne `cont` startet die
   Direktwiedergabe nicht, Versuch 5). `3xx`+`Location` → Folgeversuch
   gegen das aufgelöste Ziel (max. 5 seit 3d). `RESP` ≥400/Timeout/DSCO≠0/
   `STMn` → FAILED + `strm q` (danach ggf. begrenzter Retry, §6/`RECONNECTION.md`).
5. `META` (ICY `StreamTitle`) wird für Anzeige/Log gespeichert, nie
   als Fehler gewertet. `STMu` (Underrun) wird nur gezählt.
6. Stop: `strm q`, Zustand `STOPPED` (seit 3d; 3b: `IDLE`). Neustart/Play: wie Schritt 1–5 gegen
   die aktuelle Konfiguration.

HTTPS-Politik (D-018, präzisiert durch 3d): Ohne `CanHTTPS` im HELO
wird kein HTTPS-Ziel **direkt** gestartet (weder als Stations-URL
noch als Redirect) – explizites `DIRECT` endet mit Fehler
`kHttpsNotDirect` (1002). `AUTO`/`PROXY` lösen HTTPS dagegen über
den ESP32-Proxy auf (TLS mit CA-Prüfung, NTP-Zeit, Fehler 1012 bei
Zertifikatsproblemen – nie `setInsecure()`, s. `docs/HTTPS_PROXY.md`).

## 4. Fehlercodes (PlaybackController, sichtbar in Web-UI/SCPI)

| Code | Bedeutung |
|------|-----------|
| 1001 | Ungültige Stream-URL |
| 1002 | HTTPS-Direktstream nicht möglich (kein CanHTTPS) |
| 1003 | RESP ≥400 oder ohne HTTP-Status |
| 1004 | RESP-Timeout (10 s) |
| 1005 | Datenkanal-Fehler (DSCO-Grund ≠ 0) |
| 1006 | Format-Fehler (STMn / Content-Type-Mismatch) |
| 1007 | DNS-Auflösung fehlgeschlagen |
| 1008 | Redirect-Fehler (zu viele / ohne Location / ungültig) |
| 1009 | Player-Verbindung verloren |
| 1010 | Play ohne initialisierten Player |
| 1011 | TLS-Verbindungsfehler (Proxy/Resolver, sonstige) |
| 1012 | Zertifikatsprüfung fehlgeschlagen (nicht retryfähig; 3d) |
| 1013 | Proxy-/Upstream-Fehler (3d) |
| 1014 | Puffer-/Speicherfehler (3d) |
| 1015 | Wiederverbindungen erschöpft (3d) |

## 5. Ressourcen (s. `docs/MEMORY_USAGE.md`)

Begrenzte Puffer; 3d-Proxy-Objekte und Arbeitspuffer werden einmalig
auf dem Heap alloziert (statisches DRAM reichte nach dem Linkfehler
nicht mehr, D-045) - im Datenpfad selbst keine wachsenden
Allokationen. Keine PSRAM. Details und Messwerte:
`docs/MEMORY_USAGE.md`, Testnachweise: `docs/TEST_REPORT.md`
§10 (3b) und §12 (3d, Hardware offen).

## 6. 3d-Abläufe im Überblick

- **Auflösung (3d.1):** `beginPlay` → bei Bedarf `RESOLVING` →
  `resolveStationStream` (ein Fetch je Hop) → `setResolvedStream`
  (Format/URL/Bitrate/Effektmodus) → Direkt- oder Proxy-Start.
- **Proxy (3d.2):** `strm s` Autostart `3` an die ESP32-IP:9001 mit
  Tokenpfad; Radio verbindet sich, Proxy öffnet genau eine
  Upstream-Verbindung (HTTP/HTTPS), pumpt über den Ringpuffer.
  `RESP`/`cont` laufen wie im Direktpfad über SlimProto.
- **ICY (3d.3):** Kopffelder und `StreamTitle`/`StreamUrl` werden
  begrenzt gespeichert (Anzeige Web/SCPI/Playerstatus); im Proxy
  werden Metadatenblöcke unverändert durchgereicht (PassThrough,
  D-040 - Hardwareanzeige offen).
- **Fehler/Retry (3d.4):** retryfähige Fehler → `RECONNECTING`
  (Backoff, max. 5); Stop/Senderwechsel bricht ab; deterministische
  Fehler bleiben `ERROR` mit Code. Details: `docs/RECONNECTION.md`.
