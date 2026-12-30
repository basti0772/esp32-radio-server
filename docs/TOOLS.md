# TOOLS – Analysewerkzeuge

## 4s · Passiver USB-Monitor · 21.12.2026

**Bestätigt** · tools/watch_radio.ps1 liest COM5 mit 115200 Baud.
Lokale Zeit mit UTC-Offset und Gerätezeit in ms. Tagesdateien unter
`captures/raw/radio-COM5-yyyyMMdd-timing.csv` ab 06:59:31 MEZ.
Die erste Datei ohne -timing hat keine Kopfzeile. Spalten sind
local_time, device_ms, event, metrics. Nur ausgewählte Ereignisse
und Messwerte. Keine Rohzeilen. last_error kann nach einem früheren
Abbruch bestehen bleiben. Für den Zeitpunkt player_disconnected und
den Disconnect-Zähler vergleichen. PLAYING belegt keinen hörbaren Ton.

status_gap markiert mehr als 5.500 ms zwischen zwei Gerätestatuszeilen.
Auch eine verlorene Logzeile kann eine Lücke verursachen. slim_write_short
meldet gesendete und erwartete Bytes. socket_closed verrät nicht,
welche Seite getrennt hat. comet_command zählt Eingänge, misst keine
Antwortzeit. http_idle_timeout kann auch einen ungenutzten Socket betreffen.

**Ab 0.15.1** · loop_gap ab 100 ms zwischen Schleifenstarts,
slim_handler ab 50 ms für die Frameverarbeitung. http_done misst
vom ersten lokalen Lesen bis zur Übergabe an TCP. Kein Nachweis
des Empfangs am Radio. slim_drain und stream_drain messen Rückstau,
slim_rx_idle die Zeit seit dem letzten vollständigen Frame.
progress zeigt die vom Player gemeldeten STMt-Werte (Spielzeit in ms
und untere 32 Bit des Bytezählers). Beide können bei Wechseln
zurückspringen. resume_attempt kennzeichnet einen Wiederanlaufversuch.

Für den 24-Stunden-Versuch den PC wach und COM5 verbunden lassen.
Die beiden Tagesdateien in zeitlicher Folge auswerten, zum Beispiel

```powershell
python tools/playback_report.py captures/raw/radio-COM5-20261230-timing.csv captures/raw/radio-COM5-20261231-timing.csv
```

**Auswertung** · longest_progress_seconds misst die längste beobachtete
Folge steigender Player-Zeitwerte bei PLAYING. Ziel mindestens 86.400 s.
Abstand zwischen zwei Fortschrittsmeldungen höchstens 15 s, zwischen
zwei Statusmeldungen höchstens 8 s. USB-Ausfälle, Neustarts,
Trennungen, Rücksprünge und Stopps unterbrechen die Folge.
status_breaks zählt auffällige Abstände, keine nachgewiesenen Ausfälle.
Ohne progress-Daten ist eine frühere Firmware damit nicht bewertbar.
Bei Wechsel oder Reset kann timer_stops_or_resets steigen.
Ein laufender Zähler belegt keinen hörbaren Ton. Ein unvollständiger
oder abgebrochener Versuch ist keine 24-Stunden-Abnahme.

Start im Projektordner mit `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/watch_radio.ps1 -Port COM5`.
Beenden durch Anlegen einer leeren Datei
`captures/raw/stop-radio-COM5-<PID>.flag`, PID aus dem letzten
monitor_started-Eintrag. Erst nach monitor_stopped COM5 anderweitig
verwenden. Bei Abmeldung oder Neustart neu starten. Kein Mitschnitt im
Ruhezustand. Wiederöffnung nach USB-Ausfall und Tageswechsel **ungetestet**.

**Stand:** 2026-12-09 · **Etappe:** 2a
**Status:** implementiert und mit synthetischen Daten getestet.

Alle Werkzeuge liegen unter `tools/`. Sie benötigen **nur Python 3**
(Standardbibliothek), keine zusätzlichen Pakete. Für Aufnahmen werden
`dumpcap`/`tshark` aus Wireshark genutzt.

| Werkzeug | Zweck | Ändernde Wirkung |
|----------|-------|------------------|
| `tools/env_check.py` | Umgebung prüfen | keine (nur lesend) |
| `tools/list_adapters.py` | Netzwerkadapter anzeigen/auswählen | keine (nur lesend) |
| `tools/capture.py` | Aufnahme starten/stoppen | startet/beendet nur eigene Prozesse |
| `tools/analyze_pcap.py` | pcap/pcapng auswerten | schreibt nur Berichtsdateien |
| `tools/make_testdata.py` | synthetische Fixtures erzeugen | schreibt nur in Zielverzeichnis |

