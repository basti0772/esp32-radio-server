# TOOLS – Analysewerkzeuge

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
