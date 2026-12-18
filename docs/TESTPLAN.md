# TESTPLAN

**Stand:** 2026-12-09
**Geltungsbereich:** Etappe 1 (statische Prüfung) und Etappe 2 (Mitschnitt und
Vergleich mit einem vorhandenen Lyrion Music Server).

---

## 1. Ziele

1. Das reale Verhalten des Squeezebox Radio (Firmware 7.7.3 r16676) gegenüber
   einem Lyrion Music Server (LMS) dokumentieren.
2. Alle offenen Fragen aus `docs/PROTOCOL.md` beantworten oder begründet
   vertagen.
3. Eine belastbare Grundlage für die eigene Implementierung ab Etappe 3
   schaffen.

## 2. Nicht im Umfang

- Firmware-Update, Firmware-Patch oder Factory-Reset des Radios.
- Netzwerk-Scans, Portscans oder Discovery-Floods.
- Änderungen an Konfiguration oder Werkseinstellungen des Radios.
- Last-/Stresstests.
- Zugriff auf fremde Geräte oder Netze.

## 3. Sicherheitsregeln für die Durchführung

- Vor jedem Netzwerkzugriff auf das Radio: Zustimmung der Nutzerin/des Nutzers.
- Nur den eigenen LMS und das eigene Radio beobachten.
- Mitschnitte enthalten MAC-Adressen und IPs → nur lokal in `captures/`,
  niemals committen (`.gitignore`).
- Keine Zugangsdaten in Mitschnitten oder Dokumenten.
- Bei unerwartetem Radioverhalten: Test abbrechen, nichts zurücksetzen.

## 4. Voraussetzungen

| Nr. | Voraussetzung | Status |
|-----|---------------|--------|
| V1 | Lyrion Music Server im lokalen Netz, erreichbar | ✅ LMS 9.1.1 auf diesem PC (Zustimmung, D-017) |
| V2 | Radio mit 7.7.3 r16676, im selben Netz, mit LMS verbunden | ✅ Versuch 4 (2026-12-09) verbunden und spielend |
| V3 | Mitschnittwerkzeug (Wireshark/tcpdump) | ✅ vorhanden (Wireshark/dumpcap 4.6.10, Npcap), Zustimmung erteilt |
| V4 | Kenntnis der Radio-IP (Router-DHCP-Liste oder Radio-Menü) | ✅ via ICS-DHCP (Wert redigiert, nur lokal) |
| V5 | Schreibrechte für `captures/` | vorhanden |
| V6 | Python 3 für Auswerteskripte | ✅ Python 3.13.17 vorhanden |

## 5. Teststufen

| Stufe | Inhalt | Etappe |
|-------|--------|--------|
| S0 | Statische Prüfung: Dateien, Links, Konsistenz | 1 |
| S1 | Unit-Tests der eigenen Paketkodierung | ab 3 |
| S2 | Integration gegen echten LMS (nur beobachten) | 2 |
| S3 | Integration gegen eigenen Server mit echtem Radio | ab 3 |
| S4 | Langzeit-/Stabilitätstest | ab 5 |

### S0 – Etappe 1 (durchgeführt)

| ID | Prüfung | Erwartung | Ergebnis |
|----|---------|-----------|----------|
| S0-01 | Alle Pflichtdateien vorhanden | ja | ✅ |
| S0-02 | Verzeichnisse vorhanden | ja | ✅ |
| S0-03 | Keine Secrets/Binaries im Baum | ja | ✅ |
| S0-04 | Interne Markdown-Links plausibel | ja | ✅ (manuell) |
| S0-05 | Automatisierte Tests vorhanden | nein, noch keine | dokumentiert |

> Es gibt in Etappe 1 keinen ausführbaren Code. Die Nichtausführbarkeit von
> Tests ist daher erwartet und hier begründet (AGENTS-Regel 13).

---

## 6. Etappe 2 – Testfälle

**Mitschnitt-Setup (Vorschlag):**

- Capture auf dem LMS-Host oder an einem Mirror-Port.
- Filter: `ip.addr == <radio-ip>` (TCP 3483, UDP 3483, TCP 9000).
- Radio neu starten bzw. Verbindung neu aufbauen, um Discovery und HELO zu
  sehen.
- Rohdaten nach `captures/` (nicht versioniert), Auswertung in `docs/`.

**Legende Status:** ⬜ offen · 🟡 teilweise · ✅ bestanden · ❌ fehlgeschlagen ·
⏭️ vertagt

### T2-01 – Baseline: Radio verbindet mit LMS

| Feld | Inhalt |
|------|--------|
| Ziel | Grundverbindung und Versionstausch verstehen |
| Vorgehen | Radio einschalten, LMS-Verbindung herstellen, 60 s warten |
| Erwartung | TCP-Verbindung auf 3483, HELO, regelmäßige STAT-Heartbeats |
| Messgröße | Reihenfolge und Zeitabstände der Frames |
| Status | ✅ bestanden (Versuch 4) |

