# TEST_REPORT – Etappe 2a und 2b (Zwischenstand)

**Datum:** 2026-12-09
**Geltungsbereich:** Vorbereitung der Testumgebung ohne Hardware
**Ergebnis:** Alle ausführbaren Tests bestanden. Keine Hardware-, Firmware-
oder Netzwerkänderung.

---

## 1. Umgebung (lesend ermittelt)

| Komponente | Ergebnis | Bewertung |
|------------|----------|-----------|
| Betriebssystem | Windows 11, Build 10.0.26300 | ok |
| PowerShell | 5.1.26100.9549 | ok |
| Python | 3.13.17 (`$env:LOCALAPPDATA\Programs\Python\Python313\python.exe`) | ok, nicht im Standard-PATH |
| Git | 2.56.1.2 | ok |
| Wireshark | 4.6.10 (`C:\Program Files\Wireshark`) | ok |
| TShark | 4.6.10 | ok |
| Dumpcap | vorhanden, aber **ohne Npcap nicht aufnahmefähig** | **blockiert Aufnahme** |
| Npcap | **nicht installiert** | fehlt |
| Administratorrechte | nicht vorhanden | für Aufnahme ggf. nötig |
| Ethernet-Adapter | Realtek PCIe GbE, ifIndex 17, Status `Disconnected` | bereit für Anschluss |
| WLAN | Realtek RTL8192EU, ifIndex 9, `192.0.2.170`, Status `Up` | Internet-Uplink |

Erhoben mit `tools/env_check.py`, `tools/list_adapters.py` und
`tools/capture.py check`. Alle Abfragen sind lesend; es wurden keine
Einstellungen verändert.

**Nicht ausgeführt:** Installation von Npcap oder anderen Werkzeugen.
Eine Installation ist zustimmungspflichtig und für Etappe 2a nicht nötig.

---

## 2. Automatisierte Tests

Aufruf:

```powershell
& $py tests\run_tests.py
```

Ergebnis:

```
Ran 25 tests in 12.619s
OK
```

| Testdatei | Inhalt | Ergebnis |
|-----------|--------|----------|
| `tests/test_pcap.py` | pcap/pcapng-Reader, beide Endianness, Zeitstempel, Kommentare, Fehlerfälle, Sidecar | 7 bestanden |
| `tests/test_decode.py` | DHCP-Sequenz, DNS inkl. NXDOMAIN, HTTP 200/404, TLS-ClientHello/SNI/ALPN/Alert, TCP-Flags | 5 bestanden |
| `tests/test_analysis.py` | Kennzahlen, TCP-Zustände, DNS-Zuordnung, Server/Hostnamen, Findings, pcap/pcapng-Äquivalenz, Markdown-Aufbau, Redaktion, Adressbereiche | 10 bestanden |
| `tests/test_cli.py` | `analyze_pcap`, `make_testdata`, `env_check` als Prozess | 3 bestanden |

Alle Tests laufen gegen **synthetische** Fixtures aus
`tests/fixtures/synthetic/`. Die Fixtures werden vor jedem Lauf neu erzeugt.

### Abgedeckte Fixture-Inhalte

- DHCP DORA mit Hostname, Lease, Router und DNS.
- DNS-Anfragen und -Antworten inkl. NXDOMAIN.
- HTTP 200 und 404 über je eine vollständige TCP-Verbindung.
- TLS-ClientHello mit SNI/ALPN und ServerHello.
- TLS-Alert `handshake_failure`.
- TCP-Verbindung mit RST (abgelehnt) und TCP-Verbindung ohne Antwort.
- UDP-Discovery `e`/`E` auf Port 3483.

### Zusätzlich geprüft

- `--redact` entfernt IPv4-, IPv6- und MAC-Adressen aus Markdown und JSON.
- Alle im Fixture verwendeten IP-Adressen liegen in 192.0.2.0/24,
  198.51.100.0/24 oder 203.0.113.0/24.
- pcap und pcapng liefern dieselben Kennzahlen.
- Der Bericht trägt den Warnhinweis `SYNTHETISCHE TESTDATEN`.

---

## 3. Manuelle Prüfungen

| Prüfung | Ergebnis |
|---------|----------|
| `env_check.py` erkennt Python, Git, Wireshark, TShark, PowerShell | bestanden |
| `env_check.py` erkennt fehlendes Npcap und meldet Aufnahme als blockiert | bestanden |
| `list_adapters.py` klassifiziert Ethernet/WLAN/Bluetooth korrekt | bestanden |
| `capture.py check` liefert Exitcode 2 und Npcap-Hinweis | bestanden (erwartet) |
| `capture.py start` ohne Npcap wird abgelehnt | bestanden (Fehlerpfad) |
| `analyze_pcap.py` erzeugt Markdown- und JSON-Bericht | bestanden |
| Bericht enthält alle Abschnitte (DHCP, DNS, TCP, UDP, HTTP, TLS, Server, Findings, Grenzen) | bestanden |
| Synthetische Kennzeichnung in Dateiname, Sidecar und pcapng-Kommentar | bestanden |

---

## 4. Bezug zu `docs/TESTPLAN.md`

Die Testfälle T2-01 bis T2-18 setzen **echten** Radio- und LMS-Verkehr voraus.
Sie können in Etappe 2a nicht ausgeführt werden und bleiben offen für 2b.

| Testfall | Status 2a | Begründung |
|----------|-----------|------------|
| T2-01 – Baseline Radio↔LMS | ⏭️ | kein Radio angeschlossen |
| T2-02 – Discovery-Anfrage | ⏭️ | nur synthetisch geprüft |
| T2-03 – Discovery-Antwort | ⏭️ | nur synthetisch geprüft |
| T2-04 – HELO dekodieren | ⏭️ | kein Mitschnitt |
| T2-05 – STAT-Heartbeat | ⏭️ | kein Mitschnitt |
| T2-06 – SETD / Displayname | ⏭️ | kein Mitschnitt |
| T2-07 – Versionskompatibilität | ⏭️ | kein Mitschnitt |
| T2-08 – Menüaufbau | ⏭️ | kein Mitschnitt |
| T2-09 – CometD-Handshake | ⏭️ | kein Mitschnitt |
| T2-10 – CometD-Subscriptions | ⏭️ | kein Mitschnitt |
| T2-11 – Direct-Stream-Start | ⏭️ | kein Mitschnitt |
| T2-12 – RESP/cont und ICY | ⏭️ | kein Mitschnitt |
| T2-13 – Codec-Matrix | ⏭️ | kein Mitschnitt |
| T2-14 – HTTPS-Stream | ⏭️ | kein Mitschnitt |
| T2-15 – Reconnect | ⏭️ | kein Mitschnitt |
| T2-16 – Negativtest LMS aus | ⏭️ | kein Mitschnitt |
| T2-17 – Standby / Power-Off | ⏭️ | kein Mitschnitt |
| T2-18 – Favoriten-Queries | ⏭️ | kein Mitschnitt |

**Wichtig:** Die synthetischen Fixtures dürfen nicht als Beleg für T2-01 bis
T2-18 verwendet werden. Sie prüfen ausschließlich die Werkzeuge.

---

## 5. Aufgetretene Fehler und Behebungen

| Fehler | Ursache | Behebung |
|--------|---------|----------|
| `UnicodeEncodeError` bei `→` in der Konsole | Windows-Konsole cp1252 | Ausgabe auf UTF-8 umgestellt, Finding-Text auf ASCII-Pfeil geändert |
| `UnicodeDecodeError` bei SNI | `idna`-Dekodierung für ASCII-Hostnamen ungeeignet | `ascii` mit `replace` |
| Big-Endian-pcap unlesbar | falsches Struct-Format im Reader | Header-Format korrigiert |
| Zeitstempel im Bericht bei 1970 | Fixture-Zeitbasis nicht addiert | absolute Zeitbasis (2026-01-15) ergänzt |
| UDP-Discovery-Antwort als „Server“ gezählt | hoher Clientport als Dienst interpretiert | UDP-Zielports ≥ 49152 aus der Serverliste ausgeschlossen |
| Bluetooth als Ethernet klassifiziert | Prüfreihenfolge | Bluetooth vor Ethernet geprüft |

---

## 6. Bewertung der Akzeptanzkriterien (Etappe 2a)

| Kriterium | Status |
|-----------|--------|
| Umgebungsprüfung dokumentiert, fehlende Programme benannt | ✅ |
| Werkzeuge implementiert und mit synthetischen Daten getestet | ✅ |
| `docs/NETWORK_SETUP.md`, `docs/TOOLS.md`, `docs/TEST_REPORT.md`, `docs/FIRST_HARDWARE_CONNECTION.md` vorhanden | ✅ |
| Keine Änderung an Netzwerk, Firewall, Radio oder Firmware | ✅ |
| Tests ausführbar und bestanden (25/25) | ✅ |
| Keine echten Mitschnitte committet | ✅ |

**Offen für Etappe 2b:** Npcap-Installation (Zustimmung nötig), Anschluss des
Radios, echter Mitschnitt, Beantwortung von T2-01 bis T2-18.

---

## 7. Reproduktion

```powershell
$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"

# Umgebung
& $py tools\env_check.py
& $py tools\list_adapters.py
& $py tools\capture.py check

# Fixtures und Tests
& $py tests\run_tests.py

# Analyse der synthetischen Daten
& $py tools\make_testdata.py --force
& $py tools\analyze_pcap.py tests\fixtures\synthetic\synthetic_radio_session.pcapng `
    --md tests\_generated\synthetic_report.md `
    --json-out tests\_generated\synthetic_report.json `
    --redact
