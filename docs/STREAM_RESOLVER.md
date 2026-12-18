# STREAM_RESOLVER – Zentrale Stream-Auflösung (Etappe 3d.1)

Stand: 2026-12-13. Module: `firmware/src/StreamResolver.{h,cpp}` (reine
Logik, host-getestet) und `fetchOnce`/`resolveStationStream` in
`firmware/src/SlimProtoServer.cpp` (Geräte-Glue, Hardwaretest offen).
Entscheidungen: D-035, D-036 in `DECISIONS.md`.

## 1. Zweck

Vor jedem Start wird die Stations-URL genau einmal zentral aufgelöst:
Redirects, Playlist-Dateien und die Zielart (MP3/AAC/HLS) werden
bestimmt, bevor entschieden wird, ob das Radio direkt spielt oder ob
der ESP32-Proxy (3d.2) die Verbindung übernimmt. Der reine Resolver
kennt kein Netzwerk und keine Arduino-APIs; das Glue füllt ihn mit
echten Antworten (Status, Location, Kopf, Playlist-Text).

## 2. Regeln (alle host-getestet, `testStreamResolver`)

- **Redirects:** `301/302/303/307/308`, relativ und absolut, gegen die
  aktuelle URL aufgelöst (`StreamUrl`), Dot-Segmente normalisiert
  (`/a/../b` → `/b`). Max. **5** Redirects je Auflösung; Schleifen
  über kanonische URL-Schlüssel (inkl. Start-URL) werden erkannt.
  Playlist-Einträge beginnen eine neue Teilauflösung (eigene
  5er-Grenze), die Gesamt-Hopzahl im Glue ist auf 8 begrenzt.
- **Playlists:** M3U und PLS (`File1…`, Titel wird übernommen),
  Körper max. **8 KB** (`kMaxPlaylistBytes`), CL- und
  Chunked-Körper werden im Glue begrenzt gelesen. Relative Einträge
  werden gegen die Playlist-URL aufgelöst. Eine Playlist, die auf
  eine Playlist zeigt, wird bis zur Hopgrenze verfolgt.
- **HLS:** `.m3u8` (Pfad oder Content-Type `application/vnd.apple.mpegurl`
  u. a.) und `#EXT-X-`-Manifeste werden erkannt und als
  **nicht unterstützt** abgelehnt (`kHlsUnsupported`, Fehlercode 1006).
- **Klassifikation:** Content-Type (ohne Parameter, klein) und
  Pfad-Endung bestimmen Art und Audioformat; unbekannte/generische
  Typen (`text/html`, `application/octet-stream` ohne Audio-Endung)
  werden abgelehnt. AAC-Erkennung und Container-Unterscheidung:
  `docs/AUDIO_FORMATS.md`.
- **Transportinfo:** `chunked`, Content-Length sowie
  `icy-metaint`/`icy-br`/`icy-name` der Zielantwort werden an der
  `ResolvedStream` festgehalten (Anzeige/Proxy, s. u.).

## 3. Ablauf auf dem Gerät

`PlaybackController::beginPlay` → bei Bedarf (PROXY-Modus, HTTPS-Ziel,
Playlist-Pfad oder bekannte Playlist-Art des Senders)
`markResolving()` → `resolveStationStream()`:

1. `ResolverSession::begin(stationsUrl)`.
2. Je Hop genau **ein** synchroner Fetch (`fetchOnce`, 10-s-Timeout je
   Phase): TLS mit CA-Bundle und vorherigem NTP-Versatz (s.
   `docs/HTTPS_PROXY.md`), HTTP mit `Icy-Metadata: 1`. Der Kopf wird
   bis 2 KB gelesen; Körperbytes, die im selben TCP-Segment
   mitkommen, werden scheibenweise in die Playlist-Lesung übernommen
   (kein Verwerfen über 1-KB-Grenzen).
3. Redirect → `onRedirect(Location)` und nächster Hop. Fehlerstatus
   (nicht 2xx) → Fehler 1003. Zeitlimit/Protokoll → 1004, nicht
   erreichbar → 1007, Zertifikat → 1012, Playlist zu groß → 1006.
4. Playlist-Antwort → Körper (≤ 8 KB) parsen, Ziel-URL neu beginnen
   (Titel merken), nächster Hop. HLS → 1006.
5. Audio-Antwort → `finish(Content-Type, metaint, icy-br, icy-name)`;
   AAC in anderem Container (MP4) wird hier als Fehler 1006
   verworfen, bevor ein Start erfolgt.

Danach übernimmt `PlaybackController::setResolvedStream()` Format,
URL, Bitrate und Effektmodus; das Glue startet direkt (`DIRECT`) oder
über den Proxy (`HTTP_PROXY`/`HTTPS_PROXY`, `docs/HTTPS_PROXY.md`).

Der Direktpfad ohne vorangehende Auflösung (AUTO + HTTP-Audio) nutzt
weiterhin die RESP-Redirect-Folge des Controllers (max. 5, gleiche
Session-Logik); ein RESP-Redirect auf HTTPS startet die Auflösung mit
Proxy neu (begrenzt, s. `docs/RECONNECTION.md`).

## 4. Grenzen (bewusst)

- Kein paralleles Auflösen mehrerer Sender, kein Voraus-Abruf.
- Der synchrone Abruf blockiert während des Starts (max. wenige
  Sekunden je Hop); währenddessen läuft keine Wiedergabe - der
  5-s-SlimProto-Heartbeat kann sich verzögern (*plausibel*, ohne
  Hardwaretest nicht bewertet).
- Cookies/Sitzungs-Token zwischen Kopf- und Zielabruf werden nicht
  gehalten; nötig ist das nur bei Servern, die jeden Abruf einzeln
  signieren - für Einmal-URLs ist der eine Fetch je Hop gewählt.
- Playlist-Formen über M3U/PLS-Hausnummern hinaus (z. B. JSON-Listen)
  werden nicht erkannt (`unbelegt`, Vertiefung nicht in 3d).
