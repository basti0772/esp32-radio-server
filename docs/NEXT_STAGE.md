# NEXT_STAGE – Ausblick nach Etappe 3b

Stand: 2026-12-12. **Vorschlag, noch kein Auftrag** – die nächste
Etappe wird separat beauftragt (Regel 2: eine Etappe pro Auftrag;
Titel/Kriterien dann in `ROADMAP.md` festlegen).

## Ausgangslage nach 3b (*bestätigt*)

- ESP32-Firmware kann ohne LMS einen festen Internetradio-Sender im
  Direkt-Streaming hörbar abspielen, stoppen/neustarten und die
  Lautstärke per Web/SCPI setzen (s. `docs/TEST_REPORT.md` §10).
- Senderwahl nur über Weboberfläche/SCPI; am Radio selbst gibt es
  (außer der Serverwahl) noch keine Sendersteuerung/Menüs.

## Kandidaten für die nächste Etappe (Reihenfolge offen)

1. **Minimale Radio-Bedienung:** CometD-`menustatus`/`playerstatus`
   (SlimBrowse-Stubs) so weit ergänzen, dass das Radio Play/Stop und
   Lautstärke über seine Tasten sauber an den ESP32 meldet; Sender
   am Gerät wählbar. (Derzeit: `mixer`/`play`/`stop` sind Stubs,
   s. D-029.)
2. **Kleine Senderliste + Persistenz:** wenige feste Sender
   (HTTP-MP3/AAC direkt) in `Config.h`/Flash, Auswahl per Web/SCPI;
   AAC-Direktstart zusätzlich hardware-testen (in 3b host-getestet,
   nicht hardware-ausgeführt).
3. **Fehler-/Stabilitätshärtung:** Redirect- und Fehlpfade mit echten
   Sendern hardware-testen; WLAN-DHCP-Störungen (Router) im
   WifiManager robuster abfedern (z. B. längeres Verweilen im
   Verbindungsaufbau statt 30-s-Zyklen) – nur falls gewünscht.
4. **Erst danach:** HTTPS-Proxy-Fallback (ESP32 leitet einen
   HTTPS-Stream per Ringpuffer weiter) nur bei konkretem Bedarf;
   ferner Favoriten/Menüs, OTA, eigener AP (in 3b explizit
   ausgeschlossen).

## Empfehlung

Mit (1) beginnen: ohne Radio-seitige Bedienung bleibt der ESP32-
Server ein Diagnose-/Fernsteuerungs-Prototyp. (2) direkt
mitdenken (eine Senderliste ist die natürliche Eingabe für Menüs).
