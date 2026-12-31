# Projektstatus – ESP32 Radio Server

## 31.12.2026 · Firmware 0.17.1-stage04t

Der Standardbuild enthält die UTF-8-Korrektur für ICY-Titel und
CometD. Die Bedienung erfolgt am Radio. Der Browser-Installer und
die WLAN-Einrichtung über USB bleiben verfügbar. Der Streamingpuffer
bleibt bei 16 KiB. Der ESP32-S2 ist experimentell.

**Bekannte Einschränkung** · Beim Test auf dem klassischen ESP32
brach die Verbindung nach knapp fünf Stunden erneut ab. Die Ursache
ist offen. Eine dauerhafte Behebung der Verbindungsprobleme ist
nicht nachgewiesen. Etappe 4t bleibt in Arbeit.

[Testbericht](docs/TEST_REPORT.md) · [Speichervergleich](docs/MEMORY_USAGE.md)

### Frühere Stände

30.12.2026 · Teilauftrag 4v · 0.16.0-usb. Bestätigt · WLAN-Dialog
in docs/, beide Builds und S2-Profiltest erfolgreich. S2-Wiederöffnung
über USB und WLAN-Wiederverbindung bleiben unsicher. Siehe
[PROJECT_STATE.md](PROJECT_STATE.md) und TEST_REPORT §31.


GitHub-Ausgabe USB-WLAN · Firmware 0.16.0 · Lokale Commit-IDs beziehen sich auf die Entwicklungshistorie.

30.12.2026 · **Bestätigt** · S2 nach vollständiger Sicherung geflasht,
Hash, Boot, USB und WLAN-Anmeldung geprüft. Webtest mit TCP-Timeout,
RSSI bis −96 dBm. **Offen** · Empfang verbessern, Webtest wiederholen,
danach Wiedergabe prüfen. Siehe TEST_REPORT §30.

30.12.2026 · **Bestätigt** · Ergänzung 4s, 0.15.1-stage04s auf NodeMCU-32S
geflasht und Wiedergabe über USB wieder gestartet. Beide Builds mit
Core 4.0.0 erfolgreich. S2 nur gebaut, 624 Byte statische DRAM-Reserve.
**Offen** · Ursache der Ausfälle und automatische Wiederaufnahme am Gerät.
USB-Dauermessung seit 08:54:10 MEZ, nach 24 Stunden auf Lücken und
Trennungen prüfen (TEST_REPORT §29).

21.12.2026 · **Bestätigt** · Nach manuellem Neustart des Radios erneuter
Abbruch um 14:54:41 MEZ. Ursache weiter offen, TEST_REPORT §28.

21.12.2026 · **Bestätigt** · Abbruch um 07:18:10 MEZ. RX stand schon
vor CometD-Trennung und Schreibfehler. Auslöser offen, TEST_REPORT §28.

21.12.2026 · **Bestätigt** · Erweiterte USB-Diagnose ab 06:59:31.
Zwölf Abrufe erfolgreich bei PLAYING. Keine direkte Messung der
CometD-Latenz. Details TEST_REPORT §28, neue Datei mit -timing.csv.

21.12.2026 · **Bestätigt** · Passiver Monitor tools/watch_radio.ps1
auf COM5 gestartet. Tagesprotokolle lokal unter captures/raw, Anleitung
in docs/TOOLS.md. Kein automatischer Neustart nach Windows-Neustart.

21.12.2026 · **Bestätigt** · 4s am NodeMCU-32S mit Wiedergabe,
Kopplung, Rotation und Widerruf geprüft. Testzugang entfernt.
Zusatzauftrag S2, beide Arduino-Builds und Hostprofile bestanden.
S2-Gerätetest noch blockiert, siehe TEST_REPORT §28. Anleitung
für die beiden Ziele in firmware/README.md. Kein erneuter Flash auf COM5.

20.12.2026 · **Bestätigt** · Auf dem neuen PC ist der ESP32 an COM5
erreichbar. Der 4r-Paralleltest mit Wiedergabe ist bestanden. Später
verlor 4r den Player vor dem Flash (TEST_REPORT §27). 4s ist implementiert,
gebaut und als 0.15.0-stage04s geflasht. 33 Python-Tests und 1.879
C++-Prüfungen bestanden. Sender und Favoriten erhalten. Siehe D-072 und §28.
Die Weboberfläche bleibt eine Demo. Reale Bedienelemente folgen in 4t.

19.12.2026 · Letzte Etappe 4r, lokale Vorschau.
Firmware 0.14.0-stage04r. Öffentlich zuletzt 4i
(50e78a9). Getrennte Historien, kein Push. 4k–4p lokal nicht als eigene
Etappen dokumentiert. [Übergabe bis 4j](docs/PROJECT_STATUS_4j.md).

## Ergebnisse 4r

Gemeinsame Quellen in [web/src](web/src), Build und Testanleitung in
[web/README](web/README.md). Nur synthetische Daten, keine Steuerung.
33 Python-Tests und 1.751 C++-Prüfungen bestanden, Chrome bei 360 und
1.280 px geprüft. Arduino CLI erfolgreich, 6.862 Byte Gzip, +16 Byte
statisches RAM. D-071 und [TEST_REPORT §27](docs/TEST_REPORT.md).

ESP32 am 19.12. mit 4r geflasht, Profil und Listen erhalten. Keine IP
unter 4r und beim Vergleich mit 4j am 19.12. Nachprüfung am 20.12. siehe oben.

## Rückblick 4q

- [ROADMAP](ROADMAP.md) enthält 4q–4z. [WEB_UI](docs/WEB_UI.md) beschreibt
  Bestand, Speicher und gemeinsamen Build. [WEB_API](docs/WEB_API.md) und
  [WEB_INSTALLER](docs/WEB_INSTALLER.md) sind Entwürfe. Keine Webfunktion
  aktiviert. Keine Actions oder Pages eingerichtet.
- Neue Struktur unter web/ mit [Vertrag](web/contract.json), Tests in
  tests/test_web_contract.py. Entscheidungen D-070, Messungen in
  [TEST_REPORT §26](docs/TEST_REPORT.md), Quellen in docs/RESEARCH.md.
  STATUS.md und CHANGELOG.md aktualisiert.
- 30 Python-Tests und 1.698 C++-Prüfungen bestanden. Arduino CLI
  NodeMCU-32S, min_spiffs, 1.309.991 Byte Programm, 656.089 frei,
  89.076 Byte globale Variablen. Keine Firmwareänderung in 4q.

## Nächster Schritt nach 4s

Sicherung und S2-Flash erledigt. Gerätetest siehe §30. 4t folgt separat.

Offen bleiben Anzeige, Tasten, Speichern von Favoriten, Suche am Gerät,
HTTPS unter Last, Ausfälle, WLAN-Rückfall, parallele Browser und
Stackreserve. 4f zurückgestellt. Kein laufender Dauertest.
tools/monitor_playback.ps1 ist unversionierte Vorarbeit und bleibt lokal.

## Reproduktion in PowerShell

```powershell
python tests/run_tests.py
& ./firmware/test/run_host_tests.ps1
& ./firmware/tools/compile_arduino_cli.ps1
```

Der letzte Befehl erzeugt einen lokalen Build ohne Upload. Vorhandene
Secrets.h und lokale Binärdateien dürfen nicht veröffentlicht werden.

## 4w · 30.12.2026
[USB-Installer](docs/FLASH.md) mit getrennter Neuinstallation und
Updateprüfung. Testgrenzen siehe TEST_REPORT §32.