Bibliothek: `tools/radio_tools/` mit `pcap.py` (Capture-Reader), `decode.py`
(Protokolldekoder), `analyze.py` (Auswertung/Bericht), `synthetic.py`
(Testdaten), `adapters.py`, `envcheck.py`, `capture.py`.

---

## 1. Aufruf

Python liegt auf diesem System nicht im Standard-PATH. Beispielpfad:

```powershell
$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"
& $py tools\env_check.py
```

Alle Skripte sind auch direkt aufrufbar, wenn `python` korrekt aufgelöst wird.
Ausgaben sind UTF-8; die Skripte stellen die Konsole selbst um.

---

## 2. `env_check.py`

Prüft Python, Git, Wireshark, TShark, Dumpcap, Npcap, PowerShell,
Administratorstatus und – optional – die Netzwerkadapter. Ausschließlich
lesende Abfragen.

```powershell
& $py tools\env_check.py
& $py tools\env_check.py --json --save tests\_generated\env_check.json
& $py tools\env_check.py --no-adapters --strict
```

| Option | Bedeutung |
|--------|-----------|
| `--json` | JSON statt Text |
| `--no-adapters` | Adapterabfrage überspringen |
| `--strict` | Exitcode 2, wenn Capture-Voraussetzungen fehlen |
| `--save PFAD` | Ergebnis zusätzlich als JSON speichern |

Exitcodes: `0` = Bericht erzeugt, `2` = `--strict` und Capture fehlt.

---

## 3. `list_adapters.py`

Listet Adapter mit ifIndex, Typ (`ethernet`/`wifi`/`bluetooth`/`other`),
Status, Linkgeschwindigkeit, MAC, IPv4, Gateway und Interface-GUID. Die
Zuordnung erfolgt über `InterfaceDescription`/`MediaType`, nicht über den
(lokalisierten) Anzeigenamen.

```powershell
& $py tools\list_adapters.py
& $py tools\list_adapters.py --kind ethernet
& $py tools\list_adapters.py --kind ethernet --up
& $py tools\list_adapters.py --kind ethernet --wait 30 --index-only
& $py tools\list_adapters.py --json
```

| Option | Bedeutung |
|--------|-----------|
| `--kind` | `any`, `ethernet`, `wifi`, `bluetooth`, `other` |
| `--up` | nur Adapter mit Status `Up` |
| `--wait SEKUNDEN` | lesend warten, bis ein Adapter Up ist |
| `--index-only` | nur ifIndex ausgeben (für Skripte) |
| `--select` | ausgewählten Adapter als JSON |
| `--json` | Liste als JSON |

Exitcodes: `0` = gefunden, `2` = Abfragefehler, `3` = kein passender Adapter.

**Hinweis:** Der ifIndex ist nur für Windows-Abfragen geeignet. Für
`dumpcap`/`tshark` wird die Interface-GUID verwendet (siehe `capture.py`).

---

## 4. `capture.py`

Steuert `dumpcap` (Standard) oder `tshark`. Ausgabedateien müssen innerhalb
von `captures/` liegen. Der Prozess wird über eine Zustandsdatei
(`captures/.capture_state.json`) verwaltet; beim Stoppen wird geprüft, dass die
PID tatsächlich zu `dumpcap.exe`/`tshark.exe` gehört.

```powershell
& $py tools\capture.py check
& $py tools\capture.py start --adapter-index 17 --duration 120
& $py tools\capture.py start --adapter-index 17 --filter "host 198.51.100.50" --dry-run
& $py tools\capture.py status
& $py tools\capture.py stop
```

| Unterbefehl | Bedeutung |
|-------------|-----------|
| `check` | dumpcap/tshark/Npcap und Zielverzeichnis prüfen |
| `start` | Aufnahme starten (`--adapter-index`, `--filter`, `--duration`, `--tool`, `--dry-run`, `--force`) |
| `status` | Zustand, PID, Dateigröße |
| `stop` | Aufnahme beenden (`--force` für hartes Beenden) |

Exitcodes: `0` = ok, `2` = Fehler (z. B. Npcap fehlt, Adapter nicht Up).

**Ohne Npcap ist keine Aufnahme möglich.** `dumpcap` bricht dann mit
`Unable to load Npcap (wpcap.dll)` ab. Die Installation von Npcap ist eine
zustimmungspflichtige Aktion (AGENTS-Regel 17).

**Filter:** BPF-Syntax, z. B.
`host 198.51.100.50 and (port 3483 or port 9000)`.
Der Filter wird unverändert an dumpcap übergeben; es findet keine
Interpolation statt.

