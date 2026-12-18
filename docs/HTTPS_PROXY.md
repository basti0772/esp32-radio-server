# HTTPS_PROXY – HTTP/HTTPS-Proxy des ESP32 (Etappe 3d.2)

Stand: 2026-12-13. Module: `firmware/src/StreamProxy.{h,cpp}` (Geräte-
Glue) mit den reinen Bausteinen `RingBuffer`, `HttpChunkedDecoder`,
`IcyMetadata`, `StreamResolver` (host-getestet). Entscheidungen:
D-037 bis D-039. **Hardwaretest steht aus** - alles in diesem Dokument
ist implementiert und (soweit reine Logik) host-getestet, aber am
echten Gerät noch nicht abgenommen.

## 1. Zweck und Grenzen

Das Radio deklariert kein `CanHTTPS` (D-018): HTTPS-Sender kann es
nicht selbst abrufen. Der ESP32 vermittelt sie - wie LMS im
Versuch 5 (Autostart `1`, `docs/DIRECT_STREAMING.md`), aber mit
eigenem Mini-Proxy auf TCP **9001** (`config::kProxyPort`):

- Genau **eine** Upstream-Verbindung und genau **eine** Radio-
  Verbindung je Session; kein offener Proxy.
- Nur komprimierte Daten werden durchgereicht (kein Decoding,
  kein Transcoding, kein zweiter Audiospeicher).
- Nur die per SlimProto verbundene Radio-IP wird akzeptiert
  (Vergleich gegen die `HELO`-Verbindung), und nur mit frischem
  Zufalls-Token (`/proxy/<16 Hex>` aus `esp_random()`, strikte
  `GET <token> `-Requestzeile). Fremde LAN-Clients werden sofort
  verworfen bzw. mit 404 abgewiesen, ohne die Session zu stören.
- HTTPS nur mit Zertifikatsprüfung über das eingebaute
  Mozilla-CA-Bundle des ESP32-Cores 4.0.0 (`useBuiltinCACertBundle()`,
  im installierten Core verifiziert). **`setInsecure()` existiert in
  dieser Firmware nicht** - Zertifikatsfehler werden explizit als
  Fehler 1012 gemeldet und nicht retried (s. `docs/RECONNECTION.md`).
- Vor dem TLS-Aufbau wird die Uhr per NTP plausibel gemacht
  (`configTime("pool.ntp.org", "time.google.com")`, `syncTimeIfNeeded`,
  Schwellwert 2023-01-01). Schlägt die Synchronisation fehl, läuft
  der TLS-Versuch trotzdem und meldet einen Zertifikatsfehler
  explizit - niemals ein stiller Fallback.

## 2. Moduswahl

Je Sender `AUTO`/`DIRECT`/`PROXY` (persistiert, s. `docs/SCPI_COMMANDS.md`):

| Konfiguriert | Ziel | Wirksam | Weg |
|---|---|---|---|
| AUTO | HTTP | `DIRECT` | Radio holt selbst (`strm s`, Autostart 3) |
| AUTO | HTTPS | `HTTPS_PROXY` | ESP32-Proxy (TLS zum Sender) |
| DIRECT | beliebig | `DIRECT` | HTTPS ohne `CanHTTPS` → Fehler 1002 |
| PROXY | HTTP | `HTTP_PROXY` | ESP32-Proxy (Auflösung trotzdem) |
| PROXY | HTTPS | `HTTPS_PROXY` | ESP32-Proxy |

Direkt bleibt bevorzugt (keine Audiodaten über den ESP32). Die
Auflösung (`docs/STREAM_RESOLVER.md`) läuft für Proxy, HTTPS und
Playlists immer zuerst; der Proxy selbst folgt zusätzlichen
Upstream-Redirects der Resolver-Session (max. 5, Schleifenschutz).

## 3. Datenpfad