### T2-02 – Discovery-Anfrage des Radios

| Feld | Inhalt |
|------|--------|
| Ziel | Broadcast-Format und Inhalt bestätigen |
| Vorgehen | Radio neu starten, UDP 3483 mitschneiden |
| Erwartung | Broadcast `e` (0x65) an 255.255.255.255:3483, ggf. mit `NAME`/`JSON` |
| Status | ✅ bestanden (Versuch 2) |

### T2-03 – Discovery-Antwort des LMS

| Feld | Inhalt |
|------|--------|
| Ziel | TLV-Menge und Pflichtfelder bestimmen |
| Vorgehen | Antwort auf T2-02 analysieren |
| Erwartung | `E` + TLVs (`NAME`, `JSON`, `IPAD`, `UUID`, `VERS`/`JVID`) |
| Status | ✅ bestanden (Versuch 3/4: `NAME/JSON/VERS/UUID`; `IPAD`/`JVID` entbehrlich) |

### T2-04 – HELO vollständig dekodieren

| Feld | Inhalt |
|------|--------|
| Ziel | Device ID, Revision, MAC, UUID, Capabilities |
| Vorgehen | HELO-Frame extrahieren, Bytes und ASCII dokumentieren |
| Erwartung | Device ID, Modell `baby`, Codec-Liste, `CanHTTPS`, `MaxSampleRate` |
| Status | ✅ bestanden (Versuch 4; kein `CanHTTPS` deklariert) |

### T2-05 – STAT-Heartbeat und Antwort

| Feld | Inhalt |
|------|--------|
| Ziel | Keepalive-Verhalten und Felder |
| Vorgehen | 60 s Leerlauf beobachten |
| Erwartung | periodische `STAT t`, Server antwortet `strm t` |
| Status | ✅ bestanden (Versuch 4: `STMt` ↔ `strm t`) |

### T2-06 – SETD / Displayname

| Feld | Inhalt |
|------|--------|
| Ziel | Namensabfrage und -antwort |
| Vorgehen | Mitschnitt während Verbindungsaufbau |
| Erwartung | `SETD` mit Namensquery, Antwort des Servers |
| Status | ✅ bestanden (Versuch 4) |

### T2-07 – Versionskompatibilität

| Feld | Inhalt |
|------|--------|
| Ziel | Prüfen, wie `7.999.999` übertragen wird |
| Vorgehen | HELO-/`vers`-/Discovery-Frames vergleichen |
| Erwartung | Kompatible Version wird akzeptiert, kein „Update required“ |
| Status | ✅ bestanden (Discovery-`VERS` `7.999.999`, Versuch 4) |

### T2-08 – Menüaufbau (JSON-RPC/SlimBrowse)

| Feld | Inhalt |
|------|--------|
| Ziel | Benötigte Queries und Antwortstruktur |
| Vorgehen | HTTP 9000 mitschneiden, Hauptmenü öffnen |
| Erwartung | `/jsonrpc.js`-Requests, SlimBrowse-JSON mit `base`/`item_loop` |
| Status | ✅ bestanden (Versuch 4, via CometD statt `/jsonrpc.js`) |

### T2-09 – CometD-Handshake

| Feld | Inhalt |
|------|--------|
| Ziel | Handshake-Format und Client-ID |
| Vorgehen | `/cometd`-Traffic filtern |
| Erwartung | `/meta/handshake`, Antwort mit `clientId` |
| Status | ✅ bestanden (Versuche 3/4) |

### T2-10 – CometD-Subscriptions

| Feld | Inhalt |
|------|--------|
| Ziel | Welche Kanäle das Radio abonniert |
| Vorgehen | Subscribe-Nachrichten extrahieren |
| Erwartung | Menü-/Status-/Display-Kanäle |
| Status | ✅ bestanden (Versuch 4) |

### T2-11 – Direct-Stream-Start

| Feld | Inhalt |
|------|--------|
| Ziel | `strm`-Felder und URL-Übergabe |
| Vorgehen | Internetsender starten, TCP 3483 mitschneiden |
| Erwartung | `strm s` mit `autostart 2`/`3`, Format, Port, IP, HTTP-Request |
| Status | ✅ bestanden (Versuch 5: HTTP-MP3/AAC Autostart `3` direkt; HTTPS Autostart `1` Proxy; `docs/DIRECT_STREAMING.md`) |

### T2-12 – RESP/cont und ICY

| Feld | Inhalt |
|------|--------|
| Ziel | Header-Rückmeldung und Metadaten |
| Vorgehen | Stream starten, Frames zuordnen |
| Erwartung | `RESP` mit HTTP-Headern, `cont` mit Metaint |
| Status | ✅ bestanden (Versuch 5: Direct-`RESP`, `cont` mit Metaint 45000, ICY-`META` beobachtet) |

### T2-13 – Codec-Matrix

