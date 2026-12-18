# FIRST_HARDWARE_CONNECTION – Erster Anschluss des Radios

**Stand:** 2026-12-09 · **Etappe:** 2a (Anleitung) / 2b (Durchführung)
**Status:** Anleitung. Das Radio wurde in Etappe 2a **nicht** angeschlossen.

Diese Anleitung beschreibt den ersten kontrollierten Anschluss des
Squeezebox Radio an den Entwicklungs-PC. Ziel ist ein Mitschnitt des
Radio-Verkehrs, **ohne** das Gerät zu verändern.

> **Grundregeln:** Keine Firmware-Updates, kein Factory-Reset, keine
> Werkseinstellungen ändern, keine Netzwerk-Scans. Bei unerwartetem Verhalten
> abbrechen und nichts zurücksetzen.

---

## 1. Voraussetzungen

| Nr. | Voraussetzung | Prüfung |
|-----|---------------|---------|
| 1 | Zustimmung der Nutzerin/des Nutzers für Netzwerkaufbau und Mitschnitt | ausdrücklich einholen |
| 2 | Npcap installiert (nur mit Zustimmung) | `tools\capture.py check` → Exitcode 0 |
| 3 | Ethernet-Adapter frei und funktionsfähig | `tools\list_adapters.py --kind ethernet` |
| 4 | Ethernet-Kabel (Adapter ↔ Radio) | Sichtprüfung |
| 5 | WLAN-Internetverbindung des PCs funktioniert | vorher prüfen |
| 6 | Ausreichend Speicherplatz in `captures/` | `Get-PSDrive C` |
| 7 | Radio betriebsbereit, Firmware 7.7.3 r16676 | am Gerät ablesen, **nicht ändern** |

**Nicht nötig:** Administratorrechte für die reine Beobachtung. ICS benötigt
jedoch Elevation; das wird separat freigegeben.

---

## 2. Phase 0 – Vorbereitung ohne Radio (lesend)

```powershell
$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"

& $py tools\env_check.py
& $py tools\list_adapters.py --kind ethernet
& $py tools\list_adapters.py --kind wifi --up
& $py tools\capture.py check
```

Erwartung:

- Ethernet-Adapter wird als `ethernet` erkannt (nicht als `wifi`/`bluetooth`).
- WLAN ist `Up` und hat eine IPv4-Adresse mit Gateway.
- `capture.py check` meldet Npcap als vorhanden.

Ist Npcap nicht vorhanden, **hier stoppen** und die Installation gesondert
freigeben lassen.

### Adapter notieren

| Feld | Beispielwert | Eigener Wert |
|------|--------------|--------------|
| Ethernet ifIndex | 17 | |
| Ethernet Name | Ethernet | |
| Ethernet GUID | `{...}` | |
| WLAN ifIndex | 9 | |
| WLAN IPv4 / Gateway | 192.0.2.170 / 192.0.2.1 | |

Die GUID wird für `dumpcap`/`tshark` benötigt; `capture.py` liest sie selbst
aus dem Adapter.

---

## 3. Phase 1 – Netzwerk einrichten (nur nach Freigabe)

Vorgehen gemäß `docs/NETWORK_SETUP.md`, Variante A (Windows ICS). Kurzfassung:

1. Ethernet-Kabel zwischen PC und Radio stecken.
2. Link prüfen:
   ```powershell
   & $py tools\list_adapters.py --kind ethernet
   ```
   Status muss `Up` werden (ggf. wenige Sekunden warten).
3. ICS auf der **WLAN**-Verbindung aktivieren, Ziel **Ethernet**.
   *Dieser Schritt ändert die Netzwerkkonfiguration und benötigt
   ausdrückliche Zustimmung sowie Administratorrechte.*
4. Adresse des Ethernet-Adapters prüfen:
   ```powershell
   Get-NetIPAddress -InterfaceAlias Ethernet -AddressFamily IPv4
   ```
   Erwartet wird `198.51.100.1/24` (kann abweichen).
5. Prüfen, dass das WLAN weiterhin Internet hat.

**Keine** Firewallregeln ändern, solange keine eingehenden Dienste gebraucht
werden. Für die reine Beobachtung ist das nicht nötig.

---

## 4. Phase 2 – Radio anschließen

1. Radio einschalten (Netzschalter, kein Reset).
2. Falls das Radio nach einem **Firmware-Update** fragt: **ablehnen**
   („Nein“/„Später“). Nichts bestätigen, was Firmware verändert.
3. Falls das Radio eine Netzwerkauswahl zeigt: Ethernet bevorzugen, falls
   angeboten. Keine Werkseinstellungen, kein „Netzwerk neu einrichten“,
   solange die bestehende Konfiguration funktioniert.
4. Warten, bis das Radio eine Adresse aus 198.51.100.0/24 erhalten hat.
   Prüfen (nur lokaler Cache, kein Scan):
   ```powershell
   Get-NetNeighbor -InterfaceAlias Ethernet -AddressFamily IPv4
   ```
5. Wenn das Radio weiterhin WLAN nutzt und über Ethernet keine Adresse
   bezieht: **nicht** am Radio zurücksetzen. Stattdessen abbrechen und den
   Zustand dokumentieren (mögliche Ursache: ICS/DHCP, siehe Abschnitt 8).

**Wichtig:** Das Radio kann versuchen, sich mit `mysqueezebox.com` zu
verbinden. Für Etappe 2b ist das zunächst unkritisch; für einen Vergleich mit
LMS muss im Radio-Menü der lokale Server gewählt werden – **ohne Reset**.