```
Station ──HTTP/HTTPS──▶ ESP32-Upstream (1 Verbindung)
  → [Chunked-Decoder] → [ICY-Filter] → Ringpuffer (fest, s. §4)
  → Radio (HTTP/1.1 200, unsere Kopfzeilen, s. §5)
```

- Zustandsmaschine in `StreamProxy::poll` (nicht blockierend, bis auf
  `connect`/TLS-Handshake und den NTP-Warteversuch beim Start):
  `WaitRadio → ReadRadioReq → ConnectUp → ReadUpHeaders → Stream`,
  dazu `ReconnectWait` (3d.4) und sauberes Schließen bei
  Stop/Senderwechsel/Player-Trennung (`stop()`).
- Request an den Upstream in Messform (Host, Legacy-UA aus
  `Config.h`, `Icy-Metadata: 1`, `Connection: close`, Basic-Auth aus
  URL-Userinfo falls vorhanden). Antwortkopf max. 2 KB; Körperbytes
  aus dem Kopfsegment werden scheibenweise in die Pipeline
  übernommen (auch bei Chunked-Resten > 1 KB).
- Chunked-Transfer wird dekodiert (`HttpChunkedDecoder`, Trailer und
  Extensions werden gelesen/ignoriert); bei vollem Ringpuffer wird
  der Lesevorgang angehalten (Rückstau zum Upstream statt Wachstum).
- Schreiben an das Radio konsumiert nur geschriebene Bytes
  (`RingBuffer::peek`/`consume`, host-getestet) - Teilschreiben
  verlieren keine Audiodaten; `txBytes` zählt Geschriebenes,
  `rxBytes` Gelesenes (inkl. Kopf-/Chunk-Rahmenbytes).
- Abbruch des Upstreams mitten im Stream: eigener, begrenzter
  Reconnect im Proxy (Backoff 1/2/4/8/16 s, max. 5, danach Fehler
  1013 an den Controller, der seinerseits begrenzt retried -
  `docs/RECONNECTION.md`).

## 4. Ringpuffer und Speicher

- Größe fest aus `config::kProxyBufferBytes` (erlaubte Werte
  4096/8192/16384/32768, Default **16384**). Der Speicher wird
  **einmalig** in `StreamProxy::begin()` alloziert (Fallback
  absteigend auf 8192/4096) und bei jedem Start geleert - kein
  Wachstum, keine Allokation in der Datenpumpe.
- Getrennte Diagnosegrenzen: `PLAY:BUF?` zeigt Füllstand/Kapazität,
  `SYST:HEAP:MIN?`/`SYST:HEAP:MAXBLOCK?` den Heap-Tiefststand.
  Compile- und Laufzeitwerte: `docs/MEMORY_USAGE.md` (3d.4).
  Die 4/8/32-KB-Varianten sind Konfigurationswerte; hardware-seitig
  ist erst der Default (16 KB) vorgesehen, die übrigen Werte sind
  im Hardwaretest (3d.4) noch zu belegen oder zu verwerfen.

## 5. Kopfzeilen an das Radio

Der Proxy antwortet dem Radio mit `HTTP/1.1 200 OK` und - aus der
Upstream-Antwort übernommen bzw. aus der Auflösung - `Content-Type`,
`icy-name`, `icy-br`, `icy-genre`, `icy-description`, `icy-url`,
`icy-metaint` (soweit vorhanden), dazu `Cache-Control: no-cache` und
`Connection: close`. Ob das Radio Genre/Beschreibung anzeigt, ist
*unbelegt*; Titel/Metaint-Verhalten folgt dem Direktpfad
(`docs/ICY_METADATA.md`).

## 6. Offene Hardwarepunkte (3d.4-Matrix, TEST_REPORT §12)

HTTP/HTTPS mit MP3 und AAC über den Proxy, HTTP→HTTPS-Redirect,
≥60 min HTTPS-Dauerbetrieb, gleichzeitige Web-Bedienung, Betrieb
ohne LMS. Keine dieser Zeilen ist zum Dokumentationsstand gemessen.