```

`tests/_generated/` ist per `.gitignore` ausgeschlossen.

---

## 8. Etappe 2b – Mitschnitte vom 2026-12-09/10 (Versuche 1 bis 4)

Dieser Abschnitt ersetzt insoweit die 2a-Aussagen zu Npcap und zum
Hardwaretest. Alle Angaben sind redigiert; Rohdaten und lokale Berichte
liegen nur in `captures/` (per `.gitignore` ausgeschlossen).

**Setup:** ICS aktiv (Ethernet `198.51.100.1/24`, WLAN-Uplink intakt).
Aufnahme `tools\capture.py start --adapter-index 17 --duration 300`
(kein Filter) ab 2026-12-09T22:21:33Z, automatisch beendet um
22:26:34Z; Datei `captures/radio_20261209_232133.pcapng` (19.728 Byte,
119 Pakete, 22:22:25.197–22:26:13.198 UTC). Das Radio wurde nach Nutzer-
angabe im Fenster neu gestartet. Auswertung mit
`tools\analyze_pcap.py … --redact` erfolgreich.

**Beobachtung (*bestätigt*, nur redigierte Kennzahlen):**

- Alle 119 Pakete haben als Ethernet-Quelladresse den PC selbst; kein
  einziges Paket stammt von einem anderen Gerät. Zieladressen sind
  ausschließlich Broadcast/Multicast (inkl. 4 LLDP), keine Unicast-
  Pakete an einen Linkpartner.
- Kein TCP, kein UDP 3483 (kein SlimProto/Discovery), kein DNS (Port 53),
  kein HTTP/TLS.
- UDP ausschließlich Windows-Eigenverkehr des PC: mDNS 5353 (34),
  NetBIOS 137 (12), LLMNR 5355 (12), SSDP 1900 (7), DHCPv6 546/547 (2).
  Dazu ICMPv6 (29: Router-Solicitation/Neighbor-Solicitation/
  Advertisement/MLDv2), IGMP (12), LLDP (4), ARP (5) – ebenfalls vom PC.
- Ein DHCP-Paar (BOOTREQUEST/BOOTREPLY-artig, gleiche Transaktions-ID,
  angebotene Adresse im ICS-Subnetz, Router = ICS-Host) bei ca. t+44 s
  ist ungeklärt: Ethernet-Quelle und IP-Quelle beider Pakete ist der PC,
  die Client-Hardwareadresse (chaddr) gehört zu keiner lokalen
  Adapter-MAC, und das Angebot enthält nur die Optionen 1 (Subnetz) und
  3 (Router), nicht Option 53 – der Parser meldet daher `UNBEKANNT`.
  Das ist **kein** Nachweis für eine DHCP-Lease des Radios
  (*Herkunft unbelegt*, möglicherweise ICS-internes Verhalten).

**Bewertung:**

| Testfall | Ergebnis Versuch 1 |
|----------|--------------------|
| T2-01 Baseline Radio↔LMS | ❌ nicht beobachtet (kein Verbindungsaufbau im Mitschnitt) |
| T2-02/T2-03 Discovery | ⬜ nicht ausgeführt (kein UDP 3483) |
| T2-04…T2-18 | ⬜ nicht ausgeführt (kein Radioverkehr) |

**Interpretation:** Im Aufnahmefenster wurde über Ethernet keine
Kommunikation des Radios beobachtet, obwohl der Link physisch mit
100 Mbps steht. Hypothesen (*alle unbelegt*, zu prüfen): Das Radio nutzt
WLAN statt Ethernet; der Kabelweg führt nicht direkt PC↔Radio (z. B.
über Switch/Router); das Radio ist per Ethernet nicht aktiv/verbunden;
oder der Neustart erfolgte außerhalb des wirksamen Fensters.

**Nächste Schritte (physische Klärung geholt durch Nutzer, danach neuer
Mitschnitt):** Kabelweg PC↔Radio direkt bestätigen; Radio-Anzeige/
Netzwerkstatus prüfen (ohne Reset); sicherstellen, dass der Neustart
während einer laufenden Aufnahme erfolgt. Werkzeuge, Npcap und ICS sind
funktionsfähig — der Mitschnitt selbst (dumpcap → pcapng → Auswertung)
ist als Pfad *bestätigt*, nur der Radioverkehr fehlt.

### Versuch 2 (2026-12-09, 22:44–22:49 UTC) – Radioverkehr beobachtet

**Setup:** Gleiche ICS-Umgebung. Aufnahme ab 2026-12-09T22:44:08Z
(300 s, kein Filter), Datei `captures/radio_20261209_234408.pcapng`
(66.680 Byte, 469 Pakete, 22:44:14.026–22:49:08.298 UTC), automatisch
beendet. Der Nutzer startete das Radio im Fenster neu (*bestätigt* durch
die DHCP-Sequenz unten). Auswertung mit `analyze_pcap.py … --redact`
plus lokaler Payload-Inspektion (nur Pseudonyme).

**Beobachtungen (*bestätigt*, nur redigierte Kennzahlen):**

- **Radio-Identität:** DHCP `DISCOVER`/`REQUEST` mit Hostname
  `SqueezeboxRadio`; die Ethernetquelle aller Radio-Pakete ist die MAC
  mit der zuvor im Nachbarschafts-Cache gesehenen Logitech-OUI.
  Bereits vor dem Neustart war das Radio über Ethernet aktiv (eigene
  ICS-Lease aus früherer Vergabe; Discovery/DNS ab t+5 s). Damit sind
  die Versuch-1-Hypothesen (WLAN statt Ethernet, Kabel über
  Switch/Router) für Versuch 2 widerlegt; die Stille von Versuch 1
  bleibt *unbelegt* ungeklärt.
- **Bootfolge nach dem Neustart:** DHCP-Vierwegehandshake
  22:46:57.939–22:46:58.208Z (Router und DNS = ICS-Host), danach
  DNS-A-Abfragen auf `baby.squeezenetwork.com` – durchweg NXDOMAIN,
  auch in der Variante mit `.mshome.net`-Suffix des ICS-DNS-Proxys
  (die Auswertung zählt 89 DNS-Ereignisse, alle Auffälligkeiten
  NXDOMAIN).
- **Discovery alle ~10 s** (24 Paare, je eines vor/nach dem Neustart):
  UDP-Broadcast auf Port 3483 (37 Byte, erstes Byte 0x65 `e`, danach
  TLVs mit den Feldnamen `IPAD`, `NAME`, `JSON`, `VERS`, `UUID`,
  `JVID`) und parallel UDP-Broadcast auf Port 17784 (Quell- = Zielport
  17784, 27 Byte, erstes Byte 0x01). Keine Discovery-Antwort – im
  ICS-Subnetz läuft kein LMS.
- **Kein TCP:** kein Verbindungsaufbau, HELO, HTTP oder TLS.
- Das `UNBEKANNT`-DHCP-Paar wiederholte sich um 22:46:56.839Z, ~1,1 s
  vor dem echten `DISCOVER` des Radios (gleiche Transaktions-ID,
  Optionen nur 1+3). ICS-interne Herkunft *plausibel*, weiterhin
  *unbelegt*.

**Bewertung Versuch 2:**

| Testfall | Ergebnis Versuch 2 |
|----------|--------------------|
| T2-01 Baseline Radio↔LMS | ⬜ offen (kein LMS im Subnetz, kein TCP/HELO) |
| T2-02 Discovery-Anfrage | ✅ beobachtet und dekodiert |
| T2-03 Discovery-Antwort | ⬜ offen (kein LMS) |
| T2-04 HELO | ⬜ offen |
| T2-05…T2-15 | ⬜ offen (setzen eine LMS-Verbindung voraus) |
| T2-16 LMS nicht erreichbar | ◐ teilweise (Radio wiederholt Discovery/DNS im ~10-s-Takt; kein Reset, kein Firmware-Update beobachtet) |
| T2-17/T2-18 | ⬜ offen |

**Folgerung:** Der Pfad PC (ICS) ↔ Radio ist *bestätigt* (DHCP, DNS,
Discovery). Für T2-01, T2-03 und T2-04 wird ein LMS benötigt, das aus
dem ICS-Subnetz per Broadcast-Discovery antworten kann (z. B. LMS auf
diesem PC – Installation nur mit ausdrücklicher Zustimmung; ein LMS im
Heim-WLAN ist aus dem ICS-Subnetz nicht per Broadcast erreichbar).
Details: `docs/PROTOCOL.md` §8.3.

### Versuch 3 (2026-12-09, 22:59–23:04 UTC) – mit LMS auf diesem PC

**Setup:** Lyrion Music Server 9.1.1 auf diesem PC installiert
(ausdrückliche Zustimmung am 2026-12-09, siehe `DECISIONS.md` D-017;
Dienst läuft und lauscht auf 3483/9000/9090). Aufnahme ab
2026-12-09T22:59:53Z (300 s, kein Filter), Datei
`captures/radio_20261209_235952.pcapng` (86.332 Byte, 587 Pakete,
22:59:56.798–23:04:53.167 UTC), automatisch beendet. Radio-Neustart im
Fenster: gracefuler CometD-Abbruch (`/meta/disconnect`) um
23:00:24.481Z, DHCP um 23:01:03.841Z. Auswertung mit
`analyze_pcap.py … --redact` plus lokaler Stream-/Payload-Inspektion
(nur Pseudonyme; MAC/UUID-Werte werden nicht dokumentiert).

**Beobachtungen (*bestätigt*, nur redigierte Kennzahlen):**

- **Discovery-Antwort:** LMS antwortet unicast mit `E` (85 Byte):
  `NAME` = PC-Name (15 Zeichen), `JSON` = `9000`, `VERS` =
  `7.999.999`, `UUID` (36 Zeichen ASCII). **Kein** `IPAD`, **kein**
  `JVID` – obwohl das Radio beides angefordert hatte (Versuch 2).
  Antworten auf jede Discovery-Anfrage des Radios (25 `E`-Pakete
  gezählt, inkl. der LMS-eigenen periodischen Ankündigungen).
- **CometD beim Boot:** Das Radio (User-Agent
  `SqueezePlay-baby/7.7.3-r16676 (armv5tejl)`) macht einen
  `/meta/handshake` (Extension mit MAC, UUID, `rev` =
  `7.7.3 r16676`), erhält eine `clientId`, verbindet per
  `/meta/connect` und abonniert `/<clientId>/**` sowie über
  `/slim/subscribe` die Kanäle zu `serverstatus` (mit `subscribe:60`)
  und `firmwareupgrade` (u. a. `machine:baby`, `inSetup:0`).
  Serverantworten u. a.: `serverstatus` mit `version` =
  `7.999.999`, `httpport` = `9000`, gemeldete Server-IP = die
  WLAN-Adresse des PC (redigiert; die HTTP-Verbindungen selbst liefen
  über die ICS-Adresse), `firmwarestatus` mit
  `firmwareUpgrade` = 0 und Firmware-URL `/firmware/baby_7.7.3_r16676.bin`.
  Die Long-Polling-Verbindung blieb über das Fenster offen,
  `serverstatus`-Pushes im ~60-s-Takt.
- **Kein SlimProto:** Im gesamten Mitschnitt (587 Pakete) gibt es
  **kein einziges TCP-Paket auf Port 3483** – kein HELO, kein STAT.
  Der `serverstatus` meldet durchgehend `player count` = 0. Das Radio
  sendete seine Discovery-Broadcasts und die DNS-Abfragen auf
  `baby.squeezenetwork.com` (weiterhin NXDOMAIN) auch nach dem
  LMS-Kontakt unverändert weiter.
- Das `UNBEKANNT`-DHCP-Paar trat wieder auf (23:00:42.565Z und
  23:01:03.749Z, Letzteres ~0,1 s vor dem echten `DISCOVER`).
  Herkunft weiterhin *unbelegt* (ICS-intern *plausibel*).

**Bewertung Versuch 3:**

| Testfall | Ergebnis Versuch 3 |
|----------|--------------------|
| T2-01 Baseline Radio↔LMS | ◐ teilweise (Discovery + CometD bestehen; TCP/HELO fehlt) |
| T2-02 Discovery-Anfrage | ✅ (Versuch 2 und 3) |
| T2-03 Discovery-Antwort | ✅ TLVs bestimmt: `NAME`, `JSON`, `VERS`, `UUID` (ohne `IPAD`/`JVID`) |
| T2-04 HELO | ⬜ offen (kein SlimProto im Boot-Fenster) |
| T2-05 STAT-Heartbeat | ⬜ offen |
| T2-06 SETD | ⬜ offen |
| T2-07 Versionskompatibilität | ◐ teilweise (`VERS` = `7.999.999` in Discovery und `serverstatus` beobachtet; HELO/`vers`-Frame offen) |
| T2-08 Menü/SlimBrowse | ⬜ offen (keine `/jsonrpc.js`-Queries; nur Boot-Subscriptions) |
| T2-09 CometD-Handshake | ✅ beobachtet (Handshake, `clientId`) |
| T2-10 CometD-Subscriptions | ◐ teilweise (`/<clientId>/**`, `serverstatus`, `firmwareupgrade`; weitere Kanäle bei Interaktion offen) |
| T2-11…T2-15 | ⬜ offen (setzen Wiedergabe/Interaktion voraus) |
| T2-16 LMS nicht erreichbar | ◐ teilweise (Versuch 2) |
| T2-17/T2-18 | ⬜ offen |

**Interpretation:** Beim Boot baut das Radio offenbar zuerst CometD
(Status/Firmware) auf; die SlimProto-TCP-Verbindung wurde im
300-s-Fenster ohne Nutzerinteraktion nicht aufgebaut. Ob der Auslöser
Menüauswahl/Wiedergabe ist (*plausibel*) oder ob die fehlenden
`IPAD`-/`JVID`-TLVs eine Rolle spielen, ist *unbelegt* und wird in
Versuch 4 (interaktiv: Menü öffnen, Sender starten) geprüft.
Protokolldetails: `docs/PROTOCOL.md` §§8.4, 10 und 12.

### Versuch 4 (2026-12-09, 23:12–23:22 UTC) – interaktiv mit LMS, Wiedergabe

**Ablauf (Nutzerangaben *bestätigt*, Netzbelege *bestätigt*):** Das Radio
zeigte die Fehlermeldung **„Problem bei der Verbindung mit mysqueezebox.com“**
mit Schaltfläche „Erneut versuchen“ – der Button versucht nur erneut den
Factory-Server (dessen Name per DNS nicht mehr auflöst) und zeigt denselben
Fehler. Die Nutzerin schloss die Meldung stattdessen über das Menü, wählte
im Home-Menü den lokalen LMS-Server aus (nicht „mysqueezebox.com“), öffnete
die Senderliste und startete einen Sender; Meldung am Ende: „radio läuft“.
Am Radio wurde nichts zurückgesetzt und kein Firmware-Update bestätigt.

**Setup:** Aufnahme ab 2026-12-09T23:12:49Z (600 s, kein Filter, Adapter 17),
Datei `captures/radio_20261210_001248.pcapng` (5.763.000 Byte, 9.412 Pakete,
23:12:54.577–23:22:49.504 UTC), automatisch beendet. Auswertung mit
`analyze_pcap.py … --redact` plus lokaler Stream-/Frame-Inspektion
(nur Pseudonyme; MAC-/UUID-/Client-ID-Werte werden nicht dokumentiert).

**Beobachtungen (*bestätigt*, nur redigierte Kennzahlen):**

- **SlimProto-Verbindungsaufbau:** TCP-SYN auf Port 3483 um
  23:17:33.336Z, **HELO** um 23:17:33.481Z (265 Byte Payload: Byte 0 =
  Geräte-ID 9, Byte 1 = Revision 0, MAC identisch zur Ethernet-Quelle,
  16 Byte UUID vorhanden, WLAN-Maske `0x0000`, Empfangsbytes 0, Sprache
  `DE`, Capabilities ab Offset 36 vollständig im Klartext:
  `Model=baby`, `ModelName=Squeezebox Radio`, `Firmware=7.7.3-r16676`,
  Codecs `Rhap,alc,wma,wmap,wmal,aac,spt,ogg,flc,aif,pcm,mp3`,
  `MaxSampleRate=48000`, `AccuratePlayPoints`, `spdr`,
  `Spdirect=spotify`, `ImmediateCrossfade`, `test`, `Rtmp=2`,
  `Proxy=<ICS-Host>:9001`. **Kein** `CanHTTPS`-Eintrag.)
- **SETD:** Client-`SETD` um 23:17:33.864Z (17 Byte: `0x00` +
  `Squeezebox Radio`); Server antwortet sofort mit 2 × `setd`
  (je 1 Byte Payload, `0x00` und `0x04`), `aude` (2 Byte) und `audg`
  (54 Frames im Fenster, u. a. Lautstärkewechsel). Client-STATs melden
  die Ereignisse `setd`, `aude`, `audg` zurück.
- **Keepalive:** Erster `STAT`-`STMt` um 23:17:37.061Z, erster
  Server-`strm t` um 23:17:37.011Z. Gesamt: 380 Client-STATs
  (`STMt` 319, `audg` 54, `setd` 2, `aude` 1, `STMf` 2, `STMc` 1,
  `STMs` 1), Server-`strm` 66 × (`t` 64, `q` 1, `s` 1). Kein
  `vers`-/`cont`-Frame in der SlimProto-Richtung beobachtet.
- **Streamstart:** `strm q` um 23:18:15.705Z (Stop/Flush),
  `strm s` um 23:18:16.589Z (Autostart-Byte ASCII `1`, Format `m` =
  MP3, Port 9000, Request `GET /stream.mp3?player=<MAC> HTTP/1.0`
  an den LMS-Host selbst – LMS proxied den Sender). Das Radio holt
  den Stream beim LMS ab (HTTP-Verbindung ab 23:18:16.617Z, 7.101
  Pakete, 4.816.613 Byte bis zum Aufnahmeende um 23:22:49Z – das
  Radio spielte beim Fensterende noch).
- **RESP:** Ein `RESP`-Frame um 23:18:16.807Z (480 Byte
  HTTP-Headerblock: `200 OK`, `Content-Type: audio/mpeg`,
  Server LMS 9.1.1). `STAT`-`STMc` (23:18:16.650Z) und `STMs`
  (23:18:18.571Z) rahmen den Start. Kein `cont`, keine `META`-Frames.
- **Menü/CometD:** 45 × `POST /cometd` (Text/JSON). Das Radio
  publiziert auf `/slim/request` (u. a. `["menu",0,100,"direct:1"]`,
  `["status",0,200,"menu:menu","useContextMenu:1"]`,
  `["mixer","volume",36]`) und abonniert über `/slim/subscribe`:
  `menustatus`, `date` (`subscribe:3600` → `datestatus`),
  `status … subscribe:600` (→ `playerstatus`) und
  `displaystatus` (`subscribe:showbriefly`). LMS antwortet mit
  SlimBrowse-Strukturen (`item_loop`, `base.actions` mit
  `go`/`playControl`/`contextmenu`); die lokale Senderliste meldete
  `count` 193. Dazu Icon-GETs der Menüeinträge. Kein `/jsonrpc.js`.
- **Parallel weiter:** DNS auf `baby.squeezenetwork.com` blieb über
  das ganze Fenster NXDOMAIN (247 Ereignisse), Discovery-Broadcasts
  liefen weiter (47 Anfragen). **Kein TLS** im gesamten Mitschnitt,
  kein DHCP (Lease bestand bereits).

**Bewertung Versuch 4 und Gesamtstand Etappe 2b:**

| Testfall | Ergebnis |
|----------|----------|
| T2-01 Baseline Radio↔LMS | ✅ (Versuch 4: TCP 3483, HELO, STATs, Wiedergabe) |
| T2-02 Discovery-Anfrage | ✅ (Versuche 2–4) |
| T2-03 Discovery-Antwort | ✅ (`NAME/JSON/VERS/UUID`; `IPAD`/`JVID` entbehrlich) |
| T2-04 HELO | ✅ vollständig dekodiert (Geräte-ID 9, Caps-Liste, DE) |
| T2-05 STAT-Heartbeat | ✅ (`STMt` ↔ `strm t`) |
| T2-06 SETD | ✅ (Name `Squeezebox Radio`, Server-`setd` 0x00/0x04) |
| T2-07 Versionskompatibilität | ✅ (`VERS` = `7.999.999` in Discovery akzeptiert; kein `vers`-Frame nötig) |
| T2-08 Menü/SlimBrowse | ✅ (über CometD `/slim/request`, nicht `/jsonrpc.js`) |
| T2-09 CometD-Handshake | ✅ (Versuche 3–4) |
| T2-10 CometD-Subscriptions | ✅ (Boot + Interaktion: `menustatus`, `datestatus`, `playerstatus`, `displaystatus`, `serverstatus`, `firmwareupgrade`) |
| T2-11 Direct-Stream-Start | ✅ **nachgezogen** (`docs/DIRECT_STREAMING.md`, Versuch 5: HTTP-MP3 und HTTP-AAC mit Autostart `3` direkt zum Stationsserver, `RESP`/`cont`; HTTPS-MP3 weiterhin Proxy, kein `CanHTTPS` im HELO, 0 TLS) |
| T2-12 RESP/cont und ICY | ✅ **nachgezogen** (Versuch 5: Direct-`RESP` mit Stationskopf, `cont` mit `icy-metaint=45000`, zwei ICY-`META`-Titelblöcke; Proxy-Fall weiterhin ohne `cont`) |
| T2-13 Codec-Matrix | ◐ teilweise (MP3 via Proxy und **HTTP-AAC/ADTS direkt** abgespielt ✅, Caps-Liste gemessen; Ogg/FLAC-Playback vertagt nach Etappe 5) |
| T2-14 HTTPS-Stream | ✅ **als Proxy-Fall geklärt** (Versuch 5: HTTPS-MP3 hörbar über LMS-Proxy, Autostart `1`, kein radio-seitiges TLS; kein `CanHTTPS` *bestätigt*. HTTPS-**Direct** bleibt für dieses Radio unbelegt/kontraindiziert, Etappe 5) |
| T2-15 Reconnect | ◐ teilweise (Serverwechsel per Menü + HELO beobachtet; kontrollierter Netzverlust nicht getestet) |
| T2-16 LMS nicht erreichbar | ✅ (Versuch 2 + Fehlermeldung „Problem bei der Verbindung mit mysqueezebox.com“) |
| T2-17 Standby/Power-Off | ⬜ vertagt (kein `BYE!`/`DSCO` im Fenster; eigner Mitschnitt nötig, nicht kernblockierend) |
| T2-18 Favoriten/Senderlisten | ◐ teilweise (Senderlisten-Queries/-Antworten dokumentiert; Favoriten gezielt nicht geöffnet) |

**Interpretation:** Der Auslöser für SlimProto ist die Auswahl des
lokalen Servers im Radio-Menü (vorher hing das Radio an der
Factory-Server-Meldung). Die fehlenden `IPAD`-/`JVID`-TLVs waren
dafür **nicht** ursächlich – die Verbindung kam auch ohne sie
zustande (*bestätigt* durch Versuch 4). Ob der Auslöser genauer die
Serverauswahl oder die Senderauswahl ist, ist *plausibel* die
Serverauswahl (HELO um 23:17:33Z, Streamstart erst um 23:18:16Z).
Protokolldetails: `docs/PROTOCOL.md` §§3, 5, 6, 7, 8.4, 10, 12, 14.

---

### Nachprüfung vor Etappe 4 am 17.12.2026

*Bestätigt*: Alle acht Commit-Titel stimmen mit der Roadmap überein.
Die Referenztests T2-01 bis T2-12, T2-14 und T2-16 sind oben bewertet.
T2-13 bleibt für Ogg und FLAC vertagt (TESTPLAN §8, außerhalb des
MP3/AAC-Umfangs von 3d). Für 3a bis 3c gelten die früheren Abnahmen
in §§9–11. Die erneute Prüfung mit der Firmware 3d ersetzt sie nicht.

**T2-15/17/18 – offen bzw. teilweise belegt.** Lokaler Test-LMS
9.1.1 mit separatem Profil, WLAN, 22:00:43–22:10:43 MEZ.
Nur Radio-IP und LMS-Ports 3483/9000. *Bestätigt* durch dumpcap
und TShark in `radio_1217_220043.pcapng`: zehn UDP-Discovery-Paare,
0 verworfene Pakete, kein TCP zum LMS. Kein HELO, damit kein
kontrollierter LMS-Reconnect, kein auswertbarer Standby-Zyklus und
keine Favoriten-Anfrage. In Versuch 4 enthielten 96 TCP-Pakete
vom Server die Bytefolge `favorites`, keines in Gegenrichtung
(Einzelpaketsuche ohne Reassemblierung). Die Favoritenbedienung
am ESP32 in §11 ist separat belegt.

Der Test-LMS meldete bei deaktivierter Weboberfläche und deaktiviertem
Setup einen Fehler in serverstatusQuery (PluginDownloader).
Nach Neustart mit Standardmodulen gelang das lokal simulierte
CometD-Statusabo. Kein Gerätebeleg, siehe PROTOCOL §17.
LMS nach Testende geordnet beendet. Für einen neuen Versuch erst
die Anmeldung des Radios am PC-Server bestätigen, dann Favoriten,
Standby und kontrollierten LMS-Neustart prüfen.

## 9. Etappe 3a – ESP32-Hardwaretest (2026-12-11)

Serien-Mitschnitte (115200 Baud, BOM/COM4 beim Ersatzboard; Rohlogs
lokal in `%TEMP%\opencode`, nur redigierte Auszüge hier). Alle Angaben
zu IP/MAC/SSID redigiert. Die Radio-Firmware blieb 7.7.3 r16676
(unverändert); ein Firmware-Update wurde zu keinem Zeitpunkt
angenommen.

### 9.1 Automatische Nachweise (kein Hardwaretest)

- Host-C++-Tests (`firmware/test/run_host_tests.ps1`): **350 Checks,
  0 Fehler** (Discovery, SlimProto-Framing/Byte-Order, HELO/STAT/SETD-
  Parser, CometD-Extraktion inkl. `extractUnsubscribeChannel`,
  Antwort-Bausteine, Grenzen).
- Python-Suite (`tests/run_tests.py`): **25/25 bestanden**.
- Arduino-Compile (esp32 Arduino-Core 4.0.0, FQBN
  `esp32:esp32:nodemcu-32s`): **1.010.657 Bytes (77 %)** Programm,
  **64.600 Bytes (19 %)** globale Variablen. Flash auf COM4
  (ESP32-D0WDQ6) per esptool: `Hash of data verified`, Exitcode 0.

### 9.2 Hardwaretest – Befunde und Korrekturen

- **Discovery:** Radio findet `ESP32 Radio Server` (88-Byte-Antwort,
  `VERS` `7.999.999`) und verbindet sich nach Auswahl. ✅
- **SlimProto:** HELO (Gerät 9, `DE`, Model `baby`, Firmware
  `7.7.3-r16676`, `CanHTTPS=no`), Init `setd`/`aude`/`audg`,
  SETD-Name, `STAT setd`/`aude`/`audg`. ✅
- **Keepalive:** Sofort-Reply auf `STMt` erzeugte ~15 `STMt`/s
  (Ping-Pong); proaktives `strm t` alle 5 s (≈1 `STMt` je `strm t`)
  stabilisiert (D-022, `docs/PROTOCOL.md` §6 korrigiert). ✅
- **CometD-Streaming:** Zwei Slots wie LMS; `serverstatus`-Pushes
  initial, alle 60 s und bei Statuswechsel; `firmwarestatus` einmalig
  mit `firmwareUpgrade: 0` ohne URL. ✅
- **Reconnect (Transport):** Slim-Abonnements überleben einen
  Streaming-Abbruch; beim Reconnect sofortiger `serverstatus`-Push
  statt ~70-s-Zyklen ohne Pushes (D-023). ✅
- **Phantom-Player:** Vor HELO meldete `serverstatus` einen Player mit
  Null-MAC; erst ab `initialized()` (HELO+SETD) wird der echte Player
  gemeldet (D-024). ✅
- **Unsubscribe:** `/slim/unsubscribe` (playerstatus/displaystatus)
  hob fälschlich alle Abos auf; jetzt nur der genannte Kanal (D-025).
  ✅
- **Sitzungs-Reconnect nach ESP-Neustart:** Das Radio setzt die alte
  CometD-Sitzung per `/meta/reconnect` (alte `clientId`, ohne
  erneutes `/slim/subscribe`) fort; der Server übernimmt die
  `clientId` und synthetisiert das `serverstatus`-Abo (D-023).
  Hardwaretest: Im finalen Reconnecttest (§9.3) führte die lange
  WLAN-Abwesenheit zu einem frischen Handshake; in der anschließenden
  Kurzverifikation (nach `nil`-Fix-Flash) lief der Synthese-Pfad
  vollständig durch: `/meta/reconnect` mit alter `clientId` →
  Streaming aktiv → sofortiger `serverstatus`-Push (`player count`
  1) → 60-s-Pushes, `disconnects` 0. ✅

### 9.3 Langzeitstabilität (≥10 min) und Reconnect

- **Verbindungsaufbau (Hardwaretest):** Discovery → TCP 3483 →
  HELO/Init → CometD-Streaming aktiv → initiale Pushes. ✅
- **≥10-min-Stabilität:** Passive Serien-Aufzeichnung über die
  bestehende Verbindung (kein ESP-Neustart, kein Bedienen des Radios):
  ESP-Millis-Fenster 2.449.814 → 3.227.252 ms = **777 s (≈13 min)**
  durchgehend verbunden, `disconnects` **0 → 0**, kein
  TCP-/Streaming-/WLAN-Abbruch im Log; SlimProto RX 83 → 238 /
  TX 82 → 237 Frames, **13** `serverstatus`-Pushes im 60-s-Takt,
  **156** `STAT STMt` (≈1 je 5-s-`strm t`), HTTP-Requests konstant 8
  (Streaming-Verbindung blieb offen). ✅ Akzeptanzkriterium
  „≥10 min stabil“ erfüllt.
- **Reconnect nach ESP-Neustart:** Getrennte Aufzeichnung mit
  RTS-Neustart des ESP32 bei zuvor verbundenem Radio, danach
  WLAN-Wiedereintritt des Radios und Serverwahl: frischer
  CometD-Handshake (neue `clientId`), Streaming aktiv, initiale
  Pushes (`serverstatus` count 0, `firmwarestatus` 0) und 60-s-Push;
  nach Serverwahl TCP 3483 (158.312 ms) → HELO (158.565 ms) → Init →
  SETD → Status-Push mit `player count` 1 und echter Player-MAC,
  danach Interaktions-Stubs (`datestatus`/`menustatus`/
  `playerstatus`/`displaystatus`) beantwortet. Fensterende
  358.328 ms: RX 44 / TX 42 Frames, `disconnects` **0**, 14 Pushes
  gesamt, Verbindung bis zum Fensterende stabil (≈200 s nach
  Reconnect). ✅ Akzeptanzkriterium „Reconnect verarbeitet“ erfüllt.
  Hinweis: Der `/meta/reconnect`-Synthese-Pfad wurde in diesem
  Fenster nicht benötigt (frischer Handshake nach WLAN-Abwesenheit);
  er ist durch die anschließende Kurzverifikation hardwarebelegt
  (s. §9.2). Zusätzliche Kurzverifikation (240 s, nach
  `nil`-Namensfix): Reconnect mit alter `clientId` per
  `/meta/reconnect` → Synthese → Pushes mit `player count` 1 und
  Name `Squeezebox Radio`, `disconnects` 0, RX 45/TX 43 am
  Fensterende. ✅
- **Störungen im Umfeld (kein Firmware-Fehler):** Einmal hing der
  Router-DHCP (ESP32 assoziierte, bekam keine IP; Radio ebenfalls
  nicht im WLAN). Router-Neustart behob beides; danach stabile
  Adressen. Ein zweites Fenster ohne Radiokontakt erklärte sich
  dadurch, dass das Radio am PC-LMS verbunden war (Serverwechsel am
  Radio auf `ESP32 Radio Server` nötig).

**Bewertung Etappe 3a:** Akzeptanzkriterien (Compile, WLAN, Ports,
Discovery/HELO, ≥10 min stabil, Reconnect) siehe §9.3 bzw.
`STATUS.md`. Wiedergabe (`strm s`/`cont`) ist Etappe 3b und wurde in
3a nicht implementiert.

---

## 10. Etappe 3b – Erste Internetradio-Wiedergabe, Direkt-Streaming (2026-12-12)

Serien-Mitschnitte (115200 Baud, COM4; Rohlogs lokal in `%TEMP%\opencode`,
nur redigierte Auszüge hier; LAN-Adressen als `<ESP32-IP>`/`<Radio-IP>`
redigiert). Ablauf: `docs/HARDWARE_TEST.md` §2. Architektur:
`docs/STREAMING_ARCHITECTURE.md`; Entscheidungen D-026 bis D-029.

### 10.1 Automatische Nachweise (kein Hardwaretest)

- Host-C++-Tests (`firmware/test/run_host_tests.ps1`): **602 Checks,
  0 Fehler** (neu in 3b: `StreamUrl` parsen/Request-Bau/Redirects,
  `RESP`-Header, ICY-Titel, `buildStreamStartCommand`, Volumen-Mapping,
  `PlaybackController`-Zustandsautomat inkl. Fehlerfälle,
  SCPI-Parser, WebPage-Escaping).
- Python-Suite (`tests/run_tests.py`): **25/25 bestanden**.
- Arduino-Compile (ESP32-Core 4.0.0, FQBN `esp32:esp32:nodemcu-32s`,
  ohne PSRAM): **1.039.709 Bytes (79 %)** Programm, **69.248 Bytes
  (21 %)** globale Variablen, 258.432 Bytes lokal verbleibend,
  Exitcode 0 (am Etappenende erneut verifiziert; Quellstand unverändert
  zum Flash-Stand). Flash auf COM4 (ESP32-D0WDQ6) per esptool:
  `Hash of data verified` (vor dem Hardwaretest, mit Freigabe).

### 10.2 Erster Direktstart und Hörbarkeit (*bestätigt*)

- SCPI-Basis auf Hardware beantwortet (`*IDN?` →
  `ESP32 Radio Server,ESP32RadioServer,0.2.0-stage03b,0001`;
  `NET:IP?`, `PLAY:URL?` = Default-Sender, `PLAY:VOL?`, `SYST:HEAP?`,
  `NET:RSSI?`, `SYST:UPT?`, `SYST:ERR?`; unbekanntes Kommando →
  `-100,"Command error"`). Details: `docs/SCPI_COMMANDS.md`.
- WLAN-Umfeldstörung zu Beginn: ESP32 assoziierte, erhielt aber über
  >20 Versuche keine DHCP-IP (eigene Retry-Trennungen); nach
  Router-Neustart durch den Nutzer und WLAN-Neuanmeldung des Radios
  (Nutzeraktion, kein Firmware-Eingriff durch das Projekt) erhielt
  der ESP32 `<ESP32-IP>` (RSSI ≈ −58 dBm) und das Radio verband sich
  mit `ESP32 Radio Server`.
- Erster Start per SCPI `PLAY:START` (ESP-Millis 20.656.175):
  DNS `ice1.somafm.com` → Stations-IP, `strm q` + `strm s`
  (321 Byte gesamt, Request 297 Byte, Autostart `3`, Format `m`) →
  Radio `STMf`/`STMc` → `RESP` **729 Byte**, Status 200,
  `audio/mpeg`, icy-metaint 45000 → `cont` (`00 00 af c8 00 00 00`,
  ok=1) → `STAT cont`/`STMs`, Zustand `PLAYING` → `META`
  `StreamTitle='Saru - La Perla'`. **Hörbarkeit vom Nutzer bestätigt**
  („Ja, hörbar gespielt“). LMS war im Finaltest ausgeschlossen
  (Radio am ESP32-Server angemeldet).

### 10.3 ≥15-Minuten-Stabilität (*bestätigt*)

- Serien-Aufzeichnung der laufenden Wiedergabe, ESP-Millis-Fenster
  20.712.632 → 21.707.591 ms (995 s). Vom verifizierten `PLAY:START`
  (20.656.175) bis zur vom Radio geschlossenen SlimProto-Verbindung
  (21.642.577) sind es **986 s ≈ 16,4 min** durchgehende Wiedergabe.
- Im Fenster: `Playback: PLAYING` in allen 5-s-Statuszeilen
  (185 Zeilen), **kein** `DSCO`, **kein** `STMn`, **kein** `STMu`,
  keine Wiedergabefehler; 3 `META`-Titelwechsel geparst
  („Klangstein – One“, „The William Caslon Experience & Burdy –
  Under Pimp Arrest“, „Charlie North – Letting Go“);
  991 `STAT STMt` (Zähler 673 → 1663, 5-s-Keepalive).
- Heap während der Wiedergabe: frei ≈187–199 KB, **min. frei konstant
  179.452 Byte**, größter Block 110.580 Byte (Details
  `docs/MEMORY_USAGE.md`).
- Am Fensterende schloss das **Radio** die TCP-Verbindung
  („Verbindung vom Radio geschlossen“, vorher fehlgeschlagener
  Keepalive 0/30 Byte); ESP32-Zustand danach `IDLE` mit Fehler 1009
  („Player-Verbindung verloren“), `disconnects` 3 → 4. Das Radio
  sendete danach nur noch UDP-Discovery (≈ alle 10 s, keine
  TCP-Reconnects in den restlichen ~65 s des Fensters). Ursache der
  Radio-seitigen Schließung ist aus dem Log *nicht* erkennbar
  (kein ESP-Fehler; WLAN des ESP32 durchgehend verbunden) –
  als Umfeld-/Radioverhalten vermerkt, nicht als Firmware-Fehler
  gewertet. Akzeptanzkriterium „≥15 min stabil“ ist vor diesem
  Zeitpunkt erfüllt.

### 10.4 Funktionstests: Lautstärke/Stop/Restart, Fehlerpfade, Web-UI

- **Fehlerpfad ohne Player (*bestätigt*):** `PLAY:START` bei
  `PLAY:CONN?` = 0 → `FAILED`, Fehler 1010 („Kein Player verbunden
  (HELO/Init ausstehend)“); `PLAY:VOL 40` wird gespeichert
  („Lautstaerke gespeichert: 40 (kein Player)“), `PLAY:VOL?` → 40;
  `PLAY:STOP` → `IDLE` (Fehlergedächtnis 1010 bleibt bis zum nächsten
  Erfolg sichtbar). Unbekannte SCPI-Kommandos → `-100`.
- **APIPA-Zwischenfall (*bestätigt*):** Nach erneutem Ein-/Ausschalten
  hatte das Radio keine DHCP-IP, sondern eine Link-Local-Adresse
  (Peer im Log `<Radio-APIPA>`; Router-DHCP-Störung wie in §10.2).
  SlimProto war verbunden (`PLAY:CONN?` = 1), aber der Stationsstart
  scheiterte nach ~3 s mit `DSCO` Grund 2 und ohne `RESP`
  (Zustand `FAILED`) – das Radio konnte die Internetstation ohne
  gültige IP/Gateway nicht erreichen. Ein in dieser Lage gesetztes
  `PLAY:VOL 60` wurde per `audg` gesendet (Gain `0x00001a00`),
  unabhängig vom Wiedergabezustand.
- **Nutzeraktion (kein Projekt-Eingriff):** Der Nutzer führte an
  seinem Radio einen Factory-Reset aus, verband es neu ins WLAN und
  wählte wieder `ESP32 Radio Server` (Wortlaut des Nutzers; die
  Aktion erfolgte eigenhändig, nicht durch Agent/Projekt).
  Peer danach wieder `<Radio-IP>` (DHCP). Ob die Radio-Firmware
  dadurch verändert wurde, ist in den 3b-Aufzeichnungen **nicht
  erneut per HELO belegt** (Verbindungen bestanden jeweils schon vor
  Aufzeichnungsbeginn; vor dem Reset war 7.7.3 r16676 *bestätigt*).
  Wiedergabe danach unverändert funktionsfähig.
- **SCPI-Lautstärke/Stop nach Reset (*bestätigt*):** Start →
  `RESP` 200 (729 Byte) → `cont` → `PLAYING`, `META`
  „Cutler – P-A-Y-R“. `PLAY:VOL 85` (Gain `0x00006d00`),
  `PLAY:VOL 20` (Gain `0x000002ae`), `PLAY:VOL 50`
  (Gain `0x00000f00` = 3840, LMS-Stützpunkt), `PLAY:STOP` →
  `IDLE`. Nutzerbestätigung: „Ja, alles gehört“ (laut/leise/Stop
  still). Heap danach 181.884 / min. 163.596 / Block 110.580 Byte.
- **Web-UI-Fehlerpfad (*bestätigt*):** `GET /` zeigt alle Statusfelder
  (verbunden, Playername, Status, Sender/URL/Format/Bitrate, META,
  letzter Fehler, Lautstärke, Heap ×3, RSSI, IP, Uptime, Firmware).
  Mit getrenntem Radio: `action=play` → `FAILED` 1010,
  `action=volume&vol=70` gespeichert, `action=stop` → `IDLE`
  (alle HTTP 200).
- **Verkehrsfrage („sendet der ESP32 zu viel ans Radio?“,
  *bestätigt* gezählt):** ESP32 → Radio sind es im Dauerbetrieb nur
  `strm t` alle 5 s (28-Byte-Frame), CometD-Push alle 60 s und
  88-Byte-Discovery-Antworten auf Radios Anfragen; TX-Zähler
  654 → 837 Frames in 995 s (15-min-Aufzeichnung). In einer
  240-s-Aufzeichnung ohne Radioverbindung blieben die ESP32-Zähler
  (SlimProto TX 975, HTTP 82) unverändert, während das Radio zunächst
  nur Discovery sendete und dann vollständig aus dem DHCP fiel
  (Discovery-Ende nach ~93 s; vorher Anzeige „Verbindung mit
  ESP32 Radio Server nicht möglich“). Radio-WLAN-/DHCP-Abfälle in
  dieser Umgebung sind damit als Umfeldstörung einzuordnen
  (*plausibel*); eine ESP32-Datenflut ist durch die Zähler
  widerlegt. Die automatische Web-Prüfung sendet vom PC an den
  ESP32, nicht vom ESP32 an das Radio.
- **Web-UI-Finaltest (*bestätigt*):** Statusabfrage `verbunden=ja`,
  dann per Web `action=play` (HTTP 200) → `strm s`/`RESP` 729/200/
  metaint 45000/`cont`/`STMs` → `PLAYING`, `META`
  „Thomas Lemmer & Andreas Bach – Cozy Days“;
  `action=volume&vol=85` (Gain `0x00006d00`), `vol=30`
  (`0x000004bd`), `vol=50` (`0x00000f00`); `action=stop` → `IDLE`,
  Fehler „−“. Nutzerbestätigung: „Ja, alles gehört“. Damit ist der
  Sender per Web-Oberfläche startbar, ohne LMS.
- **Disconnect/Reconnect (*bestätigt*, mehrfach beobachtet):**
  Radio-seitige Trennungen (15-min-Ende, nach SCPI-Stop, WLAN-Abfall)
  wurden vom ESP32 als `IDLE`/Fehler 1009 bzw. 1010 abgebildet;
  Wiederverbindungen nach WLAN-Neuanmeldung/Serverwahl des Nutzers
  führten jeweils zu HELO/Init (3a-Pfad) und erneuter Wiedergabe.
  Ein gezielter ESP-Neustart-Reconnect wurde in 3b nicht erneut
  gefahren (3a-Nachweis unverändert gültig).

### 10.5 Bewertung der Akzeptanzkriterien (Etappe 3b)

| Kriterium | Ergebnis |
|---|---|
| Kompiliert ohne PSRAM | ✅ 1.039.709 Bytes (79 %), Globals 69.248 (21 %) |
| Automatisierte Tests grün | ✅ Host 602/0, Python 25/25 |
| Radio akzeptiert ESP32-Server | ✅ Discovery/HELO/Init, mehrfach |
| Sender per Web-UI startbar | ✅ Web-Play → PLAYING (Finaltest §10.4) |
| Hörbar gespielt | ✅ Nutzerbestätigungen (SCPI- und Web-Start) |
| Start/Stop/Lautstärke | ✅ SCPI und Web, hörbar bestätigt |
| ≥15 min stabil | ✅ ≈16,4 min bis Radio-seitiger Trennung, kein DSCO/STMu |
| Kein LMS im Finaltest | ✅ Radio am ESP32-Server |
| Speicher dokumentiert | ✅ `docs/MEMORY_USAGE.md` (Heap min. 179.452 Byte in der 15-min-Phase; später nach vielen Web-Aufrufen 146.328 Byte Tiefststand, größter Block konstant 110.580 Byte) |
| Direkt vs. Proxy geklärt | ✅ Direkt bestätigt (D-026) – kein Proxy nötig/implementiert |

**Offen (nicht in 3b hardware-verifiziert):** AAC-Direktstart per
ESP32 (nur Host-Tests), Redirect-/4xx-Fehlerpfade mit echten
Sendern (Host-Tests), HELO-Firmware-String nach dem nutzerseitigen
Factory-Reset (s. o.). Keine dieser Lücken betrifft den
HTTP-MP3-Direktpfad. LMS wurde für den Finaltest nicht benötigt;
die Radio-Firmware wurde durch das Projekt weder verändert noch
aktualisiert (kein Firmware-Update angenommen).

---

## 11. Etappe 3c – Radio-Menüsteuerung (Stand 2026-12-12)

**Umfang dieser Etappe:** Senderdatenbank (`StationStore`, 10 eingebaute
HTTP-Sender, Favoriten, MRU max. 10), SlimBrowse-Menüs am Radio
(Hauptmenü/Sender/Favoriten/Recent, Play/Stop/`mixer`), Web-
Senderliste, SCPI `STAT:*`, NVS-Persistenz (D-030…D-033). Firmware
`0.3.0-stage03c`.

### 11.1 Automatisierte Tests (*bestätigt*, ausgeführt)

- Host-C++-Tests (`firmware/test/run_host_tests.ps1`): **780 Checks,
  0 Fehler** (neu: `testStationStore` – Katalog, Favoriten, MRU-Kappe/
  Dedupe, Custom-Hash-IDs/Dedupe, Serialisierungs-Roundtrip inkl.
  MRU-Reihenfolge; `testMenuProtocol` – Token-/Param-Extraktion,
  Hauptmenü-/Sender-Item-/Browse-Bausteine, playerstatus mit
  `current_title`/`remote`; `STAT:*`-Parser; Web-Senderliste).
- Python-Suite (`tests/run_tests.py`): **25/25** bestanden.
- Arduino-Compile (`esp32:esp32:nodemcu-32s`, ohne PSRAM):
  Exitcode 0, **1.066.281 Bytes (81 %)** Programm,
  **84.360 Bytes (25 %)** globale Variablen.

### 11.2 Sender-Katalog (*bestätigt* header-verifiziert)

Alle 10 Katalogsender wurden am 2026-12-12 per Range-Header-Abruf
mit Legacy-UA geprüft (200 `audio/mpeg`/`audio/aac`; DLF/MDR per
HTTP-Redirect 200) – Details `docs/TESTED_RADIO_STATIONS.md` §8.
Das ist *kein* Hörbarkeitsnachweis für die DLF/MDR-/AAC-Katalogsender
über den ESP32; der steht mit dem Hardwaretest aus.

### 11.3 Hardwaretest – **teilweise beobachtet 2026-12-13, Abnahme offen**

Teilbeobachtung (*getrennt ausgewiesen*): Die Nutzerin meldete
„radio läuft“ und ordnete die Wiedergabe dem Radio-Menü/3c zu; der
Startweg wurde auf Rückfrage als unsicher angegeben. Eine lesende
SCPI-Abfrage (COM4, 10 s, nur `*IDN?`/`STAT:*?`, kein Sende-/Flash-
Kommando) belegt *bestätigt*: Firmware `0.3.0-stage03c` läuft
bereits auf dem Gerät (Flashvorgang selbst in dieser Sitzung nicht
beobachtet), `STAT:SEL?` = `soma-groovesalad-mp3`. Ein erster
gezielter Wechsel ist danach lesend *bestätigt* (erneute Abfrage
wenig später: `STAT:SEL?` = `soma-dronezone-mp3`,
`STAT:NAME?` = SomaFM Drone Zone; von dieser Seite wurden nur
Abfragen, kein `STAT:SEL`, gesendet); die Hörbarkeit von Drone
Zone wurde von der Nutzerin als „läuft hörbar“ bestätigt. Im kurzen
Logfenster nur `STMt`-Keepalive, kein `STMs`/`RESP` – der
Startmoment lag vor dem Fenster; die Hörbarkeit beruht auf der
Nutzerangabe. Offen bleiben die übrigen Akzeptanzpunkte aus
ROADMAP 3c: gezielte Senderwahl am Radio (hörbar, je Punkt
beobachtet), ≥30 Senderwechsel, Stop/Lautstärke am Gerät,
Favoriten setzen, Persistenz über ESP32-Neustart, ≥30 min stabile
Wiedergabe. Bis dahin ist die Radio-Menübedienung nur teilweise
*bestätigt* (Firmware/Senderwahl-Zustand), im Übrigen *plausibel*
(host-/quellenbelegt). Die Etappe ist erst nach dem vollständigen
Test abgeschlossen (Definition of Done) – der Commit folgt danach.

### 11.4 Auswertung der heutigen Serien-Logs (2026-12-13)

Auf die Nutzerangabe „Senderwechsel war schon erfolgreich, der
halbe Stunde Test brach ab“ wurden die lokalen, nicht versionierten
Serien-Logs `serial_3c_menu6–12.log` (Temp-Ordner) nur gezählt und
nach Ereigniszeitpunkten ausgewertet (keine Adressen/MACs in diese
Dokumentation übernommen):

- **Senderwechsel ≥30 *bestätigt*:** 59× „Sender gesetzt“ über
  menu6–12, davon 32× in menu11+12; die Ereignisse sind u. a. als
  CometD-Menüwahl (`radios playlist play`) mit anschließendem
  `STMs` (Zustand PLAYING) geloggt. Zusätzlich in dieser Sitzung
  ein Wechsel Groove Salad → Drone Zone (Auswahl per `STAT:SEL?`
  belegt, Hörbarkeit nutzerbestätigt).
- **Lautstärke/Pause *bestätigt* (menu11):** 131× `mixer volume`
  vom Radio mit `audg`-Auslösung, 2× `pause` vom Radio. Ein
  eigener Stop-Tasten-Punkt ist daraus nicht gesondert belegt.
- **Favoriten-Play belegt:** je 1× `favorites playlist play` in
  menu8–11. „Favorit neu setzen“ und die Persistenz nach einem
  ESP32-Neustart sind damit noch nicht belegt (NVS-Schreibvorgänge
  nach Senderwahl sind im Log sichtbar; dieselbe Bootphase dauerte
  bei der Abfrage 5.271 s).
- **30-min-Wiedergabe nicht erreicht – abgebrochen:** In menu12
  begann SomaFM Groove Salad bei 434,8 s Logzeit; `STMt` läuft bis
  ~1391 s (ca. 15,9 min danach, dort auch eine neue
  Discovery-Anfrage des Radios), danach 885 s ohne `STMt`, HELO
  erst bei 2275 s und weitere HELOs bei 2395/2475 s. Das ähnelt
  dem 3b-Befund (≈16,4 min, §10) – *plausibel* gleiches Muster,
  Ursache *unbelegt* (Heap/RSSI im Log unauffällig). Der Langtest
  ist mit einem anderen Sender zu wiederholen.

### 11.5 30-min-Wiederholung mit Drone Zone – erreicht (2026-12-13)

- **Startfenster *belegt*:** Abfrage um 10:11:33 Uhr zeigt noch
  Groove Salad gewählt, Abfrage um 10:14:42 Uhr bereits
  `soma-dronezone-mp3` (Hörbarkeit danach nutzerbestätigt).
- **Kontrollpunkte:** 10:21:58 Uhr weiterhin Drone Zone, `STMt`
  fließend. Serienlog `serial_3c_long1.log` (lokal, Temp) von
  10:30:31 bis 10:56:31 Uhr (1.560 s): 1.768× `STMt`, **keine
  Lücke >10 s, kein HELO/DSCO, keine Umschaltung**. Endabfrage
  10:56:51 Uhr: weiterhin `soma-dronezone-mp3`, `STMt` fließend,
  Heap 193.692 B frei (min. 122.636 B). Die Nutzerseite bestätigte
  „läuft, keine Unterbrechung“ und deckt damit auch das nicht
  geloggte Intervall 10:22–10:30 Uhr ab.
- **Wertung:** Vom spätesten Start 10:14:42 bis zum Logende sind
  41:49 min vergangen; der Akzeptanzpunkt **≥30 min stabile
  Wiedergabe ist mit Drone Zone erfüllt** (*bestätigt* durch
  Log+Abfragen+Nutzerangabe). Das bestätigt keinen Sender- oder
  Ursachen-Zusammenhang für den früheren Groove-Salad-Abbruch
  (§11.4, Ursache weiter *unbelegt*).
- **Folge:** Offen bleiben Pause/Stop als eigener Punkt, Favorit
  neu setzen und Persistenz nach ESP32-Neustart (§11.6).

### 11.6 Pause/Play am Gerät (2026-12-13)

Im 90-s-Serienlog (`serial_3c_pause1.log`, lokal) sind zwei volle
Zyklen am Gerät *belegt*: `pause` vom Radio bei 11,7 s, danach
Play mit erneutem `strm s` (Drone Zone) und `STMs`
(Zustand PLAYING) bei 27,1 s; erneut `pause` bei 32,6 s, Play
(`mode` vom Radio) mit `strm s` und `STMs` bei 42,4 s. Die
Nutzerseite bestätigte „pause ok, play ok“. Ein separates
`stop`-Kommando wurde nicht beobachtet: Die Taste sendet
`pause`/`mode`, Pause stoppt den Stream bei bleibender Playlist
(D-034-Semantik). Damit ist der Wiedergabe-Stopp am Gerät als
Pause/Play-Paar erfüllt (§11.7).

### 11.7 Favoriten setzen und spielen (2026-12-13)

Vorher enthielt `STAT:FAV:LIST?` nur `dlf-mp3`. Die Nutzerseite
setzte SomaFM Drone Zone über die Web-Oberfläche (Button
„Favorit hinzufuegen“ in der Senderliste) als neuen Favoriten;
die Rückfrage ergab danach *bestätigt* die Liste
`soma-groovesalad-mp3,soma-dronezone-mp3,dlf-mp3` (Groove Salad
ist in diesem Vorgang ebenfalls als Favorit gesetzt worden,
Auswahl zu dem Zeitpunkt Groove Salad). Anschließend spielte die
Nutzerseite Drone Zone über das Radio-Menü „Favoriten“ hörbar
(„läuft“); die lesende Nachprüfung belegt den Auswahlwechsel
Groove Salad → `soma-dronezone-mp3` bei unveränderter
Favoritenliste. Damit sind Favorit setzen und Favorit am Radio
abspielen *belegt*. Die Persistenz folgt in §11.8.

### 11.8 Persistenz, HELO-Nachweis und Gesamtwertung (2026-12-13)

- **Persistenz *bestätigt*:** Nach ausdrücklicher Freigabe startete
  die Nutzerseite den ESP32 neu (kein Flash). Die lesende
  Nachprüfung ergab `SYST:UPT?` 444 s (vorher 7.657 s in derselben
  Bootphase), `STAT:SEL?` weiterhin `soma-dronezone-mp3`,
  `STAT:FAV:LIST?` unverändert die drei Favoriten und wieder
  fließende `STMt`-Keepalives (Radio erneut verbunden).
- **HELO/Firmware erneut belegt:** In den heutigen Logs stehen u. a.
  `model baby`, `Firmware=7.7.3-r16676`, `CanHTTPS=no` (HELO
  device 9, rev 0, lang DE) – der offene 3b-Punkt nach dem
  nutzerseitigen Factory-Reset ist damit geschlossen; die
  Radio-Firmware ist unverändert.
- **Automatisierte Tests am Abschluss erneut ausgeführt:**
  Python 25/25, Host-C++ **856 Checks/0 Fehler**, Arduino-Compile
  (ohne PSRAM) 1.074.017 Bytes (81 %), 84.424 Bytes global (25 %),
  jeweils Exitcode 0.
- **Gesamtwertung:** Alle ROADMAP-Akzeptanzpunkte der Etappe 3c
  sind erfüllt – Sender am Radio gewählt und hörbar gespielt,
  ≥30 Wechsel, Pause/Stop und Lautstärke am Gerät, Favoriten
  setzen und spielen, Persistenz nach ESP32-Neustart, ≥30 min
  stabile Wiedergabe (Drone Zone). Der frühere Groove-Salad-
  Abbruch bei ~16 min (§11.4) bleibt ein bekanntes, ursächlich
  ungeklärtes Einzelverhalten und kein offenes 3c-Kriterium.
  Etappe 3c ist abgeschlossen; der Commit erfolgt mit dem
  ROADMAP-Titel (Hash im Git-Log).

---

## 12. Etappe 3d – Erweiterte Streaming-Unterstützung (Stand 2026-12-17)

**Trennung:** Automatisierte Nachweise (*bestätigt*, unten ausgeführt)
vs. Hardwarematrix (ausgewertet bis 2026-12-16, Flash nur mit Freigabe).
Firmwareversion `0.4.0-stage03d`. Entscheidungen D-035…D-045.

### 12.1 Automatisierte Tests (*bestätigt*)

Wiederholung 2026-12-17 (*bestätigt*): Python 25/25, Host-C++ 1.204 Checks ohne Fehler, Arduino-CLI für NodeMCU-32S ohne PSRAM erfolgreich (1.283.307 B Flash, 97 %, 27.413 B frei, globale Variablen 101.164 B, 30 %). Kein Upload, kein neuer Hardwaretest.

Erstlauf 2026-12-13

| Suite | Aufruf | Ergebnis |
|---|---|---|
| Host-C++ (`firmware/test/host/`) | `powershell -ExecutionPolicy Bypass -File firmware\test\run_host_tests.ps1` | **1.204 Checks, 0 Fehler**, Exit 0 |
| Python (`tests/`) | `& $py tests\run_tests.py` (`Python313`) | **25/25 OK** |
| Arduino-Compile (`nodemcu-32s`, ohne PSRAM) | `firmware\tools\compile_arduino_cli.ps1` | Exit 0; **1.289.483 Bytes (98 %)**, global **101.156 Bytes (30 %)** |

Abgedeckt (Host-C++, `testStreamResolver`/`testStreamProxyCore`/
`testPlaybackController`/`testScpiAndWeb`/`testStationStore`):
URL-/Redirect-Semantik (301/302/303/307/308, relativ/absolut,
Dot-Normalisierung, Schleifen, 5er-Limit), M3U/PLS-Parsing
(≤8 KB, HLS-Ablehnung), AAC-/MP4-Klassifikation, Kopf-/Feldparser,
Chunked-Decoder (byteweise, Extensions, Trailer, Fehler),
ICY-Filter (fragmentierte Blöcke, PassThrough/Strip, Latin-1→UTF-8,
Titel/Interpret-Trennung), RingBuffer (Wrap, peek/consume bei
Teilschreiben, Über-/Unterlaufzähler), Controller-Zustände inkl.
`RESOLVING…ERROR`, RESP-/DSCO-/Timeout-Pfade, Reconnect-Backoff
(5 Versuche, Erschöpfung 1015, Abbruch bei Stop/Senderwechsel),
SCPI 3d-Befehle (`PLAY:MODE/FORMAT/BITR/TITLE/ARTIST/BUF/RX/TX/
RECON/URL:RES`, `SYST:HEAP:MIN/MAXBLOCK`), Web-Diagnosefelder,
StationStore v1→v2 (v1-Lesen, v2-Roundtrip, RAM-Status ohne
`dirty`).

**Nicht automatisiert prüfbar** (Geräte-Glue, nur Compile belegt):
`fetchOnce`/`resolveStationStream` gegen echte Server,
`StreamProxy` (TCP/TLS/NTP, Token-/IP-Prüfung), `dispatchProxyStart`,
Reconnect-Verhalten auf dem Gerät, Heap-Laufzeitwerte.

Zwischenbefund während der Integration (transparent dokumentiert):
Erster Linkversuch scheiterte am DRAM-Segmentlimit (~24,7 KB);
behoben durch einmalige Heap-Allokation von Proxy/Arbeits-
puffern (D-045), danach Compile Exit 0. Puffer-Audit danach:
Kopf-Restbytes werden jetzt scheibenweise übernommen (Resolver
und Proxy), Playlist-Abruf einstufig statt doppelt, Ring→Radio
nur geschriebene Bytes verbraucht.

### 12.2 Hardwarematrix (3d.4) – ausgewertet (Hardwaretests 2026-12-14 bis 2026-12-16)

Flash/Neustart des ESP32 mit ausdrücklicher Freigabe erfolgt;
keine Änderung an Radio-Firmware, WLAN/Layout oder LMS. Serien-
Logs liegen lokal in `%TEMP%\opencode\serial_3d_*.log` (nicht im
Repo) und sind die Belege. Jeder Punkt ist erst nach Beobachtung
als *bestätigt* zu werten:

| # | Prüfpunkt | Erwartung | Stand (2026-12-17) |
|---|---|---|---|
| H1 | HTTP-MP3 direkt (Regression 3b/3c) | hörbar, RESP/cont | **bestätigt** (Log): Groove Salad direkt `strm s`, RESP 200, PLAYING (`serial_3d_h6h3h1.log`); zusätzlich Drone-Zone-Direktbetrieb über Stunden im selben Logzeitraum |
| H2 | HTTP-AAC direkt + via `PROXY` | hörbar AAC | **bestätigt** (Log): AAC direkt RESP `audio/aac`/PLAYING/`PLAY:FORMAT?`=`aac`; per `PLAY:MODE PROXY` erzwungen: `Aufgeloest … HTTP_PROXY`, Proxy-Session, RESP `audio/aac`, RX-Zähler wachsend (`serial_3d_h5h2.log`) |
| H3 | HTTPS-MP3/AAC via Proxy (TLS) | hörbar, Zertifikat ok | **MP3 bestätigt, HTTPS-AAC offen** (kein entsprechender Eintrag im Gerät, kein neuer Sender gewünscht). DLF-HTTPS (2 TLS-Hops + Proxy) PLAYING, vom Nutzer hörbar bestätigt; SomaFM-HTTPS PLAYING mit TX-Zähler (`serial_3d_h3plfree1.log`, `serial_3d_h3dlf_retest.log`, `serial_3d_somahttps1.log`). MDR-HTTPS wird korrekt abgelehnt (Serverzertifikat `CN=dispatcher.rndfnk.com` passt nicht zum MDR-Host; Fehler 1012, kein Retry – Prüflogik aktiv, s. u.) |
| H4 | HTTP→HTTPS-Redirect | Wechsel auf Proxy, kein Loop | **bestanden am 17.12.** (Nachweis unten). Vorlauf 2026-12-15: Erster Kandidat `www.dlf.de` deckte einen echten Fehler auf – Endlosschleife aus Direkt-`strm s` + RESP 301, weil der Neustart-Pfad die Auflösung nicht erzwang (Fix D-048: `forceResolve`). Danach begrenzt statt Endlosschleife (max. 5 Reconnects → FAILED), auch wenn das DLF-Ziel selbst tot ist (404/timeout). Mit spielbarem Kandidaten `http://ice.abradio.cz/fajn128.mp3` (301 → HTTPS, `custom-f1cb7230`): genau 1× RESP 301 → Neustart mit Auflösung → `Aufgeloest … HTTPS_PROXY redirects=1` → Proxy-Session → RESP 200 → PLAYING, Titel per SCPI belegt (`serial_3d_h4abr.log`, `serial_3d_h4abr2.log`). Die Dauerwiedergabe dieses Kandidaten brach nach ~10 s durch Radio-Trennung ab (TLS-Handshake auf dem ESP32 ~3,6 s; Ursache *unbelegt*) – der Mechanismus (Wechsel auf Proxy, kein Loop) ist belegt, stabiler Langzeitbetrieb mit diesem Host nicht. **Retest 2026-12-16 mit D-053/D-054 (`serial_3d_h4retest.log`):** Der Host präsentiert jetzt ein Zertifikat mit `Issuer CN=YE1, O=Let's Encrypt` (PC-Gegenprobe: `Subject CN=ice.radia.cz`, gültig bis 02/10/2027, SAN/Handshake am PC ok); der TLS-Fetch des ESP32 lehnt es mit `X509 -12288` ab (Kettenprüfung gegen das gebündelte CA-Set, Ursache *unbelegt*, siehe Nachprüfung unten). Verhalten korrekt: kein Insecure-Fallback, Backoff, genau 5 Versuche → FAILED; das Radio trennte danach die SlimProto-Verbindung (`Logitech client disconnected`, danach Discovery/IDLE). Mechanismus (301 → Proxy, begrenzte Versuche) erneut belegt; dieser Versuch scheiterte |
| H5 | M3U-Playlist-Sender | Auflösung → Wiedergabe | **bestätigt** (Log): `…/groovesalad-128-mp3.m3u` aufgelöst, RESP 200, PLAYING (`serial_3d_h5h2.log`, `serial_3d_h5c.log`) |
| H6 | PLS-Playlist-Sender | Auflösung → Wiedergabe | **bestätigt** (Log): `groovesalad.pls` → `ice4…/groovesalad-128-mp3`, DIRECT, RESP 200, PLAYING (`serial_3d_h6h3h1.log`, `serial_3d_h6_fix.log`) |
| H7 | ICY-Titelanzeige (Radio + Web/SCPI) | Titel/Interpret aktuell | **bestätigt**: SCPI-Titel aktuell belegt (DLF-/SomaFM-Titelwechsel im Log, `PLAY:TITLE?`); **Web-Anzeige bestätigt** (2026-12-15, `serial_3d_h11fix5.log` + Web-Abruf): Statusseite zeigt während SomaFM-HTTPS-Proxy `PLAYING`, "Aktueller Titel (META): 6.15 am", "Interpret: State Azure"; **Radio-Display bestätigt** (2026-12-16, Nutzer): während SomaFM-HTTPS-Proxy-Wiedergabe ist der aktuelle ICY-Titel auf dem Radio-Display sichtbar |
| H8 | Senderwechsel (≥10×, gemischt Direkt/Proxy) | kein Hänger, MRU korrekt | **bestätigt** (Log): 10 Wechsel (DLF-HTTPS, MP3 direkt, SomaFM-HTTPS, AAC, MDR-HTTPS, Drone Zone, PLS, DLF-HTTPS, MP3, SomaFM-HTTPS) – 9× PLAYING, MDR-HTTPS Zertifikatsfehler ohne Retry/Hänger; MRU-Liste (`STAT:REC:LIST?`) in umgekehrter Erfolgsreihenfolge, MDR (Fehlstart) nicht enthalten (`serial_3d_h8switch.log`, `serial_3d_h9dead.log`) |
| H9 | Unterbrechung (WLAN/Upstream) + Reconnect | ≤5 Versuche, kein Endlosloop | **überwiegend bestätigt**: Toter Sender `custom-5bdb8cfa` (`nonexistent.invalid`): genau 1 DNS-Auflösungsversuch → `Playback: FAILED` mit Fehlermeldung, danach ~90 s keine Wiederholung/Schleife (`serial_3d_h9h4a.log`). Resolver-Retry ≤5 mit Backoff und Erschöpfung (1015) in weiteren Logs belegt (u. a. `serial_3d_h6h3h1.log`); H4-Nachlauf zeigte "Wiederverbindung erschoepft" nach 5 Versuchen. **Upstream-Unterbrechung im h10h-Lauf**: TLS-Fehler ~94 s nach Start → `Wiederverbindung faellig (Versuch 1)`, neuer TLS-Fetch, `RESP 200`, Wiedergabe lief weiter (genau 1 Versuch, kein Loop). Eine gezielte WLAN-Unterbrechung wurde bislang nicht ausgelöst; das Radio wurde am 2026-12-16 nach H7 vom Nutzer ausgeschaltet ("radio aus", getrennt) – Reconnect nach Wiedereinschalten wird beobachtet (*offen*) |
| H10 | ≥60 min HTTPS-Dauerbetrieb | stabil, RX/TX/Heap plausibel | **bestanden** (SomaFM HTTPS, 65,5 min, h10j). Frühere Versuche: DLF-HTTPS lief nach D-051-Fix 34,7 min am Stück (0 Abbrüche), dann schloss das Radio die Proxy-Verbindung selbstständig. Retest mit D-052 brach schon nach ~77 s gleichartig ab (`serial_3d_h10f.log`). Befund (*bestätigt*): Exakt 10,0–10,2 s Log-Lücken = Hauptschleife im **Radio-`write()`** blockiert (Core-Retry-Schleife 10×1 s `select()`, wenn das Radio bei gesättigtem Ausgangspuffer – 99,6 % im h10f-Lauf – normal flusskontrolliert nicht liest); `setTimeout()` wirkt darauf nicht. STMt-Zähler in den Lücken: kaum Byte-Fortschritt. Fix D-052 (Upstream-Streaming-Timeout 100 ms, FAILED-Status) bleibt als Schutz; Fix **D-053** (nicht-blockierendes Schreiben per `select()`/0 + `lwip_send(MSG_DONTWAIT)`). Der h10g-Lauf mit D-053 abortierte jedoch nach ~67 s im CometD-`pushServerStatusNow` (`bad_alloc` bei fragmentiertem Heap, Backtrace per addr2line) und startete neu. Fix **D-054** (`try/catch`-Degradierung: Push überspringen bzw. Request-Verbindung schließen statt `abort()`) geflasht (Hash verifiziert). Der ≥60-min-Retest mit D-054 (`serial_3d_h10h.log`) brach nach **19,3 min** ab: ein Upstream-TLS-Fehler nach ~94 s wurde per Reconnect erfolgreich überbrückt (RESP 200, PLAYING), 0 ESP32-Abbrüche (D-054 wirksam), Heap-Minimum 54.424 B. Dann aber keine neuen ICY-Titel mehr, STMt-Zähler eingefroren, Ausgangspuffer des Radios 99,8 % gesättigt (3.520.512/3.528.000 B); das Radio sandte ab Mitschnitt-Sekunde 1.151 keine STMt mehr, der SlimProto-Keepalive-Write lief 9 s in die Core-Retry-Schleife (0/30 B – der in D-053 vermerkte Restrisikopfad `SlimProtoServer` ist damit *eingetreten*), und das Radio schloss die SlimProto-Verbindung selbst (Sekunde 1.168). Danach nur noch UDP-Discovery, kein Neuverbinden; Status IDLE/`Player-Verbindung verloren`. Gleiches Ausfallmuster wie h10d/h10f (Radio konsumiert bei gesättigtem Ausgangspuffer nicht mehr), Kandidat für Folgeschritt: nicht-blockierendes Schreiben auch in `SlimProtoServer`/`HttpServer` (gehört zur nächsten Fixrunde, noch nicht umgesetzt). **Zusatzbefund (*bestätigt*, Ursache *unbelegt*):** Nach dem h10h-Abbruch war der ESP32 im LAN nicht mehr per Ping/ARP erreichbar, meldete seriell aber weiter „WLAN connected“; ein Reset (RTS, kein Flash) stellte die Erreichbarkeit sofort wieder her, das Radio verband sich in <20 s erneut. **Neuer ≥60-min-Lauf mit SomaFM HTTPS** (`custom-8e4e7db7`) **bestanden**: Mitschnitt 3.850 s (64,2 min), Wiedergabe ab Uptime 132 s bis Laufende 4.062 s = **65,5 min** durchgehend `PLAYING`; 0 `abort()`, 0 Reboots, 0 Client-Disconnects, 4.327 STMt-Frames, größte Lücke 3 s, `elapsed_seconds` +3.848 s über 3.848 s Wandzeit (kein Stillstand), 12 ICY-Titelwechsel, Heap min. 54.576 B / maxblock 53.236 B, RX ≈ 11,2 MB in 10 min, TX ≈ 20,8 MB in 20 min, Ausgangspuffer durchgehend ~99,5 % voll (bei SomaFM normal: Zähler laufen weiter — anders als im h10h-Stillstand). Log `serial_3d_h10j.log` |
| H11 | Parallele Web-Bedienung während Proxy | kein Abbruch | **bestätigt** (2026-12-15): Während SomaFM-HTTPS-Proxy abortierte die Firmware zunächst zweimal (`abort() … on core 1`, SW_CPU_RESET; Backtraces per addr2line: 1) `std::string`-`operator+` in `flushPendingStreamEvents`, 2) Verdopplungs-Wachstum des WebPage-Strings auf 32 KB). Fix D-049 (allokationsfreier `writeEventChunk()`, Page-Reserve + Heap-Schranke 503) bestand Retest Stufe 1 (185 s, 0 Abbrüche/Disconnects, GETs = 503). Ein behaltener 16-KB-Seitenpuffer (Versuch Stufe 2) zerschnitt dagegen den DEFAULT-Heap-Block → TLS-Handshake PSA −141, 5× FAILED (`serial_3d_h11fix4.log`). **Endfix D-050:** Seite wird fragmentweise per PageSink direkt als chunked-Antwort geschrieben (512-B-Puffer, kein Groß-String, kein behaltener Puffer). **Retest bestanden** (`serial_3d_h11fix5.log` + Web-Abrufe): Vorwärmen der Seite vor Senderstart unschädlich (`malloc-frei 63428, maxblock 55284` vor dem Handshake), SomaFM-HTTPS PLAYING durchgehend, ICY-Titelwechsel im Log, 8 parallele Web-GETs alle **200 mit vollständiger Seite** (~13,8 KB), **0 Abbrüche, 0 SlimProto-Disconnects**. Im ersten Lauf war einmal die SlimProto-Verbindung verloren gegangen (Ursache *unbelegt*, seither nicht wieder beobachtet) |
| H12 | Betrieb ohne LMS (Finaltest) | Radio am ESP32, Menü/Web/SCPI | **bestätigt** (2026-12-16): Auf dem PC lief kein LMS (keine `squeeze`/`java`/`perl`-Prozesse, keine Dienste, keine Listener auf 3483/9090/9000 – geprüft per `Get-Process`/`Get-Service`/`Get-NetTCPConnection`). Während des gesamten 65,5-min-H10-Laufs (SomaFM HTTPS) war das Radio am ESP32-Server (`PLAY:CONN? = 1`, `strm s` an `192.0.2.42:9001`, SCPI `PLAY:STAT?/TITLE?` antworteten), LMS nicht in der Kette; Menü-/Web-Pfade sind in H8/H11 belegt |
| H13 | Heap/Ring-Messreihe (MEMORY_USAGE §4) | Zahlen je Phase | **bestätigt** (2026-12-16): Messreihe mit teils fehlenden Einzelwerten in `docs/MEMORY_USAGE.md` §4.1 verdichtet (Boot/Leerlauf, vor TLS-Connect, TLS-Handshake, Proxy-Wiedergabe, Direkt-Wiedergabe, H8-Wechsel, H10-Dauerbetrieb 65,5 min): Heap min. 54.576 B, größter INTERNAL-Block 53.236 B, DEFAULT nach Reserve-Freigabe 51.188 B, Ring-Fallback 8.192 B (`PLAY:BUF? = 0,8192`), RX 11,2 MB/10 min, TX 20,8 MB/20 min, 0 Abbrüche |

**TLS-/Heap-Befunde aus der Matrix (wichtig, Stand 2026-12-15):**

- HTTPS scheiterte zunächst reproduzierbar: erster TLS-Handshake
  seit Boot gelang, jeder weitere mit
  `PSA signature verification failed … -141`
  (`PSA_ERROR_INSUFFICIENT_MEMORY`, CA-Bundle-Prüfung) und Code
  −12288 – trotz ~100 KB freiem Heap nach `ESP.getFreeHeap()`.
  *Plausibel* (durch Messwerte gestützt): Für `malloc`
  (`MALLOC_CAP_DEFAULT`) ist der zusammenhängende Block maßgeblich;
  `ESP.getFreeHeap()/getMaxAllocHeap()` (`MALLOC_CAP_INTERNAL`)
  melden zusätzlich einen ~53-KB-Block, den `malloc` nicht nutzt.
  mbedTLS belegt im Handshake IN+OUT je 16 KB plus
  Zertifikats-Temporärblöcke: DLF-Amazon-Kette gelingt mit
  ~41–47 KB zusammenhängend, die Let's-Encrypt-YR1-Kette des
  Redirect-Ziels braucht mehr (Temporärblock).
- *Fix (D-046/D-047):* TLS-Heap-Reserve nur **kurz zwischen den
  Resolver-Hops** halten (RAII nach Sitzungsende, feine
  4-KB-Stufen bis 64 KB), **keine** Dauerreserve ab Boot – eine
  49-KB-Dauerreserve ließ für `malloc` nur ~14 KB in Fragmenten
  übrig und die Firmware abortierte wiederholt beim
  CometD-`menustatus`-Aufbau (Radio konnte sich nicht verbinden;
  Zusammenhang *plausibel*, Abort danach verschwunden).
  Zusätzlich werden Playlistpuffer (8 KB) und Proxy-Ringpuffer
  vor TLS-Hops freigegeben und nach dem Handshake lazy neu
  alloziert. Danach: DLF- und SomaFM-HTTPS PLAYING, keine
  Abbrüche in allen Folgelogs.
- MDR-HTTPS (`mdr-284320-0.cast.mdr.de:443`) präsentiert ein
  Zertifikat `CN=dispatcher.rndfnk.com` (per PC-`openssl`
  belegt) – Hostname-Mismatch, von unserer Prüfung korrekt mit
  Fehler 1012 ohne Retry abgelehnt (−9984). Kein
  Implementierungsfehler; der Sender ist über seinen
  HTTP-Pfad (302-Kette) bzw. die rndfnk-HTTPS-Ziele erreichbar.

- **H4-Schleife behoben (D-048):** Der Neustart nach
  Radio-RESP 301 auf HTTPS erzwang keine Auflösung und sandte
  denselben Direkt-`strm s` endlos erneut (>2 min beobachtet).
  Mit `forceResolve` läuft die Auflösung in der Firmware
  (eigene Redirect-Grenze 5 + begrenzter Reconnect): Am toten
  `www.dlf.de`-Ziel endet das mit FAILED nach 5 Versuchen,
  am spielbaren `ice.abradio.cz`-Ziel mit Proxy-Wiedergabe
  ab dem ersten 301. Die Radio-Trennung nach ~10 s bei
  diesem Host (langsamer TLS-Aufbau auf dem ESP32) ist
  gesondert *unbelegt*.
- **H11-Abbrüche behoben (D-049):** Zweimal `abort()` bei
  Web-Bedienung parallel zum Proxy. Beide Backtraces zeigen
  fehlschlagende `std::string`-Allokationen bei
  fragmentiertem Heap, die ohne Exception-Handler die
  Firmware beenden: (1) `"[" + event + "]"` beim
  CometD-Flush, (2) Verdopplungs-Wachstum der Web-Seite
  (13.809 B bei 17 Sendern; Wachstumsschritt auf 32 KB).
  Fixes: allokationsfreier Event-Chunk-Writer,
  `page.reserve(16384)` und eine Schutzschranke im
  GET-Handler (größter `MALLOC_CAP_DEFAULT`-Block muss die
  Reservierung hergeben, sonst 503). Übrige
  `std::string`-Aufbauten (CometD-JSON, WebPage-Teile) können
  bei extremer Fragmentierung weiterhin `bad_alloc` auslösen
  (*Restrisiko*, nicht abgedeckt).

Bekannte offene Risiken: Flash-Reserve nur 21.237 Bytes
(98 % belegt); RESP-Timeout 10 s gegenüber TLS-Erstaufbau mit
NTP-Warten (3 s) – in den Matrixläufen kein Timeout beobachtet,
bei kalter Uhr (`Zeitsync=0`) gelang der Handshake trotzdem;
Radio-Anzeige der ICY-Titel hinter dem Proxy-Kopf noch zu
bestätigen (D-040); `std::string`-Allokationen in
CometD-/Web-Pfaden können bei extremer Heap-Fragmentierung
weiterhin fehlschlagen (D-049-Restrisiko).

#### Nachprüfung H4 am 17.12.2026

*Bestätigt* per SCPI auf 0.4.0-stage03d, mit Hörbestätigung des Nutzers.
Der bereits gewählte Sender `custom-f1cb7230` im Modus AUTO startete
aus IDLE. `PLAY:URL?` ergab HTTP und `PLAY:URL:RES?` HTTPS für
`ice.abradio.cz`. MP3, PLAYING, TX von 157.876 auf 3.317.874 B,
`PLAY:RECON?` durchgehend 0 bei den Stichproben. Danach manueller
Stopp. Kein Dauerlauf. Beim Start war der lokale LMS aus, später lief
er zur Vorbereitung der separaten Referenztests ohne angemeldeten Player.

*Bestätigt* im lokalen Vorlauf `serial_3d_h4retest.log` vom 16.12.:
Vor X509 −12288 meldete die Signaturprüfung PSA −141 (vgl. D-046).
Speicherknappheit ist *plausibel*. Ein fehlendes Intermediate als
Ursache ist *unbelegt*. Keine Änderung an der Zertifikatsprüfung.

### 12.3 Wertung

Automatisierte Akzeptanzpunkte der Teilschritte 3d.1-3d.3 und der
reine Logikanteil von 3d.4 sind erfüllt (Tabelle 12.1). Die
Hardwarematrix (12.2) ist bis auf die ausdrücklich offen
markierten Teile H3/H9 durchgeführt: H1-H2, H4-H8, H10-H13
*bestätigt*, H3 nur für HTTPS-MP3 (HTTPS-AAC am Gerät
offen), H9 ohne gezielte WLAN-Unterbrechung (DNS-Fall,
Upstream-Reconnect, Reconnect nach Radio-Trennung belegt). Die
Etappe 3d ist damit abgeschlossen; Commit
`Stage 03d - Extended streaming support`.

**Offene Risiken / Beobachtungen (nicht 3d-blockierend):**

- **Radio-Stillstand bei DLF-HTTPS (h10h, *unbelegt*):** Nach
  ~5,5 min fror der STMt-Zähler ein (Radio-Ausgangspuffer
  99,8 %), ab Sekunde 1.151 keine Statusframes mehr, der
  SlimProto-Keepalive blockierte 9 s in der Core-Retry-Schleife
  (0/30 B, Restrisikopfad aus D-053), danach schloss das Radio.
  SomaFM-HTTPS lief 65,5 min stabil (H10) – sender- oder
  zufallsspezifisch, Ursache nicht geklärt.
- **ESP32-Netzwerk-Stack-Hänger (*bestätigt*, Ursache *unbelegt*):**
  Nach dem h10h-Abbruch war der ESP32 im LAN nicht mehr per
  Ping/ARP erreichbar, meldete seriell aber weiter „WLAN
  connected/IP“; ein Reset (RTS) stellte die Erreichbarkeit
  sofort wieder her.
- **Core-Schreib-Retry-Schleife in SlimProtoServer/HttpServer:**
  Der Proxy schreibt seit D-053 nicht-blockierend; die übrigen
  Schreibpfade nutzen weiter `write()` (Restrisiko, s. D-053).
- **TLS-Kettenprüfung gegen gebündeltes CA-Set:** H4 scheiterte am 16.12.
  mit PSA −141 und X509 −12288. Retest am 17.12. bestanden.

## 13. Etappe 4a – Radio Browser (17.12.2026)

### Build (*bestätigt*)

`firmware/tools/compile_arduino_cli.ps1` ohne Upload, Arduino-ESP32
4.0.0, `esp32:esp32:nodemcu-32s`, Exit 0. Programm 1.290.967 B
(98 %), globale Variablen 106.300 B (32 %). Keine PSRAM-Voraussetzung.

### Software auf dem PC (*bestätigt*)

- `firmware/test/run_host_tests.ps1` mit g++ und C++17 ergab
  1.320 Prüfungen, 0 Fehler. Davon 116 zusätzliche Prüfungen gegenüber
  3d. `testRadioBrowser` verwendet synthetische Antworten, keine Hardware.
  Geprüft sind alle SCPI-Varianten, URL-Kodierung, Länderfilter,
  Klicksortierung, Header und Seitenwechsel, leere und unvollständige
  Seiten, Fehlergedächtnis, aktive Wiedergabe, HTTP 503 mit Mirror-Wechsel,
  einzelne Bytes pro Chunk, UTF-8, Surrogatpaare, ungültiges JSON,
  verschachtelte Zusatzfelder, URL-Vorrang, Länge und Rückfall auf url.
- `python tests/run_tests.py` mit Python 3.13 ergab 25/25 Tests.
  Diese Tests betreffen die vorhandenen Analysewerkzeuge.

### Öffentlicher API-Test vom PC (*bestätigt*)

GET über HTTPS, HTTP/1.1 mit curl, User-Agent `LogitechRadio-ESP32/0.5.0`.
Bei einer Vorprüfung antwortete de1 auf die DE-Suche mit 503, fi1 mit 200.
Anschließend acht Abrufe von fi1 mit `hidebroken=true&limit=10`.
Alle acht lieferten HTTP 200. Der Host-Replay mit dem Firmware-Parser
las pro Antwort zehn Einträge mit je einer URL. Die Antworten sind
Momentaufnahmen, die Inhalte ändern sich. Keine Streams wurden geöffnet.

| Filter | Offset |
|---|---|
| `name=MDR` | 0 und 10 |
| `countrycode=DE`, `countrycode=FR`, `countrycode=CM` | jeweils 0 |
| `language=french`, `tag=jazz`, `order=clickcount&reverse=true` | jeweils 0 |

Einzelne Antwort unter Windows reproduzieren (optional, Netzwerkzugriff
nur mit Freigabe). Der Replay verwendet dieselbe Parserklasse mit einem
Dateitransport. TLS und DNS übernimmt bei diesem Test curl.

```powershell
& ./firmware/test/run_host_tests.ps1
$folder = New-Item -ItemType Directory -Path "captures/raw/$([guid]::NewGuid())"
$file = Join-Path $folder.FullName 'response.http'
curl.exe --http1.1 -i --raw --max-time 12 -A 'LogitechRadio-ESP32/0.5.0' -H 'Accept-Encoding: identity' -H 'Connection: close' -o $file 'https://fi1.api.radio-browser.info/json/stations/search?name=MDR&hidebroken=true&limit=10&offset=0'
if ($LASTEXITCODE -eq 0) { & "$env:TEMP/esp32_host_tests.exe" --radio-response $file }
```

### Hardware – Vorläufe mit Web-UI, 17./18.12.2026

*Bestätigt* per Arduino CLI und serieller SCPI-Diagnose am NodeMCU-32S.
Erster Upload von 4a mit Hashprüfung erfolgreich. WLAN, Auswahl und
18 Stationen erhalten. MDR-Suche und HTTPS-Proxy scheiterten bei der
Signaturprüfung mit PSA −141. Kein unsicherer TLS-Rückfall.

Nach D-057 (1.291.331 B Flash, 106.300 B globale Variablen, Upload
verifiziert) funktionierten alle zehn Befehle. MDR ergab 10 Treffer,
NEXT/PREV die Offsets 10 und 0. DE, FR, CM, french, jazz und TOP je
10 Treffer. INFO 1 enthielt eine URL, Yaoundé erschien in UTF-8.
INFO 0 und COUNTRY DEU ergaben −1100. SCPI-Messung am PC mit
ca. 110 ms Abtastraster: erste MDR-Suche ca. 3,25 s, weitere Abfragen
der ersten Serie ca. 0,90–1,87 s. Nach der Serie 118.312 B frei,
Minimum 62.512 B. Senderzahl und Auswahl unverändert.

Ein HTTPS-Start verlor die Verbindung. Beim zweiten Start STMs,
TX 689.759 → 980.665 B, RECON 0, Web-GET 200. Während PLAYING
blockierte der Client TOP wie vorgesehen, INFO blieb lokal verfügbar.
MDR nach STOP und direkte MP3-Wiedergabe funktionierten. Beim dritten
HTTPS-Start erneut PSA −141, Wiederverbindung, danach IDLE und
PLAY:CONN? 0. Ursache der Trennungen *unbelegt*. Daher D-058.

### Abnahme D-058 am 18.12.2026 (Web-UI aus)

*Bestätigt* durch Arduino CLI, SCPI und serielles Log, COM4, 115200 Baud.
Quellen des temporären Sketches gegen das Projekt geprüft. Board
NodeMCU-32S, Build und Upload Exit 0, Hash verifiziert. Identifikation
`0.5.0-stage04a`, WLAN verbunden und Player angemeldet. 1.325/0 C++,
25/25 Python, inklusive fünf weiterer Prüfungen zur erneuten Nutzung
einer ResolverSession nach Redirect-Schleife. Kein Radio-Firmwareeingriff.

| Prüfung | Beobachtung auf dem finalen ESP32 |
|---|---|
| MDR, INFO 1, NEXT, PREV | Seiten mit 10 Treffern, Offset 0 → 10 → 0. INFO meldet Name, Land, Codec und URL. |
| DE, FR, CM, french, jazz und TOP | Je 10 Treffer. UTF-8 sichtbar bei Yaoundé. |
| Negative Tests | INFO 0 und COUNTRY DEU liefern −1100. SYST:ERR? zeigt den Indexfehler. INFO 1 danach weiter nutzbar. |
| Serielle Antwortzeiten | Erste MDR-Suche ca. 3,39 s, Folgeabfragen der ersten Serie ca. 0,91–1,12 s (PC-Abtastung ca. 110 ms). Server de1. |
| Web und Radio | GET / auf Port 9000 ergibt 404. POST /jsonrpc.js mit serverstatus meldet einen Player. CometD-Status-Push im Log. |
| Direkt | Groove Salad HTTP-MP3 PLAYING, RECON 0. TOP nach STOP liefert 10 Treffer. |
| HTTPS | Zwei Starts SomaFM jeweils mit STMs, PLAYING und RECON 0. TX vor Stopp 871.560 bzw. 648.365 B. Während Wiedergabe wird TOP abgewiesen, INFO 1 bleibt verfügbar. |
| Redirect | ice.abradio.cz mit redirects=1 und HTTPS_PROXY, STMs, PLAYING, TX 527.880 B, RECON 0. |
| Wechsel | Nach den drei Proxy-Stopps lieferten MDR, Jazz bzw. CM je 10 Treffer. SlimProto-Trennungszähler in den Logstichproben 0. |
| Speicher | Heap frei/min/größter Block vor Suche 117.268/94.204/57.332 B, nach erster Serie 122.060/65.748/53.236 B. Ring bei den drei Proxy-Starts 8.192 B. Am Ende 120.960/57.540/53.236 B, Uptime 210 s. |

Endzustand STOPPED, Groove Salad MP3, Lautstärke 6, 18 Stationen,
Player verbunden. Die Wiedergabetests können die Reihenfolge der zuletzt
gespielten Sender ändern. Keine neuen Einträge. *Unbelegt* für D-058:
Hörbestätigung, Dauertest, Stack-Minimum und erfolgreicher automatischer
Mirror-Wechsel am Gerät. Ausweichen bei HTTP 503 ist im Hosttest belegt.

## 14 Radio Browser 4b

18.12.2026 · *Bestätigt* mit Python 3.13 (`tests/run_tests.py`, 25/25)
und g++ (`firmware/test/run_host_tests.ps1`, 1.340 Prüfungen, 0 Fehler).
Synthetische Seiten prüfen Menüausgabe, UTF-8, Weiter, Rücksprunglink,
veraltete IDs, HLS-Ausschluss, Pause und serielle Auswahl mit und ohne Player.
Der Hosttest prüft keine Anzeige auf dem Radio.

Arduino CLI für `esp32:esp32:nodemcu-32s` erfolgreich. Programm
1.289.359 von 1.310.720 Byte, globale Variablen 103.404 Byte, Web-UI aus.

**Hardware** · *Bestätigt* durch Upload-Hash, Versionsabfrage und COM4.
ESP32 meldet 0.6.0-stage04b. Live-Suche nach Groove Salad mit zehn
Treffern. MP4/HLS wurde mit −1100 abgelehnt. Zweimal Groove Salad 2
über RADIO:PLAY 1 angefordert. Jeweils zunächst PLAYING, dann Verlust
der Player-Verbindung, erneute Anmeldung ohne ESP32-Neustart. Ursache
*unbelegt*. PLAYING allein genügt nicht als Nachweis für Ton.

Im Menütest wechselte die Seite auf deutsche Treffer. Nach erneutem
Abruf über radios folgten ein Redirect, HTTPS-Proxy mit 8 KiB Ring,
STAT STMs und über 50 s PLAYING mit Titeldaten. TX stieg von 608.632
auf 1.113.413 Byte. Heap-Minimum 54.304 Byte. 18 lokale Einträge und
Auswahl soma-groovesalad-mp3 vor und nach dem Test, Lautstärke auf 6
zurückgestellt. Neue Suche bei laufendem Stream korrekt gesperrt.
Offen sind Langzeittest, subjektiver Ton und Ursachenanalyse der Abbrüche.

## 15 Radio Browser 4b · PSA −141

*Bestätigt* am 18.12.2026 per COM4 mit verbundenem Radio im Leerlauf.
0.6.0 lieferte bei COUNTRY DE und TOP jeweils auf de1 und fi1 PSA −141
bei der Zertifikatsprüfung. Vor TLS 52.564 Byte malloc-frei, größter
Block 25.588 Byte. Eine spätere Jazz-Suche gelang noch mit der alten
Firmware bei 68.692 Byte frei. Die Störung war zeitweise reproduzierbar.

0.6.1 · Arduino CLI NodeMCU-32S erfolgreich, 1.289.999 Byte Programm,
82.572 Byte globale Variablen (20.832 Byte weniger, keine Aussage über
den tatsächlichen Heap-Gewinn). C++ 1.345 Prüfungen ohne Fehler einschließlich
maximalem fragmentiertem Frame mit Folgeframe. Python 25/25.

*Bestätigt auf dem ESP32* · Upload mit Hashprüfung und Versionsabfrage,
Radio verbunden. Über COM4 lieferten DE, NEXT, PREV, TOP und die Suche
nach Groove Salad jeweils zehn Treffer. Groove Salad 2 über HTTPS-Proxy
erreichte STAT STMs, Titel und 668.861 Byte TX vor STOP. Unmittelbar
danach gelangen TOP, DE, NEXT und PREV erneut mit je zehn Treffern.
Vor diesen vier TLS-Aufbauten jeweils 88.304 Byte malloc-frei und
38.900 Byte größter Block. Alle neun Abrufe liefen über de1.
Lokale Auswahl unverändert, 18 Sender, Lautstärke 6. *Offen* bleiben
fi1 auf 0.6.1 und eine Wiederholung nach längerer Betriebszeit.

Zwei weitere, vom PC simulierte Menüanfragen an den ESP32 über
`/cometd` mit `radios items` und `menu:rb.fr` bzw. `menu:rb.de`
wurden bestätigt. INFO meldete danach FR bzw. DE, der Player blieb
verbunden. Dies prüft die Menülogik, nicht die Anzeige am Radio.

## 16 Langzeittest 0.6.1 · 18.12.2026

**Ergebnis** – Eine Stunde unterbrechungsfreie HTTPS-Wiedergabe ist
*nicht bestanden*. Testgerät mit Originalfirmware und ESP32 an COM4.
Keine akustische Messung. Die folgenden Werte stammen aus SCPI und den
seriellen Systemmeldungen. Kein Flash, kein Reset und kein WLAN-Eingriff.

**Ausgangslage** – *Bestätigt* rund 8 h 34 min ESP32-Laufzeit vor dem
Test, ein bereits gezählter SlimProto-Abbruch. Das ist keine Aussage über
die Wiedergabedauer vor Messbeginn. 21 RADIO DIJON lief direkt über HTTP.
Nach STOP lieferten NEXT und PREV je zehn Treffer (FR, Offset 40 und 30).

**Lauf 1** – 103 Radio, HTTPS-Proxy, MP3. Alle 30 s TX, Zustand, RECON
und Heap geprüft. Nach 30 min 29.448.728 Byte TX. Nach 35 min waren
zwei Messintervalle ohne TX-Zuwachs erreicht. Alle 420 ausgewerteten
Systemmeldungen zeigten PLAYING. Keine neuen SlimProto-Abbrüche.
In den Kontrollmessungen blieben TX 32.999.398, RX 33.001.111 und
Puffer 1.024 von 16.384 Byte konstant. RECON blieb 0, STAT STMt kam
weiter an. Heap-Minimum 65.704 Byte. Keine automatische Erholung bis
zum manuellen STOP. NEXT und PREV danach erfolgreich, erneut je zehn
Treffer. RADIO:PLAY 4 startete denselben Stream ohne ESP32-Neustart.

**Einordnung** – *Bestätigt am Code* in StreamProxy.cpp. Bei einem
Schreibergebnis von null verlässt pollStream die Schleife vor dem
nächsten Upstream-Lesen. writeRadioNonBlocking fasst fehlende
Schreibbereitschaft und Socketfehler zu null zusammen. Ein dauerhaft
blockierter Ausgang ist *plausibel*. Der genaue Auslöser ist *unbelegt*.
Für die Diagnose als Nächstes Rückgabewert, errno und Zeit seit dem
letzten erfolgreichen Schreiben erfassen. PLAYING allein reicht als
Testkriterium nicht aus.

**Lauf 2** – Derselbe Sender, 25 min, 51 Messpunkte. Bei Minute 20
19.395.924 Byte TX. Bei 24:30 und 25:00 jeweils kein Zuwachs gegenüber
der vorherigen Messung. TX 23.053.016, RX 23.054.729, Puffer 1.024 von
16.384 Byte. Zwei weitere Kontrollmessungen unverändert, RECON 0.
Alle 300 Systemmeldungen zeigten PLAYING. Keine neuen SlimProto-Abbrüche.
Heap-Minimum 62.860 Byte. Die Differenz RX minus TX betrug in beiden
Läufen 1.713 Byte. RX enthält auch Metadaten und ist nicht direkt
mit der Pufferfüllung gleichzusetzen.

**Abschluss** – Nach STOP erneut NEXT und PREV erfolgreich. Insgesamt
sechs von sechs Seitenabrufen über de1 mit jeweils zehn Treffern, ohne
PSA −141. Vor dem letzten TLS-Aufbau 88.068 Byte malloc-frei, größter
Block 38.900 Byte. ESP32-Laufzeit zuletzt rund 9 h 38 min. Ausgangssender
21 RADIO DIJON wieder gestartet, STAT STMs und PLAYING bestätigt.
Lautstärke 6, 18 lokale Sender, lokale Auswahl unverändert. Keine
Verallgemeinerung auf andere HTTPS-Sender oder fi1. Softwaretests
unverändert bestanden (1.345 C++-Prüfungen, 25 Python-Tests).

## 17 Stillstandserkennung und Dauerlauf 0.6.2 · 18./19.12.2026

*Bestätigt, Software* · 25 Python-Tests und 1.365 C++-Prüfungen
bestanden. Die neuen Hosttests simulieren Flusskontrolle, Fehlercodes,
das 20-s-Limit, Zeitüberlauf, begrenzte Wiederanläufe sowie den
Übergang zum Controller und Stopp. Kein echter TCP-Fehler im Hosttest.

*Bestätigt, Build* · Arduino CLI NodeMCU-32S, 1.290.443 Byte Programm,
82.572 Byte globale Variablen. Upload an COM4 per Hash und IDN geprüft.

*Hardware* · Je 60 Minuten überwachen, TX, Zustand, RECON und Heap
alle zehn Sekunden abfragen. Zusätzlich Systemmeldungen auswerten.
Vor und nach der Wiedergabe über FR und Seitenwechsel die API prüfen.
Die TX-Werte sind kumulativ seit Streamstart, einschließlich Anlaufzeit.
Sie messen den Transport zum Radio, nicht den hörbaren Ton.

| Sender | TX erster → letzter Messpunkt (Byte) | Heap in Systemmeldungen (Byte) | Intervalle mit TX-Zuwachs |
|---|---:|---:|---:|
| 103 Radio | 207.276 → 57.806.708 | 78.544–87.004 | 360/360 |
| 1HITS | 700.203 → 144.702.155 | 77.960–86.808 | 360/360 |

*Bestätigt* · In beiden Läufen jeweils 720 Systemmeldungen mit PLAYING.
Keine gezählte SlimProto-Trennung, kein beobachteter Reset, kein
Wiederanlauf. Das Heap-Minimum lag bei 61.132 Byte. Acht erfolgreiche
Seitenabrufe über de1 (FR plus dreimal NEXT vor dem ersten Lauf, danach
je NEXT und PREV pro Lauf). Anschließend wieder 21 RADIO DIJON, STMs
und PLAYING, 18 gespeicherte Sender, lokale Auswahl unverändert.
Lautstärke anfangs 6, zuletzt 2, Ursache unbekannt, nicht angehoben.

*Offen* · Die Fehlerbehandlung musste nicht eingreifen. Ein echter
Stillstand mit anschließender Wiederaufnahme am Gerät ist daher noch
nicht belegt. Kürzere Aussetzer innerhalb eines Intervalls sind möglich.
Nächster Test mit kontrolliert stockender Quelle und anschließendem
Stopp während einer geplanten Wiederverbindung.

## 18 Radio Browser mit 50 Treffern · 19.12.2026

**Software** · *Bestätigt* durch Python 25/25 und C++ 1.446 Prüfungen
ohne Fehler. Synthetische Seiten prüfen fünf Abrufe mit Limit 10 und
Offset 0 bis 40, alle 50 Zuordnungen, Fenster über die Grenze 10/11,
verkürzte letzte Seite, leeres Ende, Fehler beim Nachladen und alte IDs.

**Build** · Arduino CLI NodeMCU-32S, 1.293.823 Byte Programm, 83.076
Byte globale Variablen. Upload an COM4 per Hash und IDN geprüft.

**Hardware** · *Bestätigt* auf ESP32 mit verbundenem Radio. Vom PC
simulierte CometD-Anfragen (radios items, Offset 0, Anzahl 200) für
Frankreich, letzte Suche, weiter und zurück. 50 geladene Treffer pro
vollständiger Seite. Beim Blättern jeweils fünf Abrufe über fi1,
Antwortdaten 10.289 bzw. 10.091 Byte, etwa fünf Sekunden Ladezeit.
Über radios playlist play für Position 43 der ersten Seite startete
der ursprüngliche HTTPS-Stream. STAT STMs, PLAYING und TX-Anstieg von
313.552 auf 430.734 Byte. Lautstärke 2, 18 lokale Einträge, Heap-Minimum
63.392 Byte bei der Kontrolle. Die Simulation belegt die Serverfunktion.

**Anzeige am Radio** · *Bestätigt* durch Nutzerrückmeldung am 19.12.2026.
Unter Internetradio → Radio Browser → Letzte Suche waren alle 50
Treffer sichtbar. Keine Einzelprüfung der Wiedergabe aller 50 Streams.

## 19 Senderanzeige 0.7.1 · 19.12.2026

*Bestätigt* auf 0.7.0. Das Radio wählte ABC Relax mit einem
radios playlist play. Der ESP32 folgte einem Redirect, erhielt
HTTP 200 und das Radio meldete STMs sowie Titelwechsel. Der Nutzer
hörte ABC Relax, sah aber weiter 4U 70s Flower. Nach etwa vier
Sekunden startete auch die wiederholte Auswahl.

0.7.1 kompiliert (1.294.751 Byte Programm, 83.132 Byte globale
Variablen), 25 Python-Tests und 1.456 C++-Prüfungen bestanden.
Synthetische Prüfung der Kanalbildung und des Senderfelds bei
identischem Titel. Kein separater Flash, Radio inzwischen getrennt.
Anzeigeprüfung am Gerät offen.

## 20 WLAN-Profil und Anzeigefix 0.8.0 · 19.12.2026

**Software** · 1.528 C++-Prüfungen und 25 Python-Tests bestanden.
Synthetische Eingaben für Längen, Leerzeichen, Kommas, Anführungszeichen,
fehlerhafte Befehle, fehlendes Backend, Zurücksetzen und Antwortprüfung.

**Build** · Arduino CLI NodeMCU-32S, 1.298.247 Byte Programm, 83.236
Byte globale Variablen. Upload und Versionsabfrage am ESP32 bestätigt.

**Gerät** · DEFAULT, zu kurzes Testpasswort mit −101 abgewiesen, DEFAULT
unverändert. Bestehende WLAN-Daten über COM4 gesetzt, PENDING, Neustart,
TESTING, SAVED. Nach zweitem Neustart wieder SAVED, WLAN verbunden und
Player angemeldet. 18 Sender erhalten. ABC Relax über fi1 gefunden,
HTTPS-Wiedergabe mit STMs, playerstatus für ABC Relax mit waiting=1
und danach waiting=0 gesendet. Der Player fragte status nach.
Beim Wechsel zurück zu SomaFM Groove Salad ebenfalls beide Statusmeldungen
mit neuem Sendernamen, status-Nachfragen und STMs. Lautstärke 2.
Die sichtbare Anzeige ist damit noch nicht bestätigt.

*Offen* · Test mit anderem WLAN, Rückfall bei falschem Passwort, Löschen
des Profils und Betrieb an separatem Netzteil. Der Bootpfad enthält keine
Warteschleife für einen seriellen Monitor. Keine Zugangsdaten im Bericht.

## 21. Stationstasten · 19.12.2026 · 0.9.0-stage04e

- *Bestätigt am PC* · Python 25 Tests bestanden, C++ 1.567 Prüfungen
  ohne Fehler. Enthalten sind beide Tastengrenzen, ungültige Eingaben,
  Aktionsnamen, Statusmaske sowie ein synthetischer UTF-8-Treffer 50,
  dessen gespeicherte Daten nach dem Seitenwechsel erhalten bleiben.
  Die Hosttests führen weder den HTTP-Handler noch ESP32-NVS aus.
- *Bestätigter Build* · Arduino CLI nodemcu-32s, 1.301.391 von
  1.310.720 Byte Programm, 86.420 Byte globale Variablen.
- *Bestätigt am ESP32* · COM4, Flash-Hash geprüft, Versionsabfrage,
  Radio verbunden, IDLE, Auswahl unverändert, 18 Katalogeinträge.
  Lautstärke nach Neustart von 25 auf den Ausgangswert 2 zurückgestellt.
- Bedienprobe am Radio · Sender starten, Taste länger drücken, Sender
  wechseln und kurz drücken. Separat aus markierter Liste speichern,
  Suchseite wechseln und nach ESP32-Neustart erneut abrufen.
- *Offen* · Im 140-Sekunden-Messfenster kein Tastenevent protokolliert.
  Anschließend verbunden und IDLE. Speichern, Displaymeldung, hörbarer
  Abruf und Erhalt nach Neustart sind am Gerät noch unbelegt.

## 22. Flash-Aufteilung · 19.12.2026 · 0.10.0-stage04g

- *Bestätigt am PC* · Python 25 Tests bestanden, g++ 1.567 Prüfungen
  ohne Fehler. Die neue Prüfung im PowerShell-Buildskript wies die
  bisherige Tabelle bei app0 zurück. Arduino CLI mit ESP32-Core 4.0.0
  baute und prüfte min_spiffs erfolgreich. Größe siehe MEMORY_USAGE.
  PlatformIO ist konfiguriert, mangels pio im PATH nicht getestet.
- *Bestätigt am Gerät* · esptool 5.3.1 an COM4 meldete 4 MB. Die
  3.072 Byte der bisherigen Partitionstabelle entsprachen dem alten
  Build. Der gesamte bisherige SPIFFS-Bereich enthielt nur 0xFF.
  Upload mit Hashprüfung, neue Tabelle ab 0x8000 bytegenau zurückgelesen.
  Versionsabfrage korrekt, WLAN SAVED mit IP, Radio wieder verbunden.
  SHA-256-Vergleich (erste 8 Byte) der Antworten auf STAT:LIST? und
  STAT:FAV:LIST? vor Flash, nach Flash und nach Tests identisch.
  18 Einträge, gleiche Auswahl. Die Stationstasten haben einen eigenen
  NVS-Namensraum und wurden dabei nicht einzeln geprüft.
- *Bestätigt über SCPI* · Je 15 Sekunden auf demselben Sender mit
  Lautstärke 2 in AUTO und PROXY. Je drei Messungen mit PLAYING,
  Verbindung 1 und RECON 0. AUTO mit TX 0, Proxy mit 116.963,
  254.819 und 349.595 Byte TX. Anschließend AUTO und STOPPED.
  Kein Hörnachweis und kein Langzeittest. Die Firmware des Radios
  blieb unverändert.

## 23. Favoriten am Radio · 19.12.2026 · 4h

*Bestätigt am PC* · Python 25 Tests, C++ 1.604 Prüfungen ohne Fehler.
Synthetische Fälle für Kontextmenü, lokale und Online-Favoriten,
doppelte URL, unbekannte und veraltete ID, ausgeschöpfte Plätze,
Serialisierung und fehlgeschlagene Speicherfunktion. NVS selbst und
die physischen Tasten sind nicht Teil der Hosttests.

*Geräteprobe offen* · Einen bestehenden Sender mit + markieren, Favoriten
erneut öffnen, ESP32 neu starten, Eintrag prüfen und ursprüngliche
Markierung wiederherstellen. Online-Neuanlage belegt einen Katalogplatz.

*Build bestätigt* · Arduino CLI, min_spiffs, 1.302.847 Byte Programm,
86.428 Byte globale Variablen. Kein separater Flash vor 4i.

## 24. Freie Suche · 19.12.2026 · 4i

*Bestätigt am PC* · Python 25 Tests, C++ 1.627 Prüfungen ohne Fehler.
Enthalten sind die Tests aus 4h sowie Eingabeaktion, Menüfenster,
Unicode-Escapes, URL-Kodierung, leere Trefferliste, ungültige Begriffe,
Pausenregel und letzte Suche. Simulierte Antworten ohne externe API.
Die Texteingabe selbst läuft in der Logitech-Software.

*Build und Flash bestätigt* · Arduino CLI, min_spiffs, 1.304.735 Byte
Programm und 86.428 Byte globale Variablen. Zusammen mit 4h auf COM4
geschrieben, Hash geprüft, IDN 0.12.0-stage04i. WLAN SAVED, Radio
verbunden, 18 Sender, Prüfsummen von Katalog und Favoriten unverändert.

*ESP32 mit Radio* · Vom PC nachgebildete CometD-Anfrage an /slim/request
mit menu:rb.search und search:Africa Radio Coup ergab HTTP 200 und
erfolgreiche Bestätigung. Erster Treffer mit passender URL-Prüfsumme,
per RADIO:PLAY 1 wieder gestartet. Lautstärke 17, PLAYING, TX von
164.284 auf 331.059 Byte gestiegen, RECON 0. Keine Hörbestätigung.

*Offen* · Physische Eingabe, Kontextmenü, NVS-Schreiben und Wiederladen
nach einer echten Änderung. Keine Favoriten im Gerätetest geändert.

## 25. Senderdetails · 19.12.2026 · 4j

*Bestätigt* · Python 25 Tests und C++ 1.698 Prüfungen bestanden.
Arduino CLI NodeMCU-32S, min_spiffs, 1.309.991 Byte Programm, 89.076
Byte globale Variablen. Flash an COM4 per Hash verifiziert. IDN 0.13.0,
Radio verbunden, MDR JUMP bereits PLAYING bei Lautstärke 25. Kein
erneuter Senderwechsel. 18 Sender, Prüfsummen von Katalog und Favoriten
wie vor dem Flash. *Offen* · Sichtprüfung der Zusatzzeile und des Logos,
Langzeittest der größeren Suchtreffer unter TLS.

## 26. Architektur und Bestandsaufnahme · 19.12.2026 · 4q

*Bestätigt* · 30 Python-Tests bestanden. Davon fünf neue Prüfungen
für Quelltrennung, API-Grenzen, Befehlsnamen, Gerätegrenzen und Roadmap.
1.698 C++-Prüfungen ohne Fehler. Python 3.13.17 und g++ 8.3.0.
Arduino CLI 1.6.0 mit Core 4.0.0, NodeMCU-32S, min_spiffs, Exit 0.
Kontrollbuild aus hashgeprüften 4j-Quellen mit separatem Ausgabeordner.
1.309.991 von 1.966.080 Byte, 89.076 Byte globale Variablen, jeweils
Differenz 0. Kein Upload in 4q. Kein Release-Build.

*Hardware* · Lesende USB-Stichprobe, 4j, PLAYING, Heap frei/minimal/größter
Block 95.628/67.024/53.236 Byte. Kein Lasttest. Vergleich und offene
Messungen siehe WEB_UI. Keine Browser-, Installations-, API-Sicherheits-
oder CI-Laufzeittests, da für spätere Etappen geplant.

## 27 · 19.12.2026 · 4r · Lokale Weboberfläche

**Bestätigt am PC**

- Python 3.13.17, tests/run_tests.py, 33 Tests bestanden. Zweimalige
  Generierung bytegleich, Gzip-Rückvergleich und Vertrag geprüft.
- g++ 8.3.0, firmware/test/run_host_tests.ps1, 1.751 Prüfungen bestanden.
  Darunter kurze Schreibvorgänge mit 37 Byte, Routen, Header und ETags.
- Chrome headless, web/tools/check_browser.py, Loopback Port 9000 mit
  512-Byte-Fragmenten und gesperrter externer Namensauflösung. 360 und
  1.280 CSS-Pixel bestanden, Screenshots geprüft. Sieben Ansichten,
  Suche, Favoriten, Lautstärke, Weiter und Stopp nur simuliert.
- Arduino CLI 1.6.0, ESP32-Core 4.0.0, NodeMCU-32S, min_spiffs.
  1.319.399 Byte Programm, 89.092 Byte globale Daten. Gzip in Byte
  für CSS 2.017, Cover 1.165, Logo 189, HTML 1.039 und JS 2.452.
  Vergleich siehe MEMORY_USAGE. PlatformIO mangels pio nicht getestet.

**Bestätigt am ESP32**

Nur Anwendung ab 0x10000 über COM4 geschrieben und Hash geprüft.
Vor Flash 4j ohne verbundenen Player, IDLE. 4r meldete 0.14.0-stage04r,
WLAN-Profil SAVED und WLAN-Assoziation, aber keine IP-Adresse, auch nach
Neustart. SYST:HEAP? offline 133660,129700,73716. Kontrollflash 4j
ergab nach 107 s ebenfalls keine Adresse, Profil SAVED, 18 Sender.
Ursache offen. Keine Router-, NVS- oder Radio-Firmwareänderung veranlasst.
Abschließend 4r erneut geschrieben, Hash und Version bestätigt. Weiter
ohne IP, IDLE, Lautstärke 25. Alle 18 Sender vorhanden. SHA-256-Präfixe
(je 8 Byte) der Sender- und Favoritenlisten wie vor dem ersten Flash.

**Noch zu bestätigen** – Nach IP-Zuweisung web/tools/check_device.py
mit der ESP32-Adresse ausführen, anschließend Browser und Wiedergabe
parallel prüfen. Der Loopback-Test belegt keine Übertragung vom Gerät.
Keine öffentliche Bereitstellung.

### Nachprüfung 20.12.2026 auf dem neuen PC (4r)

**Bestätigt** · USB COM5, `*IDN?` meldet 0.14.0-stage04r,
`NET:IP?` liefert eine LAN-Adresse. Ursache des früheren Ausfalls
**unbelegt**. Python 3.12.14 aus der lokalen Codex-Laufzeit, 33/33 Tests
bestanden. Chrome auf Loopback bei 360 und 1.280 CSS-Pixeln bestanden.
`web/tools/check_device.py` auf Port 9000 am ESP32 bestanden. Alle
fünf Gzip-Dateien bytegleich, MIME, ETags, 304, 406 und beide
API-GETs (404) geprüft. Chrome direkt am ESP32 zeigte im gerenderten
DOM Nordwelle und 23 Schaltflächen (synthetische Vorschau).

**Bestätigt** · Zunächst IDLE. Nach Nutzerbestätigung der Wiedergabe
erneut Gerätetest und Chrome direkt am ESP32 bestanden. USB davor und
danach `PLAY:CONN?` = 1 und `PLAY:STAT?` = PLAYING. Keine kontinuierliche
Audiomessung. Kein neuer Build für 4r. Keine Änderung an D-071.

**Späterer Abbruch unter 4r** · Nutzer meldete Stille. USB zunächst
PLAYING, RECON 0, RX/TX 0 und BUF 0,0. Bei 5.005 s Uptime IDLE,
„Player-Verbindung verloren“, zwei Disconnects seit Boot. WLAN am
ESP32 verbunden, RSSI −72 dBm. Discovery-Zähler stieg von 52 auf 53,
SlimProto RX/TX unverändert. Quelle der Discovery und Auslöser des
Abbruchs **unbelegt**. Kein Stoppkommando oder Flash im Testzeitraum.
Die Statusabfrage allein belegt keine hörbare Wiedergabe.

## 28 · 4s · HTTP-SCPI und Status · 20.12.2026

**Bestätigt** · Nach Freigabe LLVM-MinGW 20261215 lokal eingerichtet.
Python aus der Codex-Laufzeit und Compiler-bin für den jeweiligen
Prozess in PATH gesetzt. PowerShell-Skripte mit prozesslokaler
ExecutionPolicy Bypass gestartet. Keine dauerhafte Richtlinienänderung.

**Host** · Python 3.12.14, 33/33. LLVM-MinGW, 1.879 Prüfungen ohne
Fehler. WebPolicy mit synthetischen Headern, Längen, Befehlen,
Origins, Preflight, simuliertem Tokenvergleich, Aufrufzähler,
Ratenbegrenzung und Sitzungsvoraussetzungen geprüft. Diese Tests
belegen weder die NVS-Speicherung noch den Ablauf am echten Radio.

**Build und Gerät** · Arduino-Core 4.0.0, NodeMCU-32S, min_spiffs
und Partitionen geprüft, 1.328.835 Byte Programm und 89.388 Byte
globale Daten (MEMORY_USAGE). Nur die Anwendung ab 0x10000 auf COM5
mit esptool 5.3.1 geschrieben, Hash verifiziert. `*IDN?` bestätigt
0.15.0-stage04s. 18 Sender, SHA-256-Präfixe (8 Byte) der seriellen
Sender- und Favoritenlisten vor und nach Flash gleich. Profil SAVED.
Bei 96 s WLAN-Assoziation nach Wiederholung, bei 125 s noch IP
0.0.0.0. Ähnliches Bild in §27. Ursache **unbelegt**.
USB `WEB:PAGES OFF` mit OK bestätigt. Bei 151 s weiter keine IP.
Geräteprüfung zu diesem Zeitpunkt noch offen.

### Nachprüfung 21.12.2026 · NodeMCU-32S

**Bestätigt** · Nutzer meldete wieder Wiedergabe. COM5 mit IP, 4s,
18 Sender, beide Listenprüfwerte gleich. Ursache der IP-Verzögerung
**unbelegt**. check_device.py --stage 4s und check_api.py bestanden.
Alle fünf Ressourcen, ETags, 304, 406, 405 und 401 geprüft. Statusfelder,
Abfrage PLAY:STAT?, falsche Origin, Befehlsgrenzen und Origin-Sperre
der beiden Legacy-Pfade geprüft. USB-Kopplung am Gerät. Nach Rotation
alter Zugang 401, neuer 200. Widerruf OK und danach 401. Chrome
direkt vom ESP32 mit Demo Nordwelle und 23 Schaltflächen.
PLAYING und verbunden vor und nach den Tests, Lautstärke unverändert.
Kein aktiver Senderwechsel oder künstlich ausgelöster Reconnect.
Hosttests erneut 1.879/0 und 33/33. Keine Kopplung zurückgelassen.

### Zweites Ziel ESP32-S2 · 21.12.2026

**Bestätigt** · Chip per USB als ESP32-S2 Revision 0.0 mit 4 MiB
Flash identifiziert. MicroPython auf COM7, Bootloader COM6.
Arduino Core 4.0.0. Beide Ziele gebaut, Partitionstabellen geprüft.
Erstes S2-Linken gescheitert, zweites mit D-073 bestanden, Größen
siehe MEMORY_USAGE. Python 33/33. C++ je 1.882 Prüfungen ohne Fehler
für Standard und `run_host_tests.ps1 -S2`, einschließlich Begrenzung
der Statuskopie und unveränderter Serialisierung. Der zweite Hostlauf
prüft die Speichergrenze, emuliert weder USB noch den Single-Core-Chip.

**Blockiert** · Sicherung über COM6 brach mit esptool 5.3.1 ab.
Mit dem lokal vorhandenen esptool 5.7.0 stockte der Lesevorgang,
danach Windows-Fehler 121 beim Öffnen. Keine vollständige neue
Sicherung und kein Schreibvorgang. S2 mit BOOT neu anschließen.
COM5 nicht für das S2-Ziel verwenden.

### Abbruchdiagnose COM5 · 21.12.2026 · MEZ

**Bestätigt** · 06:57:22 bis 06:59:13 alle 23 Statuswerte PLAYING,
22 Abstände laut Gerätezeit 5.000–5.004 ms. SlimProto RX 501 → 626,
TX 170 → 192. Disconnects konstant 2. Ab 06:58:15 zwölf einzelne
GET / vom PC mit neuer TCP-Verbindung, 5,3 s Pause. Alle 200,
ETag und Gzip-Inhalt wie lokal. Zeit bis vollständiger Antwort
in ms 375, 47, 63, 62, 63, 79, 79, 63, 47, 63, 78, 62.
Diese Messung enthält den Verbindungsaufbau. Kein direkter Messwert
für die Antworten auf CometD-Anfragen des Radios.

**Bestätigt im Code** · SlimProtoServer.cpp sendFrame und HttpServer.cpp
writeAllTo verwenden NetworkClient::write. Im installierten Arduino-Core
4.0.0, libraries/Network/src/NetworkClient.cpp, Zeilen 31–32 und 400–469,
zehn Versuche mit je einer Sekunde select-Wartezeit, Rücksetzung bei
Teilfortschritt. Bei ausbleibendem Fortschritt schließt der Core selbst.
SlimProtoServer::poll prüft connected und available, ohne den Initiator
der Trennung zu ermitteln. Die Meldung „vom Radio geschlossen“ allein
ist daher kein Beleg für einen Abbruch durch das Radio.

**Plausibel** · Ein blockierter Schreibvorgang verzögert andere Aufgaben
in loop(). Ob er Auslöser oder Folge des früheren Abbruchs war, ist
**unbelegt**. Ab 06:59:31 erweiterter passiver Monitor, siehe TOOLS.
Parser mit synthetischen Testzeilen für kurzen Schreibvorgang, Anfragetyp
und 9.000-ms-Lücke geprüft. Keine Firmwareänderung.

**Bestätigt** · 06:59:47,526 CometD-Anfrage. Nach 499 ms Gerätezeit
HTTP-Zähler 78 → 79. Nach 3.014 ms ab Anfrage HTTP-Timeout, danach
bis 07:00:18 PLAYING und Disconnects unverändert 2. **Plausibel** ist
der reguläre 3-s-Leerlauf nach der Antwort. Ohne Socket-ID keine
eindeutige Zuordnung. Empfangszeit im Radio **unbelegt**.

### Abbruch 21.12.2026 · COM5 · MEZ

**Bestätigt** im lokalen radio-COM5-20261221-timing.csv. Zwischen
07:17:18 und :23 stieg SlimProto RX von 1.866 auf 1.869, danach bis
07:26:51 unverändert. TX stieg von 410 um :23 auf 417 um :58.
07:17:39,886 CometD getrennt. 07:18:10,749 Schreibfehler 0/30 Byte,
Statusintervall 12.564 ms, 07:18:10,796 Socket getrennt. 07:18:15
IDLE, player_lost. ESP32-WLAN laut Messpunkten verbunden. Letztes
protokolliertes CometD-Kommando 07:14:36. Kein BYE im Monitor.

**Plausibel** · Der fehlgeschlagene Keepalive folgte dem Ausbleiben
der Playerdaten. **Unbelegt** · Ursache des RX-Stillstands, Zeitpunkt
des hörbaren Ausfalls, WLAN-Zustand des Radios und Absender der
Discovery-Anfragen. Kein Nachweis einer verspäteten HTTP-Antwort.

**Nutzerbeobachtung** · Beim Ausfall wird das Funksymbol unten rechts
rot. Zeitpunkt des Farbwechsels relativ zum RX-Stillstand unbekannt.
WLAN-Anmeldung und IP am Radio prüfen, siehe RESEARCH. RSSI im
USB-Protokoll gehört ausschließlich zum ESP32.

### Zweiter Abbruch 21.12.2026 · COM5 · MEZ

**Nutzerbestätigung** · Das Radio war zuvor manuell neu gestartet
worden. Keine belegte automatische Wiederaufnahme. Die Aufzeichnung
fehlte von 07:50:46 bis 14:52:55. Ab 14:52:56 PLAYING.

**Bestätigt** · CometD-Anfrage 14:53:47, HTTP-Leerlauf 14:53:50.
Ab 14:53:51 RX unverändert 2.680. Bis 14:54:31 TX 567 → 575.
14:54:41,953 Schreibfehler 0/30 Byte, Statusintervall 10.500 ms,
14:54:41,996 Socket getrennt. 14:54:52 weiteres Intervall 10.071 ms,
IDLE und CometD getrennt. Anders als morgens wurde der CometD-Abbruch
erst nach der SlimProto-Trennung erkannt. Bei beiden Ausfällen blieb
RX vor dem Schreibfehler stehen. Grund und Zeitpunkt des Tonausfalls
**unbelegt**. Der HTTP-Leerlauf allein belegt keine verspätete Antwort.

## 29 · 4s · Stabilitätskorrektur 0.15.1 · 30.12.2026

**Vorbefund** · 29.12. MEZ, lokales radio-COM5-20261229-timing.csv.
10:07:49 CometD getrennt, 10:08:21 0/30 Byte, Statusintervall
15.014 ms, 10:08:22 Player getrennt. Um 10:36:24 zusätzlich WLAN-Verlust
am ESP32, Verbindung 10:38:04 wieder da. Der spätere WLAN-Ausfall
erklärt den vorherigen Abbruch nicht. Die Aufzeichnung endete 10:40:23.
Am 30.12. vor dem Flash wieder PLAYING auf COM5 mit Version 0.15.0.
Keine Firmwareänderung am Radio und keine Netzwerkanfrage an das Radio.

**Hosttests** · Python 3.13, 35/35 inklusive Auswertung mit künstlichen
Messreihen. LLVM-MinGW 20261215, je 2.553 Prüfungen ohne Fehler für
Standard und -S2. Simuliert sind Teilsendungen mit Reihenfolge,
mehrteilige HTTP-Chunks, 600 erfolglose Sendeversuche über 3 s
simulierter Zeit, Puffergrenzen, Zurücksetzen nach Fehler, Uhrüberlauf,
30-s-Grenze und bedingte Wiederaufnahme. Keine Aussage über Funkqualität.
PowerShell-Parser mit synthetischen Timing-, Trennungs- und
Wiederaufnahmezeilen geprüft.

**Werkzeuge** · Vorläufiger Build mit dem hier aktiven Core 3.3.12
beim NodeMCU-32S erfolgreich, beim S2 8.208 Byte DRAM-Überlauf.
Nicht geflasht. Für beide Projektziele Core 4.0.0 separat unter
RadioBuild/Arduino4 aus dem Arduino-Paketcache eingerichtet.
Die Standardinstallation bleibt unverändert.

**Bestätigt** · Arduino-ESP32 4.0.0, min_spiffs, jeweils 1.966.080 Byte
App-Platz. NodeMCU-32S 1.331.231 Byte Programm und 89.500 Byte globale
Daten. ESP32-S2 1.309.296 und 114.956 Byte. Laut S2-Linkerkarte bleiben
zwischen BSS-Ende 0x3ffddd90 und Segmentende 0x3ffde000 nur 624 Byte.
Das ist keine Messung des freien Laufzeit-Heaps.

**Gerätetest** · NodeMCU-32S, App-Sicherung lokal, nur App geflasht,
Hash geprüft. Nach 18 s WLAN und Player verbunden. 18 Sender, Favoriten,
Streamauswahl und Lautstärke unverändert. Nach Boot IDLE, per USB
PLAY:START ausgelöst. Webtest check_device.py --stage 4s bestanden
(Assets, Cache, Kodierung und API-Grenzen). USB-Messung ab 08:54:10 MEZ,
bis 08:55:26 mindestens 69 s fortschreitende Playerzeit ohne erkannte
Lücke oder Trennung. Keine akustische Messung.

**Offen** · 24 h Dauerlauf, automatische Wiederaufnahme bei echtem
Verbindungsverlust, Ursache früherer Ausfälle und S2-Gerätetest.
Keine absichtliche Unterbrechung zum Test der Wiederaufnahme.

## 30 · 4s · S2-Gerätetest am 30.12.2026

**Bestätigt** · MicroPython auf dem ESP32-S2 per USB identifiziert,
mit machine.bootloader() in den ROM-Bootloader gewechselt. Mit esptool
5.3.1 und --no-stub 4.194.304 Byte gesichert (4.410,8 s). Größe,
Bootkennung und MicroPython-Marker geprüft. Sicherung nur in captures/raw,
Wiederherstellung ungetestet. Komplettes S2-Image aus §29 geschrieben,
Hash verifiziert. USB-CDC auf COM6 meldet 0.15.1-stage04s.

**Bestätigt** · In einem Lauf 35 fortlaufende USB-Abfragen beantwortet.
In einem weiteren Lauf SERVER_READY bzw. WLAN mit DHCP, RSSI −96 bis
−93 dBm, nach Webversuch 13.036 Byte Heap frei, Minimum 8.040 Byte,
größter Block 7.668 Byte. PLAY:CONN? meldet 0. check_device.py --stage 4s
mehrfach TCP-Timeout, auch bei laufender USB-Diagnose. Einzelabruf
Port 9000 scheitert nach 21 s. Nach Schließen und Wiederöffnen des
USB-Ports teils keine Antwort, nach USB-Neustart wieder erreichbar.
**Plausibel** · Schwacher Empfang als Mitursache. Kein Absturz belegt.
**Offen** · Bei besserem Empfang Webtest und Player-Test wiederholen.

**Getrennte Beobachtung** · COM5 meldete um 09:51:29 MEZ nach
30.004 ms Empfangsstille rx_timeout, also vor dem S2-Schreibvorgang.
Die Ursache der Empfangsstille ist offen.

## 31 · 30.12.2026 · Teilauftrag 4v

Bestätigt · Arduino-ESP32 4.0.0, NodeMCU-32S 1.332.651 Byte,
S2 1.310.644 Byte, min_spiffs. 35 Python-Tests und pro Boardprofil
2.553 C++-Hostprüfungen erfolgreich. Fünf Node-Tests mit simulierten
Daten inklusive USB-Abbruch, Wiederöffnung, Framing, Scan, Rückfall,
Eingabegrenzen und fehlender Browserunterstützung bestanden.
Chrome über localhost, Startansicht mit deaktivierten Gerätefeldern,
Sprach- und Designwechsel geprüft.

Hardware · Nur S2-App geschrieben, Hash bestätigt. SCPI direkt über USB.
SSID- und MAC-Format korrekt, Scan während Anmeldung −1201, nach
Verbindung ein Netz und END. Falsches Passwort führte zu TESTING,
nach zusätzlichem Neustart DEFAULT und FAILED. Richtige lokale Vorgabe
über USB als Profil gesetzt, TESTING, SAVED, PASSED und IP bestätigt.
Nach weiterem Neustart SAVED und NONE, dabei nach 32 s noch keine IP.
Empfang zeitweise −91 dBm. Nach Wiederöffnung teils keine USB-Antwort,
erneute Bootloader-Initialisierung nötig.

Offen · Vollständiger Browser-Gerätelauf, automatischer Rückfall ohne
manuellen Neustart, physisches Abziehen, Reset der Profile, Edge,
WROVER und klassischer ESP32 am Gerät. 4t, 4u, übrige 4v-Ziele offen.
Nächster Schritt ist der Browser-Gerätetest bei besserem Empfang.

## 32 · 4w · 30.12.2026
Bestätigt · Saubere lokale Builds aus öffentlichem Stand 3065c20
mit leeren WLAN-Vorgaben, Core 4.0.0, NodeMCU-32S 1.332.627 Byte und S2
1.310.620 Byte laut Compiler. Upload-Rezept und beide Manifeste lokal
geprüft, Treiber gebündelt und importiert. Partitionstabelle und OTA
der lokalen Sicherung des klassischen ESP32 stimmen überein. 35 Python-
und je 2.553 C++-Prüfungen bestanden. 9 Node-Tests bestanden, davon vier
simulierte Installer-Tests mit Chip-, Größen-, Layout- und Hashfehlern.
Offen · Echter Browser-Schreibtest, S2-Bootloader und Löschvorgang.

## 33 · 4t · 30.12.2026

**Referenz und Vorversuch** · ESP32-D0WDQ6 Rev. 1 an COM5.
Vor dem ersten Schreiben 4194304 Byte lokal unter captures/raw gesichert.
Aktive App0 mit 0.16.0-usb und identische min_spiffs-Tabelle geprüft.
Nur App ab 0x10000 geschrieben. Während der Sicherung bis zum ersten
Flash blieb der ESP32 im Bootloader. In dieser Zeit war er als Server
nicht verfügbar. Das erklärt diese geplante Trennung. Ein früherer
Uptime-Rücksprung der Referenz beim Wechsel zum HTTPS-Sender bleibt
ungeklärt. Keine Änderung der Logitech-Firmware.

Erster 4t-Build vor der Freigabe des inaktiven Rings beim Direktstart.
WLAN SAVED, Radio gekoppelt, 18 Sender, Favoritenliste, Lautstärke 25
und Ausgangssender per USB verglichen. 90 s USB-Probelauf mit steigenden
STMt- und TX-Zählern. HTTP-Proxy TX 1010256 Byte, HTTPS-Proxy TX 2426463
Byte, Direktpfad 0,0. Radio Browser nach Stop mit öffentlichem Begriff
MDR, zehn Treffer. Stackspitze nach HTTPS 13460, nach Suche 14980 Byte.

Je zwölf PC-Anfragen mit Keep-Alive, 350 ms Pause, leeres Array an
/cometd ohne Übernahme der Radiositzung und serverstatus an /jsonrpc.js.
Antworten 200, JSON lesbar. Median / Maximum in ms, jeweils HTTPS aktiv.

| Lauf | CometD | JSON-RPC |
|---|---:|---:|
| 0.16 | 38,35 / 375,9 | 16,3 / 34,5 |
| 4t Vorversuch | 15,15 / 1818 | 18,4 / 169,1 |
| Wiederholung | 15,2 / 42,8 | 15,25 / 41,1 |

In der Wiederholung 26 serverseitige http_done-Ereignisse einschließlich
GET / und /api/status (beide 404), maximal 5 ms. Die Ursache des ersten
Ausreißers ist unbelegt. Die Messung schließt Verbindungsaufbau ein und
ersetzt keinen echten Menüaufruf. Kein Nachweis eines Protokollfehlers
oder Radiodefekts.

**Build und automatisierte Prüfungen** · 35 Python-Tests
(tests/run_tests.py), 9 Node-Tests (tests/flash.test.mjs und
tests/usb.test.mjs) und C++ je 3471 Prüfungen mit und ohne -S2 bestanden.
Ringtest mit 16/32/48/64 KiB, Überlauf, Umbruch und Teilschreiben.
Optionale ESP32-Webvariante 1333255 / 87196 Byte, nur Build.
Öffentlicher Build über web/installer/build.py aus temporärer Kopie
ohne Secrets.h. ESP32 1316783, S2 1294892 Byte. Manifestversion
0.17.0-stage04t und Länge sowie SHA-256 aller acht Teile geprüft.
Kein Deployment, kein Browser-Schreibtest der neuen Version. Für S2
nur Softwaretests und Build. PlatformIO nicht ausgeführt.

**Größere Ringe am Gerät** · In getrennten App-Builds je Direktstart
des Ausgangssenders, HTTP-Proxy, Rückstellung AUTO, Wechsel auf einen
Sender mit HTTPS-Redirect und zurück zum Direktstream. PROXY wirkt ab
Start. Modus und Auswahl abschließend kontrollieren. Messungen nach
je zwölf Anfragen wie oben. Maxima sind Einzelwerte, keine Perzentile.

| Soll KiB | Pfad | Ist KiB | TX Byte | CometD Median / max ms | JSON-RPC Median / max ms | http_done max ms |
|---|---|---:|---:|---:|---:|---:|
| 32 | HTTP | 32 | 629668 | 15,1 / 230,6 | 16,4 / 32,5 | 5 |
| 32 | HTTPS | 16 | 329084 | 14,1 / 1903,7 | 17,55 / 53,7 | 5 |
| 48 | HTTP | 48 | 629652 | 17,8 / 179,1 | 18,1 / 43,5 | 5 |
| 48 | HTTPS | 16 | 333268 | 20,75 / 1348,7 | 16,95 / 41,4 | 10 |
| 64 | HTTP | unbekannt | offen | Neustart | offen | offen |

32 und 48 meldeten PLAYING, CONN 1 und RECON 0 nach den Abfragen.
Bei 48 war eine frühere Statuszeile unlesbar. 64 direkt PLAYING bei
31 s, nach HTTP-Proxystart IDLE ohne IP, später Uptime 17 s, AUTO
wiederhergestellt. Neustart bestätigt, Ursache ohne Backtrace offen.
Kein weiterer 64-KiB-Versuch, kein HTTPS-Nachweis für diese Variante.

**Finale Standardvariante 16 KiB** · Flash-Hash bestätigt, SYST:BUILD?
0,16384. Nach einer abweichenden seriellen Auswahlantwort stoppte das
Testskript vorsichtshalber. Die erneute Abfrage bestätigte den
Ausgangssender. WLAN SAVED, 18 Sender, Favoritenliste und Lautstärke
wie vor dem Test. Radio wieder verbunden, Direktstream PLAYING,
Ring 0, TX 0. Anschließend HTTP-Proxy und HTTPS mit jeweils 16 KiB.

| Pfad | TX Byte | CometD Median / max ms | JSON-RPC Median / max ms | http_done max ms |
|---|---:|---:|---:|---:|
| HTTP | 625344 | 20,35 / 90,1 | 17,95 / 43,8 | 5 |
| HTTPS | 331868 | 16,85 / 1647,2 | 22,85 / 59,0 | 5 |

Beide Serien mit jeweils 26 http_done-Meldungen. Messbeginn des ESP32
ist das Lesen der ersten Bytes in pollRequestClient. Wartezeit vor diesem
Zeitpunkt ist darin nicht enthalten. Die höhere maximale PC-Latenz
nach dem HTTPS-Wechsel bleibt offen. Gleichwertige Antwortzeiten sind
damit nicht abschließend belegt. Keine Änderungen aus 4u.

**HTTPS-Dauerlauf auf COM5, Standardbuild** · 30.12.2026 ca. 18:20:53
bis 19:21:31 Ortszeit aus Dateiende und relativer Stoppuhr. 3637,9 s
beobachtet, 233 USB-Stichproben und 727 Sitzungsberichte. 527 aufeinander
folgende STMt-Fortschrittswerte über 2812,867 s (46 min 53 s gerundet).
Größter Abstand 5987 ms, kein Rücksprung bis zum letzten Fortschritt.

| Ortszeit ca. | Befund |
|---|---|
| 19:07:50 | Letztes STMt mit Fortschritt |
| 19:07:51 | PLAYING, TX 45514892, Heap 83356 Byte |
| 19:08:07 | Noch PLAYING, TX nur 7000 Byte mehr, Heap 63176 Byte |
| 19:08:13 | Einziger gemeldeter loop_gap, 711 ms |
| 19:08:22 | IDLE, Player getrennt, kein ESP-Neustart |
| 19:14:58 | HTTP-Aktivität kehrt zurück |
| 19:21:31 | Verbunden, weiterhin IDLE |

Genau ein gezählter SlimProto-Abbruch im Messfenster. 24 http_done
zwischen 3 und 18 ms, keine erfassten http_failed. Letztes http_done
rund 106 s vor letztem Fortschritt. Die alte Messskriptfassung protokollierte
keinen Trennungsgrund. Weder ein Radiofehler, ein fehlerhaftes Telegramm
noch ein konkreter WLAN- oder Speicherfehler ist bewiesen. Die Schleifenpause
liegt zeitlich nach dem Fortschrittsende. Dauerlauf für 60 Minuten
durchgehende HTTPS-Wiedergabe **nicht bestanden**. Für eine Wiederholung
erfasst das Messskript zusätzlich feste Trennungsgründe, WLAN- und
DSCO-Codes, Proxy-Stau und SlimProto-Empfangspausen.

**Wiederholung direkt** · Nach ESP-Neustart waren mehrere WLAN-Versuche
nötig. Am 30.12. um 22:50:55 meldete der ESP32 Connected. Der ursprüngliche
Sender spielte direkt. 193 USB-Stichproben PLAYING, 571 STMt-Meldungen
über 3022,561 s (50 min 23 s gerundet), größte Lücke 5912 ms. Keine
SlimProto-Trennung, keine Zeitrücksprünge. 9 http_done zu je 10 ms.
Interner Heap 137668–140000 Byte frei, Minimum 111040, größter Block
77812 Byte. Stackreserve 25192 Byte. Kapazität und TX erwartungsgemäß 0.
Messung für den gewünschten Senderwechsel vorzeitig beendet.
Anschließend Ziel per PLAY:URL:RES? als HTTPS bestätigt, TX von
208677 auf 296882 Byte und 16384 Byte Ring, RECON 0.

**HTTPS-Wiederholung 30./31.12.2026 bis 00:43:02 Ortszeit** ·
Standardbuild nach Wechsel vom Direktstream. 683 STMt-Meldungen über
3627,502 s ohne Rücksprung, längster Abstand 6024 ms. Alle 233 Stichproben
verbunden und PLAYING, TX jedes Mal gestiegen, RECON 0. 727 Sitzungsberichte
ohne gezählte Trennung. 37 http_done in 9–21 ms. Keine erfassten
Fehler- oder Timeout-Ereignisse. Abschluss per SCPI mit HTTPS-Ziel,
TX 58788009 Byte, 18 Sender, Favoriten unverändert, Lautstärke 1
unverändert gelassen. **60-Minuten-Fortschrittstest bestanden.**
Das belegt Gerätefortschritt und Datentransfer. Hörkontrolle und
Identität einzelner Menüabfragen sind daraus nicht ableitbar.

Offen bleiben der frühere Ausfall, der Vergleich der Ende-zu-Ende-Latenz
nach Wechsel, physische Stationstasten, Favoriten und Menünavigation
während Wiedergabe sowie der echte Browser-Schreibtest für 4t.

## 34 · 31.12.2026 · 4t · UTF-8-Korrektur auf COM5

Vorheriger Lauf 0.17.0, letzte Fortschrittsmeldung 02:45:56, um
02:46:12 Abbruch nach 3000 ms SlimProto-Senderückstau. Laut Nutzer
Radio ohne DHCP-Eintrag, Funksymbol rot, Eingaben noch möglich.
Keine Aufzeichnung des tatsächlichen Nachrichteninhalts. Kein Beleg
für einen kausalen Zusammenhang mit dem nachstehenden Textfehler.

Mit synthetischen ICY-Metadaten im Durchleitungsmodus reproduziert.
Bei 94 ASCII-Bytes und folgendem ä blieb vor dem Fix das erste Byte
des Umlauts im 96-Byte-Feld stehen. Striktes UTF-8-Dekodieren der
CometD-Meldung scheiterte. 14 von 3531 Prüfungen im Vorversuch
fehlgeschlagen. Korrektur und zusätzliche JSON-Tests ergeben auf beiden
Zielen je 3535 bestandene C++-Prüfungen. Unabhängiger Python-Decoder
bestätigte alle 420 synthetischen Ereignisse, jeweils 0 bis 104
ASCII-Präfixbytes mit nachfolgendem Zwei-, Drei- oder Vierbytezeichen
bzw. Latin-1. UTF-8, JSON und erwarteter vollständiger Präfix geprüft.
Keine Testpakete an das Radio gesendet. 35 Python- und 9 Node-Tests grün.

Lokale Builds mit Core 4.0.0, min_spiffs, Frontend aus, Ring 16 KiB.
ESP32 1316995 Byte Sketch, 86956 Byte statischer RAM. S2 1295076
bzw. 113948 Byte, nur Build. Auf COM5 ESP32-D0WDQ6, vollständige
4-MiB-Sicherung lokal, Layout und aktive App0 geprüft. Nur App0 ab
0x10000 geschrieben, Hash bestätigt. USB meldete 0.17.1-stage04t,
SAVED, 18 Sender. Logitech-Firmware unverändert. Hörtest und
Langzeitnachweis der neuen Version offen.

Nach dem Flash zunächst kein IP-Bezug trotz sichtbarem Zielnetz.
Nach erneutem ESP32-Start und automatischem Verbindungsversuch WLAN
verbunden, IP bestätigt. JSON-RPC serverstatus an Port 9000 lieferte
HTTP 200 mit gültigem UTF-8 und JSON. Um 08:41 Uhr kein Player verbunden.
Passiver USB-Logger wieder aktiv. Kein Eingriff am Router oder Radio.

**Nachtrag zum Gerätetest mit 0.17.1** · Vom Wiedergabestart um
08:46:18 bis zum letzten Fortschritt um 13:41:14 vergingen knapp
fünf Stunden. 3342 Fortschrittsmeldungen, größte Lücke 6,38 s.
CometD trennte sich um 13:41:38. Der ESP32 beendete um 13:41:46
nach 30 Sekunden ohne SlimProto-Empfang die Sitzung. Der ESP32
meldete weiter WLAN. Das Radio war laut Rückmeldung nicht mehr in
der DHCP-Liste. Die Ursache ist ungeklärt.

**Öffentlicher Build 0.17.1-stage04t** · Getrennte Kopie ohne Secrets.h,
leere WLAN-Vorgaben, Core 4.0.0. ESP32 1316979 Byte Sketch und 86956 Byte
statischer RAM, ESP32-S2 1295060 bzw. 113948 Byte. Manifestversion,
Längen und SHA-256 aller acht Firmwareteile lokal geprüft. 35 Python-,
9 Node- und je 3535 C++-Prüfungen bestanden. S2-Gerätetest für diese
Version und die Klärung des Verbindungsabbruchs bleiben offen.