---

## 5. `analyze_pcap.py`

Liest pcap und pcapng (auch mehrere Sections/Interfaces) und erzeugt einen
Markdown- und/oder JSON-Bericht.

```powershell
& $py tools\analyze_pcap.py captures\radio.pcapng `
    --md captures\radio_report.md `
    --json-out captures\radio_report.json `
    --redact
```

| Option | Bedeutung |
|--------|-----------|
| `--md PFAD` | Markdown-Bericht schreiben |
| `--json-out PFAD` | JSON-Bericht schreiben |
| `--stdout` | Markdown auf der Konsole ausgeben |
| `--redact` | IP-/MAC-Adressen durch stabile Pseudonyme ersetzen |
| `--max-rows N` | Zeilenlimit pro Tabelle (Standard 100) |
| `--quiet` | keine Zusammenfassung |
| `--fail-on-anomaly` | Exitcode 4 bei Auffälligkeiten |

Exitcodes: `0` = ok, `2` = Datei nicht lesbar, `4` = Auffälligkeiten bei
`--fail-on-anomaly`.

### Erkannte Protokolle

- **Ethernet** inkl. VLAN-Tags; **IPv4/IPv6**; **TCP/UDP**.
- **DHCP** (Ports 67/68): DISCOVER/OFFER/REQUEST/ACK/NAK, Client-MAC,
  Hostname, yiaddr, Server-ID, Lease, Subnetz, Router, DNS.
- **DNS** (Port 53): Fragen, Antworten, RCODE (u. a. NXDOMAIN), Antwortzeiten,
  Namenskompression.
- **HTTP** (Klartext): Methode, Ziel, Host, User-Agent, Status, Server.
- **TLS**: ClientHello (SNI, ALPN, Version), ServerHello (Cipher, Version),
  Alerts. **Keine Entschlüsselung.**
- **SlimProto-Discovery**: UDP 3483 wird als Flow erfasst; die TLV-Auswertung
  erfolgt in Etappe 3.
- **Flows und Server**: Aggregation nach Endpunkt, Port, Protokoll,
  Hostnamen aus DNS/HTTP/SNI; erkennt RST, Timeout, Midstream.

### Bekannte Grenzen

- Keine TCP-Reassemblierung: HTTP-Header über mehrere Segmente werden
  möglicherweise nicht vollständig erkannt.
- Keine TLS-Entschlüsselung; nur Handshake-Metadaten.
- Keine Aussage über nicht mitgeschnittene Pakete.
- DHCP/DNS nur über Standardports.
- Nur Linktypen Ethernet (1) und Raw IP (101); andere werden gezählt, aber
  nicht dekodiert.
- IPv4-Fragmente werden für die Protokollauswertung übersprungen.

---

## 6. `make_testdata.py`

Erzeugt synthetische Fixtures in `tests/fixtures/synthetic/`:
`*.pcap`, `*.pcapng`, Sidecar-JSON und `README.md`.

```powershell
& $py tools\make_testdata.py --force
& $py tools\make_testdata.py --outdir tests\_generated\fixtures --json
```

| Option | Bedeutung |
|--------|-----------|
| `--outdir PFAD` | Zielverzeichnis |
| `--force` | vorhandene Dateien überschreiben |
| `--json` | Pfade als JSON |

Die Daten enthalten DHCP DORA, DNS inkl. NXDOMAIN, HTTP 200/404,
TLS-ClientHello mit SNI, RST, Timeout und einen UDP-Discovery-Austausch.
Alle Adressen liegen in den Dokumentationsnetzen (RFC 5737), alle MACs sind
lokal verwaltet (`02:...`). Dateiname, Sidecar und pcapng-Kommentar markieren
die Daten als **synthetisch**. Sie sind **kein** Nachweis für reales
Geräteverhalten.

---

## 7. Tests

```powershell
& $py tests\run_tests.py
```

Erzeugt die Fixtures neu und führt alle `unittest`-Tests aus
(`tests/test_pcap.py`, `test_decode.py`, `test_analysis.py`, `test_cli.py`).
Ergebnis siehe `docs/TEST_REPORT.md`.

---

## 8. Datenschutz und Sicherheit

- Roh-Mitschnitte bleiben in `captures/` und sind per `.gitignore`
  ausgeschlossen.
- Für Dokumente und Weitergabe `--redact` verwenden.
- Keine Aufzeichnung fremder Netze oder Geräte.
- Keine Änderung an Adaptern, Routing, Firewall oder VPN durch die Werkzeuge.
- `capture.py` beendet nur Prozesse, deren PID es selbst angelegt hat.
