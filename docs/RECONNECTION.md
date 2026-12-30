# RECONNECTION – Fehlerzustände und begrenzte Wiederverbindung (Etappe 3d.4)

Stand: 2026-12-13. Bausteine: `PlaybackController` (reine Logik,
host-getestet), `StreamProxy::poll` (Geräte-Glue), `maybeScheduleReconnect`
in `SlimProtoServer`. Entscheidung: D-043. Hardwareverhalten offen
(TEST_REPORT §12).

## 1. Zustandssprache (Web/SCPI, erweitert)

`IDLE`, `RESOLVING`, `CONNECTING`, `BUFFERING`, `PLAYING`,
`RECONNECTING`, `STOPPED`, `ERROR`. Die interne Legacy-Form
(`START_SENT`/`FAILED`) bleibt für `PLAY:STAT?` bestehen;
`STOPPED` ersetzt nach manuellem Stopp das frühere `IDLE`.
Übergänge: RESOLVING während der Auflösung, CONNECTING bei
`strm s`/Proxy-Start, BUFFERING nach Proxy-Köpfen an das Radio
bzw. vor `STMs`, PLAYING nach `cont`/`STMs` (setzt die
Wiederverbindungszähler zurück).

## 2. Fehler (Codes 1001–1015, s. STREAMING_ARCHITECTURE §4)

| Grund | Code | Retry |
|---|---|---|
| Ungültige URL | 1001 | nein |
| HTTPS direkt ohne `CanHTTPS` | 1002 | nein |
| HTTP-Fehlerstatus | 1003 | ja |
| RESP-/Auflösungs-Zeitlimit | 1004 | ja |
| Datenkanal-Abbruch (`DSCO≠0`) | 1005 | ja |
| Format/Container/HLS/Playlist unbrauchbar | 1006 | nein |
| DNS/nicht erreichbar | 1007 | ja |
| Redirects (Limit/Schleife/ungültig) | 1008 | ja (begrenzt) |
| Player-Verbindung verloren | 1009 | nein (Sitzung weg) |
| Play ohne Player | 1010 | nein |
| TLS-Handshake-Fehler (sonstige) | 1011 | ja |
| Zertifikat abgelehnt | 1012 | **nein** (explizit gemeldet) |
| Proxy-/Upstream-Fehler | 1013 | ja |
| Puffer/Speicher | 1014 | ja |
| Wiederverbindung erschöpft | 1015 | - |

Nicht-retryfähige Fehler (1001/1002/1006/1012) planen keine
Wiederverbindung: `maybeScheduleReconnect` filtert sie zentral,
der Proxy meldet 1012 direkt als nicht retryfähig. Der Nutzer
kann jederzeit manuell neu starten (z. B. nach NTP-Sync).

## 3. Begrenzte Wiederverbindung (Controller)

Nach einem retryfähigen Fehlschlag: `RECONNECTING` mit Backoff
1 s, 2 s, 4 s, 8 s, 16 s (maximal 30 s), **höchstens 5 Versuche**
(`scheduleReconnect`, host-getestet inkl. Erschöpfung → 1015).
Danach bleibt der Zustand `ERROR` stehen, bis der Nutzer eingreift.
Abbruchbedingungen: manueller Stopp (`requestStop` → `STOPPED`),
Senderwechsel (`setStation`), Player-Trennung. Erreicht ein Versuch
`PLAYING`, werden Zähler zurückgesetzt - Begrenzung gilt also je
Ausfallfolge, nicht lebenslang.

Zusätzlich hält der Proxy während eines laufenden Streams eine
**eigene** Upstream-Wiederverbindung (Backoff 1/2/4/8/16 s, max. 5,
`kReconnectWait`): kurze Upstream-Abbrüche werden dort ohne
Radio-Neustart überbrückt. Erst deren Erschöpfung meldet Fehler
1013 an den Controller (eigene 5er-Grenze). Die Gesamtzahl der
Verbindungsaufbauten je Ausfall ist damit endlich und klein
(genau beziffert: höchstens 5 Controller-Sessions × (1 + 5)
Upstream-Verbindungen) - keine Endlosschleife.

## 4. Sauberes Beenden

- Stop/Senderwechsel/Player-Trennung schließen Upstream und Radio-
  Verbindung des Proxys (`stop()`), leeren Puffer-Reste und setzen
  den Controller auf `STOPPED`/`IDLE` - keine verwaiste Session,
  keine Wiederverbindung nach Manuellem Eingriff.
- Schlägt der `strm s`-Versand an das Radio fehl, wird eine gerade
  gestartete Proxy-Session sofort wieder beendet (kein Upstream
  ohne Radio).
- Der RESP-Timeout (10 s) gilt auch im Proxy-Start: Kommen bis
  dahin weder Radio-RESP noch Proxy-Köpfe, endet der Versuch
  kontrolliert (1004) und folgt ggf. der begrenzte Retry - ob das
  im TLS-Erstaufbau (NTP-Warten + Handshake) zu eng ist, prüft die
  Hardwarematrix (§12 TEST_REPORT).

## 5. Nicht enthalten

Kein WLAN-Reconnect-Verhalten (bestehend, 3a), kein
Speicher-Resume (Live-Streams), kein Retry bei `STMn` (Format -
deterministisch), keine Benachrichtigung des Radios über geplante
Retries außer dem Playerstatus über Web/SCPI hinaus.

## 6. Wiederkehr des Players ab 0.15.1 (4s)

**Im Code bestätigt** · Die Hauptschleife verarbeitet zunächst den
SlimProto-Ausgang und den fälligen Keepalive, danach bis zu vier
Leseblöcke vor der Proxy-Arbeit. Ohne vollständiges Eingangsframe
für 30 s und ohne wartende Bytes schließt der ESP32 den alten Socket.
Eine neue TCP-Verbindung muss weiterhin das Radio aufbauen.

War der Status beim unerwarteten Verlust PLAYING, merkt sich der
Server die HELO-Adresse nur im RAM. Meldet sich dasselbe Gerät wieder
an und ist es seit zwei Sekunden initialisiert, versucht der Server
innerhalb von 120 s ab Trennung einmal den zuletzt eingestellten
Live-Stream neu zu starten. Die üblichen Stream-Retries bleiben
getrennt. Kein automatischer Start nach ESP32-Neustart, BYE!,
Protokollfehler, Pause, Stop, Ausschalten über das Menü oder bei
anderer Gerätekennung. Ein manueller Start hebt die Vormerkung auf.
Ein Stromausfall am Radio kann wie ein Netzabbruch aussehen.

**Grenzen** · Das Verfahren repariert weder WLAN noch DHCP. Bei
fehlender Rückmeldung kann auch eine noch bestehende Sitzung nach
30 s beendet werden. DNS, TLS-Aufbau und NVS bleiben synchron.