---

## 5. Phase 3 – Mitschnitt starten

Erst starten, wenn das Radio eingeschaltet ist oder kurz davor steht, damit
Discovery und der Verbindungsaufbau vollständig erfasst werden.

```powershell
# Adapterindex aus Phase 0 einsetzen
& $py tools\capture.py start --adapter-index 17 --duration 300
```

Empfohlen für den ersten Lauf: **kein** BPF-Filter, damit nichts Wichtiges
fehlt. Die Datei ist zunächst klein genug.

Für einen gezielten Lauf, sobald die Radio-IP bekannt ist:

```powershell
& $py tools\capture.py start --adapter-index 17 `
    --filter "host 198.51.100.50 and (port 3483 or port 9000)" `
    --duration 120
```

Status und Stopp:

```powershell
& $py tools\capture.py status
& $py tools\capture.py stop
```

Die Aufnahme endet spätestens nach `--duration`. `stop` beendet nur den
selbst gestarteten dumpcap-Prozess.

---

## 6. Phase 4 – Beobachtungen

Während der Aufnahme:

1. Radio booten bzw. Verbindung neu aufbauen (Standby → Ein).
2. 60–120 s warten (Discovery, HELO, STAT).
3. Optional: Menü öffnen, Favoriten aufrufen, einen Sender starten.
4. Radio in Standby und wieder ein (Reconnect).
5. Aufnahme stoppen.

**Nichts am Radio zurücksetzen**, auch wenn etwas nicht sofort funktioniert.

### Erwartete sichtbare Muster

| Beobachtung | Protokoll | Erwartung |
|-------------|-----------|-----------|
| Broadcast an 255.255.255.255 | UDP 3483 | Discovery `e` |
| Antwort des Servers | UDP 3483 | `E` + TLVs |
| Verbindung zum Server | TCP 3483 | SYN/SYN-ACK/ACK, dann HELO |
| Heartbeat | TCP 3483 | periodische `STAT`-Frames |
| Menü/Status | TCP 9000 | HTTP/JSON-RPC, ggf. CometD |
| Streaming | TCP 80/443/9000 | `strm`, HTTP-Stream, ggf. TLS |

Diese Muster sind aus Etappe 1 *plausibel*, aber **nicht** am echten Gerät
bestätigt. Der Mitschnitt entscheidet, was tatsächlich passiert.

---

## 7. Phase 5 – Auswertung

```powershell
& $py tools\analyze_pcap.py captures\radio_<zeitstempel>.pcapng `
    --md captures\radio_<zeitstempel>.md `
    --json-out captures\radio_<zeitstempel>.json `
    --redact
```

- Rohdaten und Berichte bleiben in `captures/` (nicht versioniert).
- Für `docs/` nur redigierte Auszüge übernehmen.
- Erkenntnisse in `docs/PROTOCOL.md` mit Vertrauensgrad eintragen.
- Testfälle T2-01 ff. in `docs/TEST_REPORT.md` bzw. `docs/TESTPLAN.md`
  bewerten.

---

## 8. Fehlersuche

| Symptom | Mögliche Ursache | Vorgehen |
|---------|------------------|----------|
| Ethernet bleibt `Disconnected` | Kabel/Port defekt, Adapter aus | Kabel prüfen, anderen Port/USB-Adapter testen; **keine** Treiberänderung ohne Freigabe |
| Radio bekommt keine IP | ICS/DHCP nicht aktiv | ICS-Status prüfen, PC neu verbinden; Radio nicht zurücksetzen |
| Aufnahme leer | falscher Adapter | GUID/ifIndex prüfen, `capture.py status` |
| Aufnahme startet nicht | Npcap fehlt | Installation freigeben lassen |
| Nur Broadcasts sichtbar | Radio nutzt WLAN | Ethernet im Radio bevorzugen, sonst abbrechen und dokumentieren |
| TLS nur als Metadaten | erwartet | keine Entschlüsselung möglich |
| Radio fragt nach Update | Firmware-Schutz | ablehnen, dokumentieren, weiter beobachten |

---

## 9. Abbruchkriterien

Sofort abbrechen und nichts verändern, wenn:

- das Radio ein Firmware-Update oder einen Reset anbietet und nicht klar
  abgelehnt werden kann,
- das Radio unerwartet neu startet oder Einstellungen verliert,
- die WLAN-Internetverbindung des PCs ausfällt und nicht sofort
  wiederherstellbar ist,
- fremde Geräte im Mitschnitt auftauchen (dann Aufnahme stoppen und Daten
  nicht weitergeben),
- Zweifel bestehen, ob eine Aktion das Gerät verändert.

Nach dem Abbruch: Aufnahme stoppen, ICS-Freigabe zurücknehmen, Zustand in
`STATUS.md` dokumentieren.

---

## 10. Rückbau

1. `& $py tools\capture.py stop`
2. ICS-Freigabe deaktivieren.
3. Ethernet-Adapter auf DHCP zurückstellen, falls manuell geändert.
4. Kabel trennen.
5. WLAN-Funktion prüfen.
6. Radio unverändert lassen; keine Einstellungen zurücksetzen.
7. Ergebnis und Auffälligkeiten dokumentieren.

---

## 11. Verboten

- Firmware flashen, patchen oder aktualisieren.
- Factory-Reset oder „Werkseinstellungen“.
- Portscans, Discovery-Floods, Broadcast-Stürme.
- Mitschnitte an externe Dienste übertragen.
- Änderungen an fremden Geräten oder Netzen.
- Adminrechte ohne konkreten Anlass und Freigabe.
