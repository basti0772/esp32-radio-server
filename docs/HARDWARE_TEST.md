# HARDWARE_TEST – Hardwaretest-Ablauf und -Ergebnisse

Stand: 2026-12-12 (Etappe 3b). Der **erste** Anschluss des Radios
erfolgt ausschließlich nach `docs/FIRST_HARDWARE_CONNECTION.md`
(Regel 30); diese Datei beschreibt die Wiedergabe-Tests der Etappe 3b.
Firmware des Radios (7.7.3 r16676) bleibt unverändert: kein Flashen,
kein Factory-Reset durch uns, kein Firmware-Update annehmen.

## 1. Voraussetzungen (vor jedem Lauf prüfen)

1. ESP32-Board per USB an COM4, Firmware geflasht (nur nach
   ausdrücklicher Freigabe des Nutzers).
2. ESP32 im Heim-WLAN mit IP (`NET:IP?` ≠ `0.0.0.0`); Radio im selben
   WLAN; am Radio `ESP32 Radio Server` gewählt (nicht PC-LMS).
3. Für den Finaltest: LMS ausgeschaltet/ausgeschlossen.
4. Serien-Mitschnitt (115200 Baud) läuft, bevor gestartet wird.

Umfeldstörung (*bestätigt* in 3a und 3b): Der Router-DHCP kann hängen
(ESP32/Radio assoziieren, erhalten keine IP). Abhilfe ist ein
Router-Neustart durch den Nutzer; Adressen/Netzänderungen durch uns
erfolgen nicht. Das Radio kann auch mit einer Link-Local-IP
(169.254.x.x, APIPA) statt einer DHCP-IP im WLAN hängen – dann ist
SlimProto erreichbar, die Internetstation aber nicht (Start endet
mit `DSCO` Grund 2, s. TEST_REPORT §10.4). Vor jedem Start prüfen:
Radio-IP muss eine reguläre Heimnetz-IP (z. B. aus dem privaten WLAN-Subnetz) sein.

## 2. Ablauf Etappe 3b (2026-12-12 ausgeführt)

| # | Schritt | Ergebnis |
|---|---------|----------|
| 1 | Kompilieren (`firmware/tools/compile_arduino_cli.ps1`) | ✅ 1.039.709 Bytes (79 %), Globals 69.248 (21 %) |
| 2 | Board anschließen, Flash auf COM4 (Freigabe erteilt) | ✅ esptool `Hash of data verified` |
| 3 | Boot + WLAN + SCPI-Basis (`*IDN?`, `NET:IP?`, `SYST:HEAP?`, `PLAY:URL?`) | ⚠️ SCPI korrekt, WLAN zunächst ohne IP (Router-DHCP hing, s. oben); nach Router-Neustart und WLAN-Neuanmeldung des Radios durch den Nutzer (kein Firmware-Eingriff) IP erhalten (`<ESP32-IP>`, RSSI ≈ −58 dBm) |
| 4 | Radio: `ESP32 Radio Server` wählen | ✅ SlimProto verbunden (`PLAY:CONN?` = 1) |
| 5 | Weboberfläche `GET /` öffnen (Status/Steuerung) | ✅ alle Statusfelder; Aktionen Play/Stop/Volume per Web (Finaltest §10.4 in `docs/TEST_REPORT.md`) |
| 6 | Sender starten (SCPI `PLAY:START` und Web-UI `action=play`) | ✅ `strm q` + `strm s` → `RESP` 200 (729 Byte) → `cont` → `STMs`, Zustand `PLAYING` (beide Wege) |
| 7 | Hörbarkeit bestätigen (Nutzer am Radio) | ✅ hörbar gespielt, SCPI- und Web-Start (Nutzerbestätigungen 2026-12-12) |
| 8 | ≥15 min durchgehend spielen lassen, Mitschnitt auswerten | ✅ ≈16,4 min `PLAYING` ohne DSCO/STMu/STMn; danach Radio-seitige Trennung (s. TEST_REPORT §10.3) |
| 9 | Stop/Restart/Lautstärke testen | ✅ Stop → `IDLE` still; Neustart per SCPI/Web hörbar; Lautstärke 85/20-30/50 hörbar (Gain-Logs) |
| 10 | Disconnect/Reconnect (Serverwahl/Radio-WLAN) | ✅ mehrfach beobachtet; ESP32 bildet Trennungen als Fehler 1009/1010 ab, Wiederverbindung nach Nutzer-WLAN/Serverwahl spielt erneut (Details §10.4) |

## 3. Nicht ohne Freigabe

Flashen, Router-/Netzänderungen, Aktionen am Radio über das reine
Serverwählen hinaus (insbesondere keine Werks- oder
Firmware-Aktionen) sowie Softwareinstallationen erfolgen nur nach
ausdrücklicher Zustimmung. Roh-Logs bleiben lokal in `%TEMP%` bzw.
`captures/` (nicht versioniert); in Dokumenten nur redigierte
Auszüge.