| Feld | Inhalt |
|------|--------|
| Ziel | Reale Direct-Stream-Codecs |
| Vorgehen | je einen MP3-, AAC-, Ogg- und FLAC-Stream testen |
| Erwartung | dokumentierte Ja/Nein-Matrix pro Codec |
| Status | ◐ teilweise (MP3 ✅ Proxy + direkt, AAC/ADTS ✅ direkt, hörbar; Ogg/FLAC-Playback vertagt Etappe 5) |

### T2-14 – HTTPS-Stream

| Feld | Inhalt |
|------|--------|
| Ziel | TLS-Fähigkeit der alten Firmware |
| Vorgehen | HTTPS-Sender starten, TLS-Handshake beobachten |
| Erwartung | entweder erfolgreicher Handshake oder klarer Fehler |
| Status | ✅ als Proxy-Fall geklärt (Versuch 5: HTTPS-MP3 hörbar via LMS-Proxy, kein radio-seitiges TLS, kein `CanHTTPS` *bestätigt*; HTTPS-Direct unbelegt/kontraindiziert, Etappe 5) |

### T2-15 – Reconnect nach Netzwerkverlust

| Feld | Inhalt |
|------|--------|
| Ziel | Reconnect-Verhalten (0x4000-Flag) |
| Vorgehen | LMS kurz nicht erreichbar machen, dann wieder erreichbar |
| Erwartung | Radio verbindet sich erneut, ohne Firmware-Eingriff |
| Status | ◐ teilweise (Serverwechsel+HELO beobachtet; Netzverlust-Test vertagt) |

### T2-16 – Negativtest: LMS nicht erreichbar

| Feld | Inhalt |
|------|--------|
| Ziel | Fehlerverhalten des Radios |
| Vorgehen | Radio starten, während LMS aus ist |
| Erwartung | definierte Fehlermeldung, kein Reset, kein Firmware-Update |
| Status | ✅ bestanden (Versuche 2/4, Fehlermeldung dokumentiert) |

### T2-17 – Standby / Power-Off

| Feld | Inhalt |
|------|--------|
| Ziel | Verhalten von `BYE!`/`DSCO` und erneutem HELO |
| Vorgehen | Radio in Standby und zurück |
| Erwartung | saubere Trennung und erneute Anmeldung |
| Status | ⏭️ vertagt (kein Standby im 2b-Fenster beobachtet; eigener Mitschnitt nötig) |

### T2-18 – Favoriten-/Senderlisten-Queries

| Feld | Inhalt |
|------|--------|
| Ziel | Datenquelle für Etappe 6 |
| Vorgehen | Favoriten öffnen, JSON-RPC beobachten |
| Erwartung | dokumentierte Queries und Antwortfelder |
| Status | ◐ teilweise (Senderlisten dokumentiert; Favoriten nicht gezielt geöffnet, Etappe 6) |

---

## 7. Dokumentation der Ergebnisse

Für jeden Testfall wird ein Kurzprotokoll angelegt:

```markdown
### T2-xx – <Titel>
- Datum/Uhrzeit:
- Teilnehmer/Setup:
- Vorgehen:
- Beobachtung:
- Frame-Auszug (anonymisiert):
- Bewertung: bestanden / teilweise / fehlgeschlagen
- Folgeaktion:
```

Roh-Mitschnitte bleiben in `captures/` und werden nicht committet.
In `docs/PROTOCOL.md` werden nur anonymisierte, protokollrelevante Auszüge
übernommen.

## 8. Abnahmekriterien Etappe 2

1. T2-01 bis T2-04 sind bestanden und dokumentiert (Kern der Verbindung).
2. T2-05, T2-07, T2-08, T2-09, T2-10, T2-11, T2-12 sind bearbeitet.
3. T2-13/T2-14 liefern eine belastbare Codec-/TLS-Aussage oder eine klare
   Vertagung mit Begründung.
4. Alle offenen Fragen O1–O5 aus `docs/RESEARCH.md` sind beantwortet oder
   begründet vertagt.
5. Keine Änderung an Firmware oder Werkseinstellungen.
6. `STATUS.md`, `CHANGELOG.md` und `docs/PROTOCOL.md` sind aktualisiert.

## 9. Risiken

| Risiko | Auswirkung | Gegenmaßnahme |
|--------|-----------|---------------|
| Mitschnitt unvollständig (Switching) | Discovery fehlt | Mirror-Port oder Capture auf dem LMS-Host |
| Radio verbindet sich mit mysqueezebox.com | keine LMS-Frames | LMS als bevorzugten Server setzen (nur über Radio-Menü, ohne Reset) |
| TLS-Fehlschlag bei HTTPS | Sender nicht abspielbar | HTTP-Sender als Fallback dokumentieren |
| Datenschutz (MAC/IP) | Leak | Anonymisierung, `captures/` ignoriert |
| Fehlendes Werkzeug | Etappe blockiert | Zustimmung zur Installation einholen |
