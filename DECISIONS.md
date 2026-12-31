# DECISIONS

Architektur- und Technologieentscheidungen. Format: Kontext – Optionen –
Entscheidung – Folgen. Datum jeweils Etappe 1, sofern nicht anders vermerkt.

---

## D-001: Dokumentationssprache Deutsch

**Kontext:** Das Projekt wird auf Deutsch geführt; alle Anweisungen und
Berichte sind deutsch.

**Optionen:** Deutsch; Englisch; zweisprachig.

**Entscheidung:** Dateien, Kommentare und Berichte auf Deutsch. Technische
Bezeichner (Opcodes, Feldnamen, URLs) bleiben im Original.

**Folgen:** Gute Lesbarkeit für die Nutzerin/den Nutzer; Quellcode-Bezeichner
werden nicht übersetzt.

---

## D-002: Keine Änderung am Radio

**Kontext:** Das Gerät soll unverändert bleiben; Firmware-Eingriffe sind
riskant und nicht nötig.

**Optionen:** Custom-Firmware flashen; Original-Firmware belassen.

**Entscheidung:** Original-Firmware 7.7.3 r16676 bleibt unangetastet. Alle
Tests arbeiten ausschließlich über die vorhandenen Netzwerk-Schnittstellen.

**Folgen:** Kein Zugriff auf geräteinterne Interna; Verhalten muss über
Mitschnitte erschlossen werden. Dafür kein Bricking-Risiko.

---

## D-003: Python für Etappen 3–6

**Kontext:** Schnelle Iteration und gute Testbarkeit sind wichtiger als
Laufzeitgröße.

**Optionen:** Python; Go; Node.js; C.

**Entscheidung:** Python 3 mit `asyncio` für Server und Tests. Vorbild ist
`aioslimproto` (Apache-2.0), ohne Code zu übernehmen.

**Folgen:** Einfache Tests und Lesbarkeit; Deployment auf dem ESP32 erst ab
Etappe 7 über eine separate Portierung.

---

## D-004: Direct Streaming statt Proxying (Etappe 5)

**Kontext:** Das Radio kann Streams selbst abrufen (`strm` mit
`autostart 2/3`).

**Optionen:** Server proxy't alle Audiodaten; Server vermittelt nur URLs.

**Entscheidung:** Zunächst Direct Streaming. Der Server liefert die Remote-URL
und behandelt `RESP`/`cont`; er schleust keine Audiodaten durch.

**Folgen:** Geringe Serverlast, wichtig für ESP32. Nachteil: Codec- und
TLS-Fähigkeiten des Radios limitsieren die Senderauswahl.

---

## D-005: Eigener Code, keine GPL-Übernahme

**Kontext:** Die wichtigsten Referenzen (LMS, squeezelite, squeezelite-esp32)
stehen unter GPL.

**Optionen:** GPL-Code übernehmen und Projekt GPL stellen; nur Protokollwissen
nutzen und neu implementieren.

**Entscheidung:** Neuimplementierung anhand öffentlicher Protokolldokumentation
und eigener Mitschnitte. Kein Kopieren von GPL-Code.

**Folgen:** Freie Lizenzwahl bleibt möglich; höherer Aufwand. Protokollfakten
selbst sind nicht urheberrechtlich geschützt, Code und Ausdrucksform schon.

---

## D-006 · Veröffentlichung ohne Lizenz

**Kontext** – Die Lizenzentscheidung liegt beim Projektinhaber.
Zur Wahl standen MIT, Apache-2.0, GPL-3.0 und keine Lizenz.

**Entscheidung** – Am 18.12.2026 bestätigte der Projektinhaber die
öffentliche Bereitstellung ohne Lizenz. Alle Rechte vorbehalten.

**Folgen** – Veröffentlichung als bereinigter Stand ohne lokale Historie.
Keine Weiterverbreitung ohne Rückfrage.


## D-007: Mitschnitte nicht versionieren

**Kontext:** pcap-Dateien können MAC-Adressen, IPs und Nutzungsdaten enthalten
und sind groß.

**Optionen:** Rohdaten committen; nur anonymisierte Auszüge dokumentieren.

**Entscheidung:** `captures/` wird ignoriert. Dokumentiert werden nur
anonymisierte, protokollrelevante Auszüge in `docs/`.

**Folgen:** Reproduzierbarkeit erfordert erneuten Mitschnitt; dafür keine
Datenschutz- und Größenprobleme.

---

## D-008: Discovery zuerst, dann SlimProto

**Kontext:** Ohne Discovery findet das Radio den Server nicht; ohne SlimProto
kann es sich nicht verbinden.

**Entscheidung:** Etappe 3 implementiert nur UDP-Discovery, Etappe 4 dann
TCP-SlimProto. Klare, testbare Zwischenschritte.

**Folgen:** Jede Etappe ist für sich prüfbar; das Radio erscheint früher in der
Serverliste.

---

## D-009: Kompatibilitätsmeldung an alte Firmware

**Kontext:** Die Radio-Firmware 7.7.3 hat einen Versionsvergleichsfehler und
verweigert die Verbindung zu LMS 8+. LMS meldet deshalb gegenüber
unpatched Radios `7.999.999`.

**Optionen:** Firmware patchen; kompatible Version melden.

**Entscheidung:** Der eigene Server wird eine kompatible Version melden
(mindestens im Discovery-/Versionskontext), ohne die Firmware zu ändern.

**Folgen:** Radio kann sich verbinden; genaues Feld und Format sind in
Etappe 2 zu bestätigen (offene Frage).

---

## D-010: Keine Cloud, kein Konto

**Kontext:** Ziel ist lokaler Betrieb ohne Logitech-Dienste.

**Entscheidung:** Keine Registrierung, keine Cloud, keine kostenpflichtigen
Dienste. Alle Daten bleiben im lokalen Netz.

**Folgen:** Eingeschränkte Funktionen ohne Internet (z. B. keine
Senderverzeichnisse aus der Cloud), dafür datenschutzfreundlich.

---

## D-011: Lokale Commit-Identität

**Kontext:** Auf dem System ist keine globale Git-Identität konfiguriert.

**Optionen:** Globale Identität setzen; nur lokale Repository-Identität setzen;
Nutzer nach Namen/E-Mail fragen.

**Entscheidung:** Ausschließlich lokal für dieses Repository
`LogitechRadio <logitechradio@localhost>` setzen. Keine globalen Änderungen.

**Folgen:** Commits sind möglich, ohne die Systemkonfiguration zu verändern.
Die Identität ist bewusst generisch und kann später ersetzt werden.

---

## D-012: PCAP-Auswertung in reinem Python (Etappe 2a)

**Kontext:** Die Auswertung soll ohne zusätzliche Abhängigkeiten laufen und
auch dann funktionieren, wenn `tshark` fehlt oder anders versioniert ist.

**Optionen:** `scapy`/`dpkt` installieren; `tshark`-Ausgabe parsen; eigene
Reader/Dekoder in der Standardbibliothek.

**Entscheidung:** Eigene Implementierung in `tools/radio_tools/` mit
`struct`, nur Standardbibliothek. `tshark`/`dumpcap` bleiben optional für
Aufnahme und Gegenprobe.

**Folgen:** Keine Installation nötig, volle Kontrolle über Ausgabe und
Testbarkeit. Nachteil: nur die tatsächlich implementierten Protokolle und
Grenzen (keine TCP-Reassemblierung, keine TLS-Entschlüsselung).

---

## D-013: Netzwerkaufbau über Windows ICS (Etappe 2a, Umsetzung in 2b)

**Kontext:** Das Radio braucht einen DHCP-Server, DNS und Internetzugang,
ohne dass am Gerät etwas konfiguriert wird.

**Optionen:** ICS; statische IP + WinNAT + eigener DHCP/DNS; Netzwerkbrücke;
Linux-/Raspberry-Pi-Router.

**Entscheidung:** Für den ersten Hardwaretest **Variante A: Windows ICS**
(WLAN teilen auf Ethernet, typisch 198.51.100.0/24). Alternativen sind in
`docs/NETWORK_SETUP.md` dokumentiert.

**Folgen:** Wenige Schritte, automatische Adressvergabe, aber
Administratorrechte und eine Änderung der Adapterkonfiguration nötig. ICS
wird erst in Etappe 2b und nur nach ausdrücklicher Freigabe aktiviert.

---

## D-014: Synthetische Testdaten mit Dokumentationsnetzen (Etappe 2a)

**Kontext:** Die Werkzeuge müssen ohne Hardware und ohne echte Mitschnitte
testbar sein. Gleichzeitig dürfen Testdaten nicht mit Gerätebelegen verwechselt
werden.

**Optionen:** Echte Mitschnitte wiederverwenden; zufällige Adressen; reservierte
Dokumentationsnetze mit expliziter Kennzeichnung.

**Entscheidung:** Generierte Fixtures verwenden ausschließlich
192.0.2.0/24, 198.51.100.0/24 und 203.0.113.0/24 (RFC 5737), lokal verwaltete
MACs (`02:...`), `.test`-Hostnamen. Kennzeichnung über Dateiname
(`synthetic_*`), Sidecar-JSON, pcapng-Kommentar und Warnung im Bericht.

**Folgen:** Keine Datenschutzprobleme, reproduzierbar, eindeutig als
synthetisch erkennbar. Die Daten belegen **nichts** über reales
Geräteverhalten.

---

## D-015: Mitschnitte lokal, Berichte redigierbar (Etappe 2a)

**Kontext:** Reale Mitschnitte enthalten MAC-/IP-Adressen und Nutzungsmuster.

**Optionen:** Rohdaten committen; nur lokal halten; automatisch anonymisieren.

**Entscheidung:** Rohdaten ausschließlich in `captures/` (per `.gitignore`
ausgeschlossen). `analyze_pcap.py --redact` ersetzt IPv4-, IPv6- und
MAC-Adressen stabil durch Pseudonyme. Für Dokumente nur redigierte Auszüge.

**Folgen:** Reproduzierbarkeit nur mit erneutem Mitschnitt; dafür keine
Adress- oder Verhaltensdaten im Repository. Die Redaktion ist textbasiert und
ersetzt keine inhaltliche Prüfung.

---

## D-016: Aufnahme über dumpcap mit eigener PID-Verwaltung (Etappe 2a)

**Kontext:** Aufnahmen müssen zuverlässig start- und stoppbar sein, ohne
fremde Prozesse zu beenden.

**Optionen:** Wireshark-GUI manuell; `tshark` im Vordergrund; `dumpcap` als
Hintergrundprozess mit Zustandsdatei.

**Entscheidung:** `dumpcap` (Fallback `tshark`) als Hintergrundprozess,
Zustand in `captures/.capture_state.json`, Stopp nur nach Prüfung, dass die PID
zu `dumpcap.exe`/`tshark.exe` gehört. Interface über NPF-GUID, nicht ifIndex.

**Folgen:** Reproduzierbare Aufnahmen und keine Kollateralschäden. Voraussetzung
ist Npcap; ohne Npcap wird der Start mit klarer Meldung abgelehnt.

---

## D-017: LMS-Referenz auf diesem PC (Etappe 2b, 2026-12-09)

**Kontext:** Im isolierten ICS-Subnetz antwortete niemand auf die
Discovery-Broadcasts des Radios (Versuch 2: DHCP/DNS/Discovery
*bestätigt*, aber kein TCP/HELO). Für T2-01/T2-03/T2-04 wird ein LMS
benötigt, das aus dem ICS-Subnetz per Broadcast erreichbar ist.

**Optionen:** (a) LMS auf diesem PC installieren; (b) vorhandener LMS
im Heimnetz nutzen (aus ICS-Subnetz nicht per Broadcast erreichbar);
(c) HELO-Testfälle begründet vertagen.

**Entscheidung:** Die Nutzerin/der Nutzer wählte am 2026-12-09
ausdrücklich Option (a) („LMS auf diesem PC einrichten“). Installiert
wurde Lyrion Music Server 9.1.1 (Windows 64-bit) von der offiziellen
Quelle `downloads.lms-community.org`; die MD5-Prüfsumme stimmte exakt
mit der offiziellen Angabe überein. Dienst `squeezesvc` (Automatisch),
lauschend auf TCP/UDP 3483 und TCP 9000/9090.

**Folgen:** Discovery-Antwort und CometD des Radios sind sichtbar
(Versuch 3). Der interaktive Versuch 4 (2026-12-09/10) ergänzte
SlimProto-HELO/STAT/SETD, Menü-Interaktion und MP3-Wiedergabe via
LMS-Proxy: Auslöser war die Serverauswahl im Radio-Menü, nicht ein
fehlendes Discovery-TLV. Die
Installation ändert Systemzustand (Dienst, Firewall-Regeln des
Installers); Deinstallation/Rückbau bleiben möglich.

---

## D-018: Direkt-Streaming für HTTP-MP3/AAC, HTTPS nur über Proxy (Zwischenetappe 02c)

**Kontext:** Versuch 5 (2026-12-09/10) testete über LMS-CLI drei SomaFM-
URLs (HTTP-MP3, HTTP-AAC, HTTPS-MP3) gegen das bereits verbundene Radio.

**Optionen:**
(a) LMS-Proxy für alle Sender (Verhalten wie Versuch 4); (b) Direkt-
 Streaming für HTTP-MP3/AAC unterstützen und HTTPS nur proxy;
(c) HTTPS als Direkt auch anbieten (Flag 0x20), obwohl das Radio kein
`CanHTTPS` deklariert.

**Entscheidung:** (b) – HTTP-MP3 und HTTP-AAC laufen direkt vom Radio
(`strm s` Autostart 3, Ziel-IP des Stations, `RESP` und `cont` mit
`icy-metaint`, `META`); HTTPS-MP3 liefert der Radio weiterhin über den
LMS-Proxy (Autostart 1, Port 9000, IP 0.0.0.0). Kein `CanHTTPS` im HELO
bestätigt, dass HTTPS für dieses Radio niemals direkt möglich ist.

**Folgen:** Das ESP32-Basismodul bleibt reiner Steuerungsserver:
HTTP-Stationen (MP3/AAC) werden per IPv4-Auflösung direkt vom Radio
abgerufen; der ESP32 empfängt, puffert oder leitet keine Audiodaten.
HTTPS-Stationen wären nur über einen Proxy spielbar (Audio-
Weiterleitung nötig) und werden bewusst nicht im Basisumfang umgesetzt.

---

## D-019: ESP32-Firmware zuerst (Etappe 3a statt Python-Prototyp)

**Kontext:** Der Auftrag für Etappe 3a (2026-12-10) verlangt direkt die
ESP32-Firmware (NodeMCU-32S, Arduino-ESP32, C++), keine Python-
Zwischenstufe auf dem PC. Das ersetzt die zeitliche Reihenfolge aus
D-003 (Python Etappen 3–6, ESP32 erst Etappe 7).

**Optionen:** (a) Python-Discovery (Etappe 3) und SlimProto (Etappe 4)
zuerst wie ursprünglich geplant; (b) ESP32-Firmware direkt als 3a,
Wiedergabe als 3b, Menüs/Senderquellen später auf dem ESP32 (`SenderManager`-
Schnittstelle vorbereitet).

**Entscheidung:** (b). Netzaufbau für 3a: ESP32 und Radio im selben
WLAN (Router stellt DHCP/Internet), ESP32 nur Station-Modus. Kein
Access-Point, kein NAT/Proxy. Ein einzelnes Radio.

**Folgen:** Die Python-Etappen 3–6 entfallen als eigener Prototyp; ihre
Inhalte gehen in 3a (Discovery/SlimProto/CometD-Stubs), 3b (Playback)
und die spätere Menü-Etappe über. `ROADMAP.md` wurde entsprechend
angepasst. Commit-Titel Etappe 3a: `Stage 03a - ESP32 server implementation`.

---

## D-020: Discovery exakt wie LMS 9.1.1, keine Firmware-URL

**Kontext:** Versuch 3/4 (*bestätigt*): LMS antwortet auf `e` nur mit
den angeforderten TLVs `NAME`/`JSON`/`VERS`/`UUID` (`VERS=7.999.999`,
`JSON=9000`), ohne `IPAD`/`JVID`; das Radio verbindet sich trotzdem.
LMS `Discovery.pm` spiegelt die Anfrage-Reihenfolge (lokal gelesen).

**Entscheidung:** Der ESP32 spiegelt angeforderte Tags in gleicher
Weise (`IPAD`/`JVID`/Unbekannte werden übersprungen), Standardsatz
`NAME,JSON,VERS,UUID` bei leerer/fehlerhafter Anfrage. Servername
`ESP32 Radio Server` (voll, 18 Zeichen; LMS begrenzt nicht auf 16).
Bei CometD-`firmwareupgrade` wird nur `firmwareUpgrade: 0` ohne
Firmware-URL gesendet (Abweichung von LMS): Das Radio darf niemals
zu einem Firmware-Update gebracht werden (AGENTS-Regeln 15/30).

**Folgen:** Discovery-Verhalten ist zu LMS äquivalent; ein Upgrade ist
ausgeschlossen. Die UUID wird deterministisch aus der ESP32-MAC
gebildet (stabile Kennung, kein Geheimnis).

---

## D-021: Werkzeugkette PlatformIO-Layout, Compile über arduino-cli

**Kontext:** Das Projekt liegt als PlatformIO-Layout vor
(`firmware/platformio.ini`, Board `nodemcu-32s`), aber auf diesem PC
ist PlatformIO nicht installiert; die Arduino IDE 2.3.11 ist vorhanden
(gebündelte `arduino-cli`, ESP32-Core wurde auf ausdrücklichen Wunsch
benutzerlokal nachinstalliert). Der ESP32 (USB VID_10C4/PID_EA60,
CP2102) braucht zusätzlich den CP210x-USB-Treiber für eine COM-Nummer
(Installationsfreigabe 2026-12-10 erteilt).

**Entscheidung:** Kanonisch bleibt das PlatformIO-Layout. Die
Kompilierung in Etappe 3a wird mit `arduino-cli` über das Skript
`firmware/tools/compile_arduino_cli.ps1` (Sketch-Spiegelung in `%TEMP%`,
FQBN `esp32:esp32:nodemcu-32s`) nachgewiesen. Host-Unit-Tests laufen
mit dem vorhandenen g++ (Strawberry-Perl aus der LMS-Installation,
keine Neuinstallation).

**Folgen:** `pio run`/`pio run -t upload`/`pio device monitor`
(`firmware/README.md`) bleiben die dokumentierten Befehle für andere
Umgebungen; hier ist der arduino-cli-Weg der ausgeführte. Der Flash
erfolgt nur auf den eindeutig als ESP32 identifizierten CP2102-Port.

---

## D-022: SlimProto-Keepalive proaktiv-periodisch statt STMt-Reply (Etappe 3a)

**Kontext:** Ein sofortiges `strm t` als Antwort auf jedes `STAT STMt`
erzeugte im ESP32-Hardwaretest 3a einen Ping-Pong mit ~15 `STMt`/s und
instabile Verbindungen. LMS sendet `strm t` dagegen periodisch aus
eigenem Takt (`check_all_clients`, ≈ 5 s) und antwortet nicht sofort
auf `STMt` (Versuch 3/4, *bestätigt*).

**Optionen:** (a) Sofort-Reply je `STMt`; (b) proaktives `strm t`
alle 5 s, kein Sofort-Reply.

**Entscheidung:** (b) – `kSlimProtoKeepaliveMs = 5000`, LMS-faithful.

**Folgen:** ~1 `STMt` je `strm t` statt Ping-Pong; die Ruheverbindung
blieb im Hardwaretest stabil. In `docs/PROTOCOL.md` §6/§7/§13
korrigiert.

---

## D-023: CometD-Streaming offen halten, Abos an die Sitzung binden (Etappe 3a)

**Kontext:** LMS hält `/meta/connect` (streaming) als chunked
Verbindung dauerhaft offen und pusht Daten darüber; die
`/slim/subscribe`-Antwort enthält nur Acks (Versuch 3, *bestätigt*).
Im ESP32-Test liefen ~70-s-Zyklen mit null Pushes, weil der
Streaming-Transport-Abbruch die Slim-Abonnements löschte, das Radio
aber nur mit `/meta/reconnect` + `/meta/subscribe` ohne erneutes
`/slim/subscribe` zurückkam (Hardwaretest 3a, *bestätigt*).

**Optionen:** (a) Long-Polling/Close nach jeder Antwort;
(b) zwei Slots (kurzlebiger Request-Slot + offen gehal-
tener Streaming-Slot), Abos zur `clientId`-Sitzung, Sofort-Push des
aktuellen `serverstatus` beim Streaming-Reconnect bei bestehendem
Abo.

**Entscheidung:** (b) wie LMS. Zusätzlich: initiale Pushes beim
Subscribe, `serverstatus` alle 60 s (`subscribe:60`) und bei
Player-Statuswechsel; `firmwarestatus` nur initial.

**Folgen:** Die Sitzung überlebt Streaming-Transport-Abbrüche;
Pushes kommen ohne erneutes Subscribe. Speicherbedarf des
Streaming-Slots ist klein (chunked, kein Puffer-Wachstum nötig).

---

## D-024: Player im serverstatus erst nach HELO+Init (Etappe 3a)

**Kontext:** Bei bloß geöffnetem SlimProto-TCP (vor HELO) meldete der
ESP32 einen `player count` 1 mit Null-MAC-Eintrag. Das Radio reagierte
mit Disconnect/Reconnect (Hardwaretest 3a, *bestätigt*). Erst nach
HELO und SETD-Antwort (`initialized()`) ist die Player-MAC gültig.

**Optionen:** (a) Player ab TCP-Connect melden; (b) `player count`/
Eintrag und Status-Push-Trigger erst ab `initialized()`
(HELO + SETD).

**Entscheidung:** (b).

**Folgen:** Vor der Registrierung meldet `serverstatus` korrekt
`player count` 0; der Push beim Connect entfällt, der Push nach der
Init meldet den echten Player.

---

## D-025: /slim/unsubscribe hebt nur den genannten Kanal auf (Etappe 3a)

**Kontext:** Das Radio sendet `/slim/unsubscribe` mit
`data.unsubscribe` = exakter Kanal (z. B.
`/<clientId>/slim/playerstatus/<MAC>`, `/…/displaystatus/<MAC>`).
Unser Handler löschte dabei **alle** Abonnements, auch das
`serverstatus`-Abo mit den 60-s-Pushes (Hardwaretest 3a, *bestätigt*).

**Optionen:** (a) Pauschal alle Abos löschen; (b) nur den in
`data.unsubscribe` genannten Kanal aufheben (bei unbekannten/fehlenden
Feldern nichts löschen).

**Entscheidung:** (b). Extraktion via `cometd::extractUnsubscribeChannel`
(Host-getestet).

**Folgen:** `serverstatus` bleibt abonniert; Player-/Displaystatus
abonniert 3a ohnehin nicht (Stubs ohne Push-Abo).

---

## D-026: Direkt-Streaming zuerst, kein Proxy in 3b (Etappe 3b)

**Kontext:** Versuch 5 (02c) hatte HTTP-MP3/AAC-Direktstream über LMS
als hörbar nachgewiesen (`docs/DIRECT_STREAMING.md`, D-018). Offen
war, ob der ESP32 die Steuerkette (`strm s`/`RESP`/`cont`) eigenständig
und für das Radio akzeptabel auslöst.

**Optionen:** (a) Direkt-Streaming wie LMS; (b) ESP32-Proxy mit
Ringpuffer (8–16 KB), der Audio durchleitet.

**Entscheidung:** (a). Hardwaretest 3b (*bestätigt*, 2026-12-12):
ESP32 sendet `strm q`+`strm s` (Autostart `3`) an SomaFM
(HTTP-MP3), Radio antwortet `RESP` 200 (729 Byte, identisch zur
LMS-Messung in Versuch 5), ESP32 sendet `cont` (metaint 45000),
`STMs` → `PLAYING`, Wiedergabe vom Nutzer als hörbar bestätigt –
ohne LMS im Finaltest.

**Folgen:** Kein Audio durch den ESP32 (weder Speicher noch
Durchsatz); Proxy bleibt dokumentierter Fallback einer späteren
Etappe, falls ein Sender direkt nicht spielbar ist. HTTPS bleibt
ohne `CanHTTPS` ausgeschlossen (D-018).

---

## D-027: Zentrale Sender-Konfiguration, Laufzeitänderung per Web/SCPI (Etappe 3b)

**Kontext:** Die Stream-Adresse darf nur an einer zentralen Stelle
stehen (Anforderung 3b), muss aber ohne Neu-Flash wechselbar sein.

**Entscheidung:** Startwert (Name, URL, Format, Bitrate) in
`firmware/include/Config.h`; Änderung zur Laufzeit über die
Weboberfläche (`GET /`, `action=set/play/restart` mit
`url/name/format/bitrate`) oder SCPI (`PLAY:URL`). Fehlende
Konfigurationswerte behalten den bisherigen Stand; das
Formatbyte wird bei `0` aus der URL abgeleitet (`aac` → `'a'`,
sonst `'m'`); ungültige URLs werden abgelehnt, ohne die laufende
Konfiguration zu stören.

**Folgen:** Senderwechsel ohne Rebuild; Default bleibt SomaFM
Groove Salad (`http://ice1.somafm.com/groovesalad-128-mp3`, 128 kbit/s).

---

## D-028: DNS und Startfehler im SlimProto-Glue, reine Logik im Controller (Etappe 3b)

**Kontext:** Der ESP32 muss die Stations-IP in den `strm s`-Rahmen
eintragen; der eigentliche Start ist kurz und einmalig, nicht Teil
des Dauerbetriebs.

**Entscheidung:** Trennung wie in `docs/STREAMING_ARCHITECTURE.md`:
`PlaybackController` (rein, host-getestet) entscheidet Zustände und
Aktionen; `SlimProtoServer` führt aus (DNS per `WiFi.hostByName` –
blockierend, einmalig beim Start; IPv4-Literale ohne DNS). RESP-
Timeout 10 s (`kRespTimeoutMs`), Redirect-Folge max. 3
(`kMaxStreamRedirects`), HTTPS-Ziele ohne `CanHTTPS` werden als
Fehler 1002 abgelehnt (Start wie Redirect).

**Folgen:** Fehlerfälle (Timeout, 404, Redirect-Loop, DSCO) sind
host-testbar abgedeckt; im Hardwarebetrieb bleibt der Eingriff klein
und begrenzt.

---

## D-029: Lautstärke als audg mit LMS-Mapping, Steuerung per Web/SCPI (Etappe 3b)

**Kontext:** LMS sendet die UI-Lautstärke als 16.16-Gain (`audg`):
Stufe 0 = Mute, danach linear −50 dB (Stufe 0) bis 0 dB (Stufe 100),
mit 8-Bit-Genauigkeit ab −30 dB (Fakten aus lokalem LMS-Quelltext,
keine Codeübernahme).

**Entscheidung:** Eigene Implementierung `slimproto::volumeToGain1616`
(Host-getestete Stützpunkte 0→0, 50→3840, 100→0x10000). Die
Lautstärke wird in 3b über Weboberfläche/SCPI gesetzt und beim
HELO-Init als Startwert gesendet; das CometD-`mixer`-Kommando des
Radios bleibt ein Stub (Menü-Steuerung ist eine spätere Etappe).

**Folgen:** Lautstärke ist ohne LMS bedienbar; die Radio-eigene
Lautstärketaste am Gerät funktioniert unabhängig davon weiter
(*plausibel* – nicht Gegenstand des 3b-Hardwaretests).

---

## D-030: Senderdatenbank mit stabilen IDs, Favoriten und MRU (Etappe 3c)

**Kontext:** 3c braucht eine kleine, begrenzte Senderverwaltung, auf die
Radio-Menue, Web-UI und SCPI einheitlich zugreifen (ein Wiedergabepfad,
D-028). Umfang: wenige feste Sender, Favoriten bleiben erhalten,
Zuletzt-gespielt fuehrt die letzten Wechsel abbildbar.

**Optionen:** (a) Sender nur in `Config.h` (Neukompilierung je Änderung);
(b) eigene reine Klasse `StationStore` mit IDs, Favoriten (bool je
Eintrag), MRU (max. 10, Dedupe), benutzerdefinierten Sendern per URL
(`custom-<FnvHash>`, stabil dedupliziert) und Text-Serialisierung;
(c) SQLite/Dateisystem als Datenbank.

**Entscheidung:** (b). Reines Modul `StationStore.{h,cpp}` (host-testbar),
Katalog aus 10 eingebaute HTTP-MP3/AAC-Sendern (8× SomaFM inkl.
Groove Salad MP3+AAC, Deutschlandfunk, MDR Jump – alle header-verifiziert
2026-12-12, s. `docs/TESTED_RADIO_STATIONS.md` §8) als Fallback. Auswahl
immer per stabiler ID; Wiedergabe ausschliesslich ueber
`SlimProtoServer::selectStation()` → `PlaybackController`.

**Folgen:** Begrenzter Speicher (max. 24 Sender, MRU-Kappe 10), keine
Abhaengigkeit von Dateisystem-Treibern in der Logik. Grosser Online-
Katalog/Editor bewusst nicht in 3c (ROADMAP-Grenzen).

---

## D-031: Persistenz in NVS statt LittleFS (Etappe 3c)

**Kontext:** Favoriten, MRU, aktueller Sender und benutzerdefinierte
Sender muessen einen ESP32-Neustart ueberstehen. Fuer das Board
`nodemcu-32s` (Standard-Partitionslayout) ist eine LittleFS-Partition
nicht garantiert vorhanden; ein Mount-Fehler wuerde die Persistenz
ersatzlos ausfallen lassen.

**Optionen:** (a) LittleFS-Datei `/stations.txt`; (b) NVS ueber die
Arduino-`Preferences`-API (immer vorhandene Partition, kleine
Schluessel/Werte); (c) SPIFFS.

**Entscheidung:** (b). Der Serialisierungs-Text von `StationStore`
(`ESP32RADIO-STATIONS v1`, ein Eintrag je Zeile) wird in 900-Zeichen-
Stuecke auf die NVS-Schluessel `nchunks`, `c0..cN` im Namespace
`stations` geschrieben; Laden beim Boot vor `SlimProtoServer::begin()`,
Speichern bei jedem `dirty`-Flag aus der Hauptschleife. Fallback ist
immer der eingebaute Katalog.

**Folgen:** Persistenz ohne Partitionsrisiko und ohne Format-Bitweite;
NVS-Wear durch Speichern nur bei Aenderungen gering. Der reine
Text-Roundtrip ist host-getestet; das NVS-Glue ist nur hardware-geprueft
(s. TEST_REPORT §11).

---

## D-032: SlimBrowse-Menueform nach LMS-Muster, playerstatus-Push (Etappe 3c)

**Kontext:** Das Radio spricht sein Menue ueber CometD
(`/slim/request` mit `request`-Tokens und `itemsParams`-Zusammenfuehrung,
aus LMS-Quelltext `Jive.pm`/`XMLBrowser.pm` und SqueezePlay analysiert,
s. `docs/PROTOCOL.md` §16). Die genaue `menustatus`-Push-Form ist
weiterhin unbekannt.

**Optionen:** (a) Nur LMS-`menu`-Antwort mit `item_loop` und Basis-/
Item-Aktionen (`go`/`play`, `params`, `itemsParams`, `nextWindow:
nowPlaying`) exakt nach den analysierten Formen nachbauen, Play/Stop/
`mixer volume` als Kommandos auswerten; (b) eigenes, vereinfachtes
Protokoll (wuerde vom Radio ignoriert).

**Entscheidung:** (a). Hauptmenue mit Eintraegen Internetradio
(`radios`, `menu:radio`), Favoriten und Zuletzt gespielt; Senderlisten
paginiert (`offset`/`count` aus den Tokens); Play ueber
`radios/playlist/play` + `item_id`. Playerstatus-Antwort um
`current_title` (META-Titel oder Sendername) und `remote=1` erweitert
(LMS-`statusQuery`-Form) und bei Play-/Volumenwechsel ueber den
abonnierten Kanal gepusht. `menustatus` bleibt Stub (`{}`) – als offene
Frage dokumentiert, nicht geraten.

**Folgen:** Menue-Wege sind reine String-Bausteine in `CometdProtocol`
(host-getestet); ob das konkrete Radio jeden Feldpfad frisst, entscheidet
erst der Hardwaretest (*plausibel* bis dahin, s. §16). Pause wird als
Stop ausgefuehrt (Live-Stream, *plausibel*).

---

## D-033: Ein Auswahlpfad fuer alle Bedienwege (Etappe 3c)

**Kontext:** Radio-Menue, Web-UI und SCPI muessen Senderwechsel identisch
ausfuehren (Konfiguration, `strm q/s`-Start, MRU-Eintrag, Persistenz),
damit kein Bedienweg einen eigenen Zustandspfad erhaelt.

**Entscheidung:** `SlimProtoServer::selectStation(id)` ist der einzige
Einstieg: Datenbank-Suche → `setCurrent` → `configureStation` →
`play()`; `play()` traegt den tatsaechlich gestarteten Sender in die
MRU-Liste ein (nur bei erfolgreichem `strm`-Dispatch, nicht bei
"kein Player"). SCPI `STAT:SEL` und Web-`action=station` sowie das
Radio-Menue rufen genau diese Methode; `PLAY:START`, Web-Play und
Radio-Play spielen den aktuell konfigurierten Sender.

**Folgen:** MRU/Persistenz-Verhalten ist bedienwegunabhaengig und
host-testbar am `StationStore`; die Hardware-Abnahme (30 Wechsel,
30 min) prueft denselben Pfad ueber alle drei Wege.

---

## D-034: Pause haelt die Playlist, Play startet denselben Sender (Etappe 3c)

**Kontext:** Im 3c-Hardwaretest zeigte Pause am Radio „Nichts“ und
Play war danach tot. Das Radio sendet fuer die Play/Pause-Taste
`['pause','1'/'0']` bzw. `['mode','play'/'stop']` (SqueezePlay
Player.lua, im Code als *bestaetigt* vermerkt). D-032 hatte Pause
noch als vollen Stop angenommen.

**Optionen:** (a) Pause = Stop mit geleerter Playlist – Play hat
keinen aktuellen Sender mehr und bleibt tot; (b) Pause = Stream
stoppen, aber Playlist-Eintrag behalten (Playerstatus `mode
"pause"` mit Sender), Play startet denselben Sender neu.

**Entscheidung:** (b). `playerPaused_` in `HttpServer` (Pause
loest `stopPlayback()` aus, Play loest `play()` fuer den aktuellen
Sender aus); `CometdProtocol` bildet die Pause-Form des
Playerstatus. Ein Live-Stream kann nicht gepuffert pausieren,
darum ist Pause hoerbar ein Stopp bei bleibender Anzeige.

**Folgen:** Pause/Play am Geraet funktioniert als Paar
(hardware-belegt 2026-12-13, zwei Zyklen Drone Zone:
`pause` -> `strm s`/`STMs` nach Play). D-032 ist in diesem Punkt
praezisiert, nicht ersetzt.

---

## D-035: Etappe 3d in ROADMAP mit Teilschritten 3d.1–3d.4 (2026-12-13)

**Kontext:** 3c (D-030…D-034) ist abgeschlossen. Für 3d war kein
ROADMAP-Abschnitt mit Akzeptanzkriterien und Commit-Titel vorhanden;
die Arbeit gliedert sich in Resolver (3d.1), Proxy/AAC (3d.2),
ICY/Titel (3d.3) und Speicher/Tests (3d.4).

**Entscheidung:** ROADMAP-Etappe 3d mit den vier Teilschritten,
Akzeptanzkriterien (automatisiert + Hardwarematrix nach Freigabe)
und Commit-Titel `Stage 03d - Extended streaming support`. Push/Flash
bleiben ohne Freigabe ausgeschlossen; die Etappe gilt erst mit
Hardwarematrix als abgeschlossen (DoD).

**Folgen:** Ein Commit für ganz 3d; Zwischenstände werden in
STATUS/TEST_REPORT getrennt als „automatisiert belegt“ vs.
„Hardware offen“ geführt.

---

## D-036: Zentraler, reiner StreamResolver mit festen Grenzen (3d.1)

**Kontext:** Bisher gab es nur die RESP-Redirect-Folge (max. 3) im
Direktpfad, keine Playlist-Auflösung am Gerät und keine zentrale
Art-/Formatentscheidung.

**Optionen:** (a) Redirect-/Playlist-Logik im Arduino-Glue;
(b) reine `ResolverSession` (host-testbar) + dünnes Fetch-Glue;
(c) Radio-seitig auflösen lassen (für HTTPS/Proxy nicht möglich).

**Entscheidung:** (b). Grenzen: max. 5 Redirects mit
Schleifenerkennung ((301/302/303/307/308), relative Ziele erlaubt),
Playlists (M3U/PLS) max. 8 KB, HLS wird erkannt und abgelehnt.
Fetch je Hop genau einmal; Kopf-Restbytes werden scheibenweise
übernommen (kein Verwerfen >1 KB). Siehe `docs/STREAM_RESOLVER.md`.

**Folgen:** Redirect-/Playlist-/HLS-Verhalten ist ohne Hardware
vollständig prüfbar; doppelte Abrufe (Kopf + Körper) entfallen.
Nicht-retryfähige Klassifikationsfehler (Format/HLS) lösen keinen
erfolglosen Start aus.

---

## D-037: Einzel-Stream-Proxy 9001 mit Token- und IP-Bindung (3d.2)

**Kontext:** HTTPS kann das Radio nicht direkt (D-018). Die 02c-
Analyse zeigte den LMS-Proxy (Autostart 1). Ein offener LAN-Proxy
ist nicht akzeptabel.

**Optionen:** (a) Alle Streams proxien; (b) Proxy nur bei Bedarf
(HTTPS/PROXY-Modus), Direkt bevorzugt; (c) HTTPS weiterhin auslassen.

**Entscheidung:** (b). Der Proxy lauscht auf 9001, akzeptiert genau
eine Radio-Verbindung von der per SlimProto verbundenen Radio-IP
und nur mit frischem Zufalls-Token (`esp_random()`, strikte
Requestzeile). Daten fließen komprimiert über einen festen
Ringpuffer; Chunked wird dekodiert, sonst wird nichts verändert.
Siehe `docs/HTTPS_PROXY.md`.

**Folgen:** HTTPS/AAC wird ohne Radio-Firmware-Eingriff spielbar
(Hardwaretest offen). Schlechtes Timing (Radio verbindet sich
nicht in 15 s) endet die Session kontrolliert statt offen zu hängen.

---

## D-038: TLS-Prüfung immer aktiv, NTP-Sync, Zertifikatsfehler explizit (3d.2)

**Kontext:** TLS auf dem ESP32 braucht eine plausible Uhr
(Zertifikatsgültigkeit) und ein CA-Bundle. Der installierte
Arduino-ESP32-Core 4.0.0 (lokal verifiziert) bietet
`WiFiClientSecure` (= `NetworkClientSecure`) mit
`useBuiltinCACertBundle()` (Mozilla-Bundle) und `lastError()`.

**Optionen:** (a) `setInsecure()`; (b) Bundle + Prüfung + NTP,
Fehler als 1012 melden; (c) eigenes CA-Pinning je Sender.

**Entscheidung:** (b). `setInsecure()` wird in dieser Firmware
bewusst nie verwendet. Zeit wird einmalig per NTP synchronisiert
und bei Bedarf erneut versucht; Zertifikatsfehler sind explizit,
nicht retryfähig (1012) und fallen nicht still zurück.

**Folgen:** Höhere Startlatenz beim allerersten HTTPS-Aufbau
(NTP), dafür kein Vertrauensverlust. Sender mit eigener CA
schlagen fehl (offene Grenze, keine PIN-Liste in 3d).

---

## D-039: Fester Ringpuffer, Größe aus Config, einmalige Allokation (3d.2/3d.4)

**Kontext:** Der Ring muss bei 4 MB Flash/keiner PSRAM klein und
vorhersehbar bleiben; `config::kProxyBufferBytes` erlaubt
4096/8192/16384/32768.

**Entscheidung:** Speicher wird **einmalig** in
`StreamProxy::begin()` in der konfigurierten Größe alloziert
(Fallback absteigend, nie wachsend); bei jedem Start nur geleert.
Default 16384. Ring-Operationen sind alles-oder-nichts
(`push`) bzw. teilschreib-sicher (`peek`/`consume` nur geschriebene
Bytes). Diagnose über `PLAY:BUF?`/`PLAY:BUF:SIZE?`, Heap über
`SYST:HEAP:MIN?`/`SYST:HEAP:MAXBLOCK?`.

**Folgen:** Kein Puffer-Wachstum im Dauerbetrieb; Über-/Unterlauf
zählen in der Diagnose. Die 4/8/32-KB-Werte sind Konfigurations-
möglichkeiten, hardware-belegt ist (nach Matrix) erst der Default.

---

## D-040: ICY-Metadaten im Proxy unverändert durchreichen (3d.3)

**Kontext:** Zwei Wege: (a) Proxy entfernt Metadatenblöcke und
zeigt Titel selbst an; (b) Blöcke bleiben wie im Direktpfad
unverändert, das Radio parst sie (Metaint steht im Proxy-Kopf).

**Entscheidung:** (b) als `kPassThrough`, wenn der Upstream
`icy-metaint > 0` liefert; beobachten/speichern des Titels im
ESP32 erfolgt parallel (`docs/ICY_METADATA.md`). Grundlage:
Direktpfad-Beleg 3b/3c (Radio parst diese Blöcke bei gesetztem
`cont`-Metaint). LMS-Proxy (Versuch 5) zeigte dagegen keine
Metadaten - das Radioverhalten hinter unserem Kopf ist daher
*unbelegt*, bis die Hardwarematrix es zeigt.

**Folgen:** Geringste Verfälschung des Audiostroms (kein
Block-Entfernen im Takt). Zeigt das Radio im Proxy keine Titel,
ist der Fallback Strip + Anzeige weiter offen (kein Fehler im
Audiopfad).

---

## D-041: ICY-Textbegrenzung und Interpret-Trennung (3d.3)

**Kontext:** `StreamTitle` ist fremdgesteuerter Text (Belastungs-
und Anzeigegrenzen nötig); Sender liefern gemischt UTF-8/Latin-1.

**Entscheidung:** Filter ist eine begrenzte Zustandsmaschine
(auch fragmentierte Blöcke), normalisiert Steuerzeichen/Leerzeichen,
führt Latin-1-Bytes nach UTF-8 über und bewahrt gültiges UTF-8.
Titel/Interpret je 96 Byte, `StreamUrl` 256 Byte; `"Artist - Titel"`
wird getrennt. Anzeigequellen in Priorität: StreamTitle →
icy-name → Sendername (Web/SCPI/Playerstatus einheitlich).

**Folgen:** Metadatenfehler sind nie Wiedergabefehler; die Anzeige
bleibt stabil. Titel ohne Trennzeichen erscheinen als Titel ohne
Interpret.

---

## D-042: AAC nur als ADTS; MP4-Container und HLS abgelehnt (3d.2)

**Kontext:** Das Radio spielt nach Messlage ADTS-AAC (Formatbyte
`a`, PCM `2`). Container (MP4) oder HLS-Manifeste sind damit nicht
abgedeckt; HE-AAC (`audio/aacp`) ist header-seitig AAC, seine
Dekodierung durch diese Firmware *unbelegt*.

**Entscheidung:** Klassifikation nach Content-Type/Pfad
(`docs/AUDIO_FORMATS.md`): MP3 → `m`, AAC/ADTS inkl. `aacp` → `a`,
MP4-Container → `aacInOtherContainer` und Fehler 1006, HLS →
1006, unbekannte `audio/*` → 1006. Fallback über URL-Endung nur
bei fehlender CT-Aussage.

**Folgen:** Nur bewiesene Kombinationen werden angeboten; falsch
deklarierte Server (ADTS als `audio/mp4`) schlagen explizit fehl
statt stumm falsch zu spielen.

---

## D-043: Wiederverbindung begrenzt (5×), deterministische Fehler ohne Retry (3d.4)

**Kontext:** 3d verlangt kontrollierten Reconnect ohne Endlosschleife
und ohne Wiedergabe-Restart nach manueller Aktion.

**Entscheidung:** Zwei begrenzte Ebenen: Controller (Backoff
1/2/4/8/16 s, max. 5, danach 1015; Zähler reset bei `PLAYING`) und
Proxy-Upstream (gleicher Backoff, max. 5, dann 1013 an den
Controller). Manueller Stopp/Senderwechsel/Player-Trennung bricht
ab. Zertifikat (1012), Format (1006), ungültige URL (1001) und
HTTPS-direkt (1002) sind nicht retryfähig. Erweiterte Zustände:
`IDLE/RESOLVING/CONNECTING/BUFFERING/PLAYING/RECONNECTING/STOPPED/ERROR`
(`PLAY:STAT?` behält Legacy-Namen, `STOPPED` statt `IDLE` nach Stopp).

**Folgen:** Begrenzte Gesamtversuche je Ausfallfolge; Nutzer sieht
in Web/SCPI Zustand und letzten Fehlercode. `docs/RECONNECTION.md`.

---

## D-044: Senderdatenbank v2 rückwärtskompatibel, Status nur im RAM (3d.2)

**Kontext:** 3d braucht je Sender Streamingmodus, erwarteten
Content-Type, Playlistart, Metadaten-Erwartung, optionale Logo-
Referenz und letzten Status - ohne Favoriten/MRU-Verlust und ohne
Flash-Verschleiß durch dynamische Statuswechsel.

**Entscheidung:** Serialisierung v2 (`ESP32RADIO-STATIONS v2`):
bisherige v1-Zeilen bleiben lesbar (Defaults AUTO/unbekannt),
zusätzliche `stream=`-Zeilen nur bei Abweichung vom Default.
`lastStatus` wird niemals persistiert (`dirty` unverändert) und
lebt nur im RAM (Web/SCPI).

**Folgen:** Downgrade-/Upgrade-sicher im Rahmen des Textformats;
häufige Statuswechsel schreiben kein NVS. Speicherverbrauch s.
`docs/MEMORY_USAGE.md`.

---

## D-045: Proxy-Puffer auf dem Heap statt statischem DRAM (3d.2/3d.4)

**Kontext:** Nach der Proxy-Integration meldete der Linker
`DRAM segment data does not fit` (~24,7 KB über dem Segmentlimit):
Ring (16 KB) + IO-/Headerpuffer der Proxy-Objekte durften nicht
statisch im internen SRAM liegen (keine PSRAM).

**Entscheidung:** `StreamProxy`-Objekt, Resolver-Kopfpuffer (2 KB)
und Playlistpuffer (8 KB+1) werden einmalig in
`SlimProtoServer::begin()` per `new (std::nothrow)` alloziert;
Ausfall lässt den Direktpfad funktionsfähig (Proxy dann
unverfügbar, Fehler 1014). Compile-Stand 3d: 1.289.483 Bytes Flash
(98 % von 1.310.720) und 101.156 Bytes global (30 %) - die
Flash-Reserve ist klein; weitere Features brauchen Partitions-/
Speicherprüfung vorab.

**Folgen:** Link und Boot bleiben ohne PSRAM möglich; Heap-
Tiefststand (`SYST:HEAP:MIN?`) wird Teil der 3d.4-Nachweise.
Partielle Allokationsfehler werden geloggt statt zu crashen.

## D-046: TLS-Heap-Reserve nur kurz zwischen Resolver-Hops, keine Dauerreserve (3d.4-Hardwarefix)

**Kontext:** HTTPS-Handshakes scheiterten auf dem Gerät ab der
zweiten TLS-Verbindung seit Boot reproduzierbar mit
`PSA_ERROR_INSUFFICIENT_MEMORY` (−141) in der CA-Bundle-Prüfung,
obwohl `ESP.getFreeHeap()` ~100 KB meldete. Gemessen:
`ESP.getFreeHeap/getMaxAllocHeap` nutzen
`MALLOC_CAP_INTERNAL` und melden einen ~53-KB-Block, den
`malloc` (`MALLOC_CAP_DEFAULT`) nicht nutzen kann; maßgeblich
ist der größte zusammenhängende `DEFAULT`-Block (~41–53 KB).
Ein erster Fix-Versuch mit 40–49-KB-**Dauerreserve ab Boot**
machte die Lage schlechter: Für `malloc` blieben nur ~14 KB in
Fragmenten (größter Block ~5 KB) übrig, und die Firmware
abortierte wiederholt beim CometD-`menustatus`-Aufbau – das
Radio konnte sich nicht mehr verbinden (Zusammenhang
*plausibel* Heap-Verhungerung; nach Entfernen der
Dauerreserve keine Abbrüche mehr in den Folgelogs).

**Entscheidung:** Die Reserve (`tlsreserve`, `StreamProxy`)
wird nur kurz zwischen den TLS-Hops des Resolvers gehalten:
Freigabe vor jedem Handshake, Wiederbelegung erst nach
vollständig geschlossener Sitzung (RAII-Wächter in
`fetchOnce`, nur bei TLS-Fetches scharf; bei fehlgeschlagenem
Connect wird sie nicht wieder belegt, damit Reconnect-
Allokationen nicht an ihr scheitern). Größen in feinen
4-KB-Stufen bis 64 KB absteigend, Messung explizit mit
`MALLOC_CAP_DEFAULT`. **Keine** Reserve ab Boot, im Leerlauf
oder während der Wiedergabe. Zertifikatsprüfung bleibt
unverändert aktiv (kein `setInsecure()`, D-038).

**Folgen:** DLF-HTTPS (Amazon- + Let's-Encrypt-Kette) und
SomaFM-HTTPS spielen danach über den Proxy; normales
Menü-/CometD-Verhalten bleibt ungestört. Die Reserve ist ein
Workaround gegen Fragmentierung, keine Garantie bei extrem
fragmentiertem Heap (dann bleibt der bewusste Fehler 1012/1
statt eines Absturzes).

## D-047: Playlist- und Ringpuffer vor TLS-Hops freigeben, lazy neu allozieren (3d.4-Hardwarefix)

**Kontext:** Auch mit D-046 scheiterte die
Let's-Encrypt-YR1-Kette des DLF-Redirects reproduzierbar
(PSA −141), während die Amazon-Kette mit demselben
zusammenhängenden Block (~41 KB) gelang. Der
Playlistpuffer (8 KB) war permanent belegt; nach einer
Proxy-Session zusätzlich der Ringpuffer (16 KB, einmal
alloziert). Die Zertifikats-Temporärblöcke fanden keinen
ausreichenden freien Block mehr (größter Restblock ~6–7 KB).

**Entscheidung:** `resolveStationStream` gibt vor jedem
HTTPS-Hop den Playlistpuffer und den Proxy-Ringpuffer
(`StreamProxy::releaseRingStorage()`, nur im Leerlauf der
Session) frei. `fetchOnce` alloziert den Playlistpuffer erst
nach dem Handshake neu, falls der Hop wirklich eine Playlist
ist (Signatur mit `uint8_t*& bodyBuf`); der Ring wird von der
nächsten Proxy-Session wie bisher lazy nach dem
Upstream-Connect alloziert (`ensureRingStorage()`). Beim
Einstieg der Auflösung wird eine ggf. gehaltene Reserve
freigegeben, bevor der Playlistpuffer wiederhergestellt
wird (Reconnect-Pfad).

**Folgen:** DLF-HTTPS (beide Hops + Proxy-Handshake) und
anschließend auch SomaFM-HTTPS PLAYING; die Allokation nach
dem Handshake nutzt die dann freigewordenen
Temporärblöcke. HTTPS-Playlists allozieren den Puffer erst
nach dem Handshake (Restrisiko dokumentiert: schlägt diese
Allokation fehl, endet der Hop mit Fehler 4 statt falsch zu
parsen). Keine Änderung an Protokoll oder Prüfung.

## D-048: Erzwungene Auflösung nach HTTP->HTTPS-Redirect des Radios (3d.4-Hardwarefix)

**Kontext:** Beim Matrixpunkt H4 (HTTP->HTTPS-Redirect) geriet
die Firmware in eine Endlosschleife: Das Radio erhielt den
HTTP-Direkt-`strm s`, antwortete mit RESP 301 (Location:
HTTPS), der Glue loggte "Neustart mit Aufloesung/Proxy" und
rief `playInternal(true)` - diese Funktion loest fuer
AUTO-HTTP-Sender aber gar nicht erst auf (`needResolve` nur
bei PROXY-Modus, HTTPS-Ziel, Playlist), sondern sendete denselben
Direkt-`strm s` erneut. Der 301er wiederholte sich endlos
(>2 min im Log beobachtet), weil der Redirect-Zaehler des
Controllers bei jedem Neustart zurueckgesetzt wird.

**Entscheidung:** `playInternal(bool, bool forceResolve=false)`;
der Redirect-HTTPS-Zweig ruft `playInternal(true, true)`, was
`needResolve` erzwingt. Die Aufloesung folgt dann selbst der
301-Kette bis zum HTTPS-Ziel (Resolver-Limit 5, Schleifenerkennung)
und startet die Proxy-Session. Scheitert die Aufloesung, greift
der bestehende begrenzte Reconnect (max. 5) und endet mit
FAILED statt in einer Schleife.

**Folgen:** H4-Kandidat (`ice.abradio.cz`, 301 nach HTTPS):
ein RESP 301, danach Aufloesung (`redirects=1`, `HTTPS_PROXY`),
Proxy-Session, RESP 200, PLAYING - kein Loop mehr. Die
Dauerwiedergabe mit diesem Kandidaten brach nach ~10 s durch
Radio-Trennung ab (Ursache *unbelegt*; TLS-Handshake zu diesem
Host auf dem ESP32 dauert ~3,6 s, Upstream-Durchsatz vom PC
aus unauffaellig). Am toten Kandidaten `www.dlf.de` endet der
Pfad begrenzt mit "Wiederverbindung erschoepft" statt Endlosschleife.

**Nachprüfung 17.12.2026 (3d, bestätigt):** Der H4-Kandidat
spielte mit unverändertem D-048-Pfad hörbar über HTTPS, RECON 0.
Der Fehler vom Vortag (PSA −141, X509 −12288) belegt kein
fehlendes Intermediate. Die Zertifikatsprüfung bleibt aktiv.

## D-049: CometD-Events ohne String-Kopie schreiben (3d.4-Hardwarefix)

**Kontext:** Beim Matrixpunkt H11 (Web-Bedienung parallel zum
Proxy) abortierte die Firmware (`abort() ... on core 1`,
SW_CPU_RESET). Der per `addr2line` dekodierte Backtrace
zeigt `std::string`-`operator+` (`_M_mutate`/`_M_append`) in
`HttpServer::processRequest` (Zeile des
`flushPendingStreamEvents()`-Aufrufs): Die Form
`"[" + event + "]"` baut zwei String-Temporaerobjekte; bei
durch Web-/TLS-Allokationen fragmentiertem Heap schlug die
Allokation fehl, `std::bad_alloc` blieb ohne Handler und
beendete die Firmware (`__terminate`). Zusaetzlich war in
derselben Phase einmal die SlimProto-Verbindung des Radios
verloren gegangen (Ursache *unbelegt*).

**Entscheidung:** Neuer Helfer `HttpServer::writeEventChunk()`
schreibt den Chunk-Rahmen fuer `"[" + event + "]"` in drei
Teilen (Klammer, Event, Klammer+CRLF) per `writeAllTo()` -
vollstaendig ohne Allokation. Die drei Aufrufstellen
(`pollStreamClient`, `pushServerStatusNow`,
`flushPendingStreamEvents`) nutzen ihn; `writeChunk()` und
`respond()` bleiben unveraendert (sie allozieren bereits nicht).

**Folgen:** Der konkrete Abort-Pfad ist eliminiert. Ein
zweiter, gleichartiger Abort im H11-Retest (Backtrace:
`buildWebPage`, `WebPage.cpp` Zeile 232) kam aus dem
schrittweisen Verdopplungs-Wachstum des Seiten-`std::string`:
Beim Ueberschreiten von 16 KB wird ein 32-KB-Block benoetigt,
der bei fragmentiertem Heap (Proxy-Ring + TLS) nicht mehr
zusammenhaengend frei war. Gegenmassnahme: `buildWebPage`
reserviert einmalig `kWebPageReserveBytes` (16.384 B, die
Ausgangsseite mit 17 Sendern ist 13.809 B gross), und der
GET-`/`-Handler baut die Seite nur, wenn
`heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT)` diese
Groesse erreicht - sonst 503 statt Absturz. Uebrige
`std::string`-Aufbauten der CometD-/Web-Pfade koennen bei
extremer Fragmentierung weiterhin fehlschlagen (bekanntes
Restrisiko, im Testbericht vermerkt). Keine Protokoll- oder
API-Aenderung; Host-Tests unveraendert 1.204/0.

## D-050: Statusseite fragmentweise schreiben statt Seitenpuffer (3d.4-Hardwarefix)

**Kontext:** Die D-049-Nachbesserung (dauerhaft behaltener
16-KB-Seitenpuffer, damit die Seite auch waehrend einer
ProxySession aus dem Heap bedient werden kann) brach den
TLS-Start: Sobald die Seite vor einem Senderstart einmal
aufgebaut worden war, zerschnitt ihr Block den
zusammenhaengenden `MALLOC_CAP_DEFAULT`-Heap-Bereich. Vor dem
Handshake lagen nur noch ~28 KB frei (groesster Block 17.396 B
statt ~51-55 KB), die CA-Bundle-Pruefung scheiterte
reproduzierbar mit PSA -141 (`UNKNOWN ERROR CODE (0080):
(000D)`), 5 Wiederverbindungsversuche -> FAILED
(`serial_3d_h11fix4.log`). Die Web-GETs lieferten in diesem
Lauf zwar 200, aber es lief gar keine Proxy-Session mehr.

**Entscheidung:** Die Seite wird gar nicht mehr als String
aufgebaut. `buildWebPageTo(WebStatus, PageSink&)` schreibt
kleine Fragmente (Escape inklusive) in eine Senke; der
HttpServer nutzt eine `ChunkedPageSink` mit 512-Byte-
Stapelpuffer und sendet die Antwort als chunked HTTP direkt
ins Socket (`respondWebPage`). Entfernt: `webPageBuffer_`,
`kWebPageReserveBytes`, `buildWebPageInto()` und die
503-Heap-Schranke aus D-049. `buildWebPage()`/`htmlEscape()`
bleiben fuer die Host-Tests (String-Senke). Schreib-Chunk-
Framing ist jetzt in `writeChunkData()` gebuendelt (keine
Allokation).

**Folgen:** Weder ein grosser Allokationsschritt (abort())
noch ein behaltener Block (TLS -141) kann mehr auftreten;
die Seite ist auch parallel zum HTTPS-Proxy per 200
verfuegbar (H11-Retest `serial_3d_h11fix5.log`: 8/8 GETs
vollstaendig, 0 Abbrueche, PLAYING durchgehend; vor dem
Handshake `malloc-frei 63428, maxblock 55284` trotz
vorherigem Seitenaufbau). HTTP-seitig aendert sich nur das
Antwort-Framing der Statusseite (chunked statt
Content-Length); Keep-Alive bleibt. Host-Tests
unveraendert 1.204/0, Python 25/25.

## D-051: Log-Kuerzungen ohne String-Kopie (3d.4-Hardwarefix)

**Kontext:** Im H10-Dauerlauf (DLF-HTTPS) abortierte die
Firmware ~0,4 s nach dem Proxy-Session-Start und startete
neu (Nutzerbefund "laeuft nicht", `serial_3d_h10c.log`). Der
per addr2line dekodierte Backtrace zeigt
`HttpServer::flushPendingStreamEvents` (Zeile des
`LOGD("CometD Push: %s", event.substr(0, 256).c_str())`):
Die LOG-Makros werten ihre Argumente immer aus, `substr`
alloziert also einen eigenen String - bei dem durch
TLS-Sitzung (Recordpuffer) und Ringpuffer fragmentierten
Heap schlug die Allokation fehl (`std::bad_alloc` ->
`abort()`), obwohl die Log-Zeile nur Diagnose ist. Fuenf
weitere Log-Stellen nutzten dasselbe Muster.

**Entscheidung:** Alle Log-Kuerzungen in `HttpServer.cpp`
per printf-Praezision (`%.256s`/`%.512s` auf `c_str()`)
ersetzen - keine Kopie, keine Allokation. Funktionale
`substr`-Nutzung in Parsern (StreamResolver, Request-
Zerlegung) bleibt unveraendert (kleine, zweckgebundene
Werte; kein Laufzeit-Log-Pfad).

**Folgen:** Der Abort-Pfad ist eliminiert; die Log-Ausgabe
ist identisch begrenzt. Uebrige Allokationen in CometD-
Aufbau-Pfaden (Event-Strings selbst) bleiben Restrisiko
bei extremer Fragmentierung (D-049). Host-Tests
unveraendert 1.204/0; H10-Retest mit dem Fix offen.

## D-052: Kurze Socket-Timeouts in der Proxy-Streaming-Phase (3d.4-Hardwarefix)

**Kontext:** DLF-HTTPS-Dauerlauf (H10) lief 34,7 min stabil
(0 Abbrueche, `serial_3d_h10d.log`, STMt-Auswertung:
Eingangspuffer fast immer ~0, Ausgangspuffer stabil
~2,3-2,5 MB von 3,53 MB, Heap-Minimum stabil) und endete
dann ohne Nutzeraktion: Das Radio schloss die Proxy-
TCP-Verbindung (`Radio-Schreiben unvollstaendig (0/1024)`
-> `Radio hat Proxy-Verbindung geschlossen`), die
SlimProto-Verbindung blieb dabei bestehen (0 Disconnects).
Im Log klaffte zur selben Zeit eine 10,2-s-Luecke ohne
jede Zeile (auch keine 5-s-SYSTEM-Zeilen): Die
Hauptschleife war blockiert. Ursache (*bestaetigt* aus
Code + Zeitstempeln): `available()`/`read()` des
TLS-Clients warten bis zum Socket-Timeout (Connect-Wert
10 s, `kUpstreamTimeoutMs`), wenn kein TLS-Record
ankommt. Eine Upstream-Pause (Ausloeser selbst
*unbelegt* - Server-Segmentpause oder WLAN-Stall,
*plausibel*) hielt die Schleife 10 s fest; die STMt-
Zaehler des Radios zeigen in dieser Zeit nur +1.456 Byte
Empfang und +1 s Positionsfortschritt. Das Radio
beendete nach seiner eigenen Wartezeit den Strom.

**Entscheidung:** Nach erfolgreichem Connect/Handshake
wird das Upstream-Socket-Timeout fuer die Streaming-
Phase auf `kStreamSocketTimeoutMs` (100 ms) gesetzt
(`SO_RCVTIMEO`/`SO_SNDTIMEO` zieht die Core bei jedem
read()/write() nach); `available()` blockiert dann die
Schleife hoechstens ~100 ms je Aufruf. Connect-,
Handshake- und Kopfphase behalten die 10 s. Zusaetzlich:
Radio-Client-Schreibtimeout 1 s (nimmt `write()` nichts
an, greift die vorhandene Peek-/Consume-Logik) und
`playback.fail(...)` beim Schliessen der Radio-
Verbindung, damit der Status nicht veraltet auf PLAYING
stehen bleibt. Kein Reconnect in diesem Pfad: Das Radio
hat geschlossen; ein ESP32-Neustart wuerde gegen seinen
Willen spielen.

**Folgen:** Kurze Upstream-Pausen (< Radio-Wartezeit)
werden transparent ueberbrueckt, SlimProto/Web bleiben
waehrenddessen bedienbar. Laengere Pausen fuehren weiter
zum geordneten Session-Ende mit ehrlichem FAILED-Status.
Host-Tests unveraendert 1.204/0; H10-Retest (>=60 min)
laeuft mit dem Fix.

## D-053: Nicht-blockierendes Schreiben ans Radio (3d.4-Hardwarefix)

**Kontext:** Der H10-Retest mit D-052 (`serial_3d_h10f.log`)
brach schon nach ~77 s mit derselben Signatur ab: Das
Radio schloss die Proxy-Verbindung, und im Log fehlten
exakt 10,0 s komplett (keine SYSTEM-Zeilen). Auswertung
der STMt-Felder: Der Ausgangspuffer des Radios war auf
99,6 % (3,515/3,528 MB) gesaettigt - SqueezePlay liest
dann (normale Flusskontrolle) nicht mehr aus dem Socket.
Die ESP32-Core-Funktion `NetworkClient::write()` probiert
bei nicht schreibbarem Socket 10x mit je 1 s `select()`
(`WIFI_CLIENT_MAX_WRITE_RETRY`/`WIFI_CLIENT_SELECT_
TIMEOUT_US` der Core 4.0.0) - bis zu 10,0 s Blockade der
Hauptschleife, unabhaengig von `setTimeout()` (nur
SO_SNDTIMEO, per MSG_DONTWAIT umgangen). In dieser Zeit
liest der Proxy weder Upstream noch SlimProto nach;
beim Timeout-Ruecklauf ist die Radio-Seite bereits weg.
Damit war der eigentliche Blockierer gefunden - nicht
(wie in D-052 vermutet) das TLS-`available()`; dessen
100-ms-Timeout bleibt als Schutz bestehen.

**Entscheidung:** `pollStream()` schreibt ans Radio
nicht-blockierend: `select()` mit Timeout 0 auf dem
Socket (`WiFiClient::fd()`), nur bei Schreibbereitschaft
`lwip_send(..., MSG_DONTWAIT)`. Rueckgabewert 0 heisst
"spaeter erneut" (stiller Break, kein Log-Spam bei
normaler Flusskontrolle); Teilschreiben wird wie bisher
per Ring-Peek/Consume behandelt. Das wirkungslose
1-s-Radio-`setTimeout` aus D-052 wird entfernt.

**Restrisiko:** Dieselbe Core-Retry-Schleife steckt in
den Schreibpfaden von HttpServer (CometD/Web) und
SlimProtoServer (kurze strm-Frames). Dort ist die
Empfaenger-Seite des Radios klein/dauerlesend; ein
10-s-Freeze ist dort nicht beobachtet worden, bleibt
aber moeglich (dokumentiert, nicht in diesem Fix).

**Folgen:** Die Hauptschleife kann durch ein nicht-lesendes
Radio nicht mehr blockiert werden; Flusskontrolle laeuft
ueber Ringpuffer + Poll-Wiederholung. Host-Tests
unveraendert 1.204/0; H10-Retest (>=60 min) laeuft mit
dem Fix (`serial_3d_h10g.log`).

## D-054: bad_alloc-Schranke fuer CometD-/Request-Stringaufbauten (3d.4-Hardwarefix)

**Kontext:** Der H10-Lauf mit D-053 (`serial_3d_h10g.log`)
abortierte ~67 s nach dem DLF-Proxy-Start (ESP32-Uptime
198.501 ms) und startete neu. Per addr2line dekodierter
Backtrace: `HttpServer::pushServerStatusNow` (Zeile 1241)
-> `cometd::buildSlimDataEvent` -> `std::string`
`operator+`/`_M_append` -> `operator new` ->
`__cxa_throw` -> `terminate`. Das Radio hatte seine
CometD-Streaming-Verbindung in dieser Sitzung alle paar
Sekunden neu aufgebaut (Subscribe um 190.403, 194.056 und
198.444 ms); der dritte Serverstatus-Push scheiterte bei
fragmentiertem Heap (freier Heap ~74.980 B, aber kein
zusammenhaengender Block mehr fuer den Event-Aufbau -
Groesse des fehlenden Blocks *unbelegt*, Muster
Fragmentierung durch Connect-Churn + TLS-Proxy-Sitzung).
Dies ist das in D-049 als Restrisiko vermerkte Szenario.

**Entscheidung:** Allokationsfehler in den CometD-/
Request-Pfaden degradieren statt abortieren:
`pushServerStatusNow` faengt `bad_alloc` und ueberspringt
den Push (ohne Zeitstempel-Update, naechster Zyklus
versucht es erneut); der Playerstatus-Push in
`pollStreamEvents` ist ebenso geschuetzt (Push-Stand
bleibt unveraendert); `processRequest()` ist eine
Wrapper-Schranke um `processRequestImpl()` - bei
`bad_alloc` wird nur geloggt und die Verbindung
geschlossen (kein Antwortversuch, das Radio verbindet
sich bei Bedarf neu). Verwendet wird `catch(...)`, die
Core-Build wirft nachweislich (Backtrace oben).

**Folgen:** Einzelne Status-Pushes koennen unter
Heap-Druck ausfallen (fuer das Radio folgenlos, naechster
Push/Zyklus aktualisiert), aber kein Reboot mitten in der
Wiedergabe mehr. Host-Tests unveraendert 1.204/0;
H10-Retest mit dem Fix: h10h endete bei DLF nach 19,3 min
durch Verbindungsverlust. Der Folgelauf h10j mit SomaFM HTTPS
bestand mit 65,5 min (*bestätigt*, TEST_REPORT §12.2, Abgleich
2026-12-17). Die Ursache des DLF-Stillstands bleibt *unbelegt*.

## D-055 – Radio Browser als Etappe 4a (17.12.2026)

**Kontext** – Der neue Auftrag folgt auf 3d. D-019 hat die ursprüngliche
Python-Etappe 4 ersetzt. Das vorhandene Protokoll und die Senderwahl
sind bereits am Gerät erprobt.

**Optionen** – Ergebnisse direkt in StationStore und Menüs einbinden
oder zunächst als unabhängige serielle Abfrage bereitstellen.

**Entscheidung** – Eigenständiger Client mit austauschbarem Transport.
SCPI erhält einen Client über ScpiStatus. Das Radio spricht weiterhin
ausschließlich die bisherigen Protokolle mit dem ESP32.

**Folgen** – INFO kann die aktuelle Seite lokal lesen. Kein NVS-Schreiben,
kein automatischer Aufruf von Stream-URLs, kein zusätzlicher Web-Endpunkt.
Der Titel des lokalen Commits steht in ROADMAP unter 4a.

## D-056 – Begrenzter HTTPS-Abruf und Auswahl der Server (17.12.2026)

**Kontext** – Ohne PSRAM ist Speicher besonders während TLS knapp.
Die DNS- und API-Liste lieferte beim PC-Test nur de1, gerade dieser
Host meldete 503. fi1 war erreichbar (RESEARCH, Radio Browser).

**Optionen** – Dynamische Liste mit zusätzlichem Abruf und JSON-Baum,
oder kleine Hostliste mit DNS pro Verbindung und Streaming-Parser.

**Entscheidung** – Zufälliger Start bei fi1 oder de1, erfolgreicher
Server bleibt bevorzugt, bei Fehler einmal zum anderen wechseln.
Die Liste ist im Quellcode gepflegt. Kein zusätzlicher Bibliotheksbedarf.
NTP und CA-Bundle wie in 3d. Die neue Seite ersetzt die alte nur nach
vollständigem Lesen und erfolgreicher Validierung.

**Folgen** – DNS findet Adressen, neue Hostnamen erfordern einen Build.
Das synchrone Verfahren belegt den loopTask während der Suche.
Aktive Wiedergabe sperrt daher Netzwerkabfragen. Ein zweiter paralleler
TLS-Client mit eigenem Task-Stack wäre bei den Messwerten von 3d
riskant (*plausibel*). Auswirkungen auf Keepalive und maximalen Stack
im Leerlauf sind am Gerät zu prüfen (*unbelegt*).

## D-057 – Puffer vor der TLS-Prüfung freigeben (4a, 17./18.12.2026)

**Kontext** – *Bestätigt* beim ersten Flash von 4a: Beide API-Server und
der SomaFM-HTTPS-Proxy scheiterten bei der Signaturprüfung mit PSA −141.
Auch die Suche nach dem gestoppten Proxyversuch scheiterte. Die gesamte
Heap-Anzeige sagt wenig über den für TLS nutzbaren Speicher aus (D-046).

**Optionen** – Inaktive Puffer freigeben oder die Weboberfläche abschalten.
Der HTTP-Anfragepuffer wird auch für CometD benötigt. Abschalten der
Seite allein würde vor allem Flash sparen (*plausibel*).

**Entscheidung** – Browser und Resolver geben Playlist und ungenutzten
Proxy-Ring vor TLS über denselben Helfer frei. Die Radio-Anfrage und
der nachgelagerte Upstream-Kopf teilen einen Puffer. Nach der Prüfung
des Tokens wird die Anfrage nicht mehr benötigt. Vier Arbeitsfelder
liegen nur während pollStream auf dem Stack. Überhänge verbleiben
im Proxy. Die Zertifikatsprüfung bleibt aktiv.

**Folgen** – *Bestätigt* am Code: 6.144 B weniger dauerhafte Puffer
im Proxy und bis zu 4.096 B zusätzliche lokale Arbeitsfelder in der
Datenphase. Kein zusätzlicher Stackbedarf daraus während des
TLS-Handshakes (getrennte Funktion). Ergebnisse in TEST_REPORT §13.

## D-058 – Web-UI abschalten und Redirect-Speicher begrenzen (4a, 18.12.2026)

**Kontext** – Nach D-057 gelang die API-Suche, beim erneuten Wechsel
zum HTTPS-Proxy trat PSA −141 wieder auf (*bestätigt*). Der Nutzer
wünscht bei Speicherknappheit die Deaktivierung der Weboberfläche.

**Optionen** – Gesamten HTTP-Server anhalten oder nur die Bedienseite
abschalten. Für Redirects feste Maximalpuffer, gekürzte Schlüssel oder
die bereits gebildeten vollständigen Schlüssel behalten.

**Entscheidung** – `kWebUiEnabled=false` deaktiviert GET / einschließlich
Steueraktionen. POST /cometd und /jsonrpc.js bleiben erreichbar.
Jede ResolverSession behält maximal sechs vollständige kanonische
Schlüssel per String-Tausch. Beim nächsten Start gibt sie alte
Speicherblöcke frei. Keine verkürzten Hashwerte als Schleifenkriterium.

**Folgen** – Pro Session entfallen sechs pauschale 512-B-Felder.
Stattdessen fallen sechs String-Objekte und bei längeren Zielen deren
Zeichenpuffer an. Lange Redirect-Ketten können weiterhin den Heap
belasten. Die UI bleibt im Quellcode für einen späteren Build erhalten.

## D-059 · 18.12.2026 · Online-Sender flüchtig auswählen

**Kontext** – Die 4a-Suche hält eine Seite im RAM. Die lokale Auswahl und
Favoriten sollen beim Ausprobieren eines Treffers erhalten bleiben.

**Entscheidung** – Menü und SCPI teilen diese Seite. Statt eines Imports
in StationStore übernimmt der Player Name, URL und Format. Die Menü-ID
enthält Seitenrevision und Position. Neue Menüabrufe verlangen bei aktiver
Wiedergabe eine Pause, um gleichzeitige TLS-Verbindungen zu vermeiden.

**Folgen** – *Bestätigt im Hosttest* sind die Ablehnung alter IDs und
der Zugriff auf die letzte Seite. Der Nutzer muss nach einem Wechsel
die aktuelle Liste öffnen. Die Formatprüfung ist eine Vorauswahl.
Die tatsächliche Abspielbarkeit hängt vom Stream ab.

## D-060 · 4b · Mehr RAM für die Zertifikatsprüfung

*Bestätigt* auf 0.6.0 nach rund 62 Minuten Laufzeit im Leerlauf bei
der Messung. Beide API-Server scheiterten bei der Zertifikatsprüfung
mit PSA −141. Vor dem Verbindungsaufbau waren 52.564 Byte für malloc
frei, größter Block 25.588 Byte. Speicherknappheit ist *plausibel*.

Statt die TLS-Prüfung zu ändern oder regelmäßig neu zu starten,
speichert StationStore URLs und Logos bedarfsgerecht als Strings.
Der NVS-Text und die Anzahl möglicher Sender bleiben gleich.
Der SlimProto-Puffer umfasst Kopf, maximale Nutzlast und einen
TCP-Leseblock. Vor jedem weiteren Lesen leert der Parser alle
vollständigen Frames. Das spart statisches RAM. Die dynamischen
Felder benötigen abhängig vom Inhalt Heap und können fragmentieren.

## D-061 · 4b · Fehlender Audiofortschritt am Proxy

*Bestätigt* in TEST_REPORT §16 sind zwei Stillstände bei weiterhin
aktivem SlimProto. Eine reine Prüfung der TCP-Verbindung oder von
PLAYING erkennt diesen Fall nicht. Ein reiner Upstream-Neuaufbau
würde den möglicherweise blockierten Radio-Socket beibehalten.

**Entscheidung** – Zeit seit dem letzten erfolgreichen Audioschreiben
ab Eintritt in die Datenphase messen. 20 s sind ein gewählter Grenzwert,
kein Geräteparameter. Kurze Flusskontrolle und vorübergehende
Ressourcenfehler tolerieren, dauerhafte Schreibfehler sofort behandeln.
Bei Zeitüberschreitung mit oder ohne wartende Daten beide Verbindungen
schließen und den vorhandenen Controller zur Wiederaufnahme nutzen.
Ein vom Radio geschlossener Kanal bleibt im bisherigen Stopppfad.

**Folgen** – Höchstens fünf durch diese Überwachung ausgelöste
Neustarts pro manuellem Start, unabhängig von zwischenzeitlichem STMs.
Normale Verbindungsversuche des Controllers und Upstream-Retries
haben eigene Grenzen. Eine längere legitime Sendepause kann einen
Neustart auslösen. Protokolliert werden Dauer, Puffer und errno.

## D-062 · 4c · Menüseite und API-Abruf trennen

Eine größere feste API-Seite würde die beiden 10er-Puffer für die
aktuelle und die geprüfte Antwort vergrößern. Der zweite liegt auf dem
Stack. Die Speicherknappheit aus D-060 spricht dagegen.

**Entscheidung** – Die serielle Seite bleibt der erste Block. Für das
Radio bis zu 40 zusätzliche Ergebnisse mit Namen, URL, Codec und HLS-Flag
bedarfsgerecht speichern. Jeder Menütreffer erhält Revision und Position.
Beim Blättern um 50 wechselt die Revision. Ohne Streaming-Verbindung
erfolgt die Abfrage synchron. Mit Streaming werden weitere Blöcke nach
dem CometD-Ack in der Hauptschleife geladen. Dazwischen kann der ESP32
SlimProto bedienen. Die Anzeige erhält das angeforderte Fenster zusammen.

**Folgen** – Jeder HTTPS-Aufruf selbst bleibt synchron. Eine volle
Liste benötigt bis zu fünf erfolgreiche API-Abrufe. Kleine Fenster können
bis zum Erreichen des tatsächlichen Endes eine vorläufige Gesamtzahl
melden. Die Bedienseite bleibt aus, die Liste wird nicht in NVS gespeichert.

## D-063 · 4c · Senderanzeige nach Wiederverbindung

*Bestätigt* durch Nutzer und COM4 auf 0.7.0. ABC Relax ist hörbar,
angezeigt bleibt 4U 70s Flower. Nach ESP-Neustart wurde bei einer
fortgesetzten Sitzung nur serverstatus wiederhergestellt. Ein fehlender
playerstatus-Push ist eine *plausible* Ursache, kein nachgewiesener
Fehler am Radio.

**Entscheidung** – Die vorhandene Streaming-Sitzung weiterverwenden.
Bei Wiederaufnahme ohne Abo nach HELO den Kanal aus der Sitzungskennung
und dem angemeldeten Player bilden. Echte Abos und Abmeldungen haben
Vorrang. Keine neue Handshake-Pflicht, keine Speicherung von Geräte-IDs.
Sendername und Ende der Startphase separat auf Änderungen prüfen.
Auch bei Titelwechsel den Playlist-Zeitstempel aktualisieren.

**Folgen** – Zusätzliche Statusmeldungen beim Übergang von wartend zu
spielend und bei gleichnamigen Titeln auf verschiedenen Sendern. Eine
korrekte Empfangsanzeige muss am Gerät bestätigt werden.

## D-064 · 4d · WLAN-Profil über USB

**Kontext** – SSID und Passwort sollen ohne neue Firmware einstellbar
sein. Web-UI und zusätzlicher WLAN-Zugangspunkt bleiben aus.

**Entscheidung** – Ein serieller Befehl für beide Werte. Eigener
Preferences-Namensraum radio-wifi, je ein Datensatz für Versuch und
bestätigtes Profil. Beim Boot Versuch vor Benutzung entfernen. Erst
nach WLAN-Verbindung mit der gewählten SSID und IP das bestätigte
Profil ersetzen. Bei Timeout nach 40 Sekunden neu starten.

**Folgen** – Nach Abbruch des Versuchs gilt beim nächsten Start
das bisherige Profil. Kein Test auf Internet oder Radio. USB-Konsole
überträgt Klartext, keine zusätzliche Verschlüsselung der gespeicherten
Werte durch die Anwendung. Keine Leseabfrage für SSID oder Passwort.
Die Firmware-Vorgabe kann Zugangsdaten enthalten. Keine Firmware-
Binärdateien veröffentlichen.

## D-065 · 19.12.2026 · Sechs feste Speicherplätze am Radio

Die Reihenfolge der Favoriten kann sich ändern, Suchtreffer verfallen.
Daher eigene Zuordnungen in NVS (presets-v1) statt Listenpositionen.
Lokale Sender per ID, Online-Sender als Kopie von Name, URL und Format.
Ein Schreibvorgang pro Änderung, Belegungsstatus erst nach erfolgreichem
Schreiben ändern. Streamadressen können veralten und liegen lokal im Klartext.
Die Bedienung erfolgt ausschließlich über den CometD-Anfragekanal der
aktiven SlimProto-Gegenstelle. Der IP-Vergleich ist keine kryptografische
Authentifizierung. Einsatz im vertrauten Heimnetz. Keine Änderung der
Radio-Firmware, kein neuer Dienst und keine zusätzliche Bibliothek.

## D-066 · 19.12.2026 · Flash-Aufteilung für 4g

*Bestätigt* · ESP32 mit 4 MiB, bisher 9.329 Byte Programmreserve.
WLAN-Profil, Sender und Stationstasten nutzen Preferences in NVS.
Das reservierte SPIFFS war vollständig leer. Keine Änderung der
Logitech-Firmware und kein Zugriff auf das Radio für die Umstellung nötig.

Das Profil min_spiffs aus dem installierten ESP32-Core 4.0.0 erhält
beide App-Slots und vergrößert jeden um 655.360 Byte. Ein Layout mit
nur einem Slot würde spätere OTA-Updates erschweren. Eine eigene
Partitionstabelle wäre zusätzlich zu pflegen. Die Verschiebung von
SPIFFS erfordert auf anderen Geräten vorab eine Prüfung auf Nutzdaten.
OTA selbst ist weiterhin nicht implementiert.

Web-UI bleibt aus. Debug-Aufrufe über LOGD werden im Info-Build
wegoptimiert, ausführliche Diagnose bleibt über Neubau verfügbar.
Die genutzten Netzwerk- und TLS-Bibliotheken bleiben erhalten.
Der größere Flash-Bereich erweitert den Laufzeit-Heap nicht.

## D-067 · 19.12.2026 · Favoriten über das Senderkontextmenü

Die bestehende Favoritenliste wird gemeinsam mit SCPI genutzt. Ein
separater Online-Katalog würde die Wiedergabe- und Speicherpfade verdoppeln.
Daher nur beim expliziten Hinzufügen über die aktuelle Treffer-ID eine
spielbare URL übernehmen, bereits vorhandene URL wiederverwenden.
Entfernen löscht nur die Markierung. Die sechs Stationstasten bleiben
unabhängig. Keine URL aus dem Menürequest übernehmen.

Die bisherigen NVS-Blöcke wurden vor dem Schreiben gelöscht. Stattdessen
einen Blob im selben Namensraum schreiben und den Rückgabewert prüfen.
Fehlschlag bei Menüänderung stellt die serialisierten Daten im RAM wieder
her. Alte Blöcke bleiben als Lesefallback bei fehlendem Blob erhalten.
Beim Downgrade auf 4g sind spätere Änderungen daher nicht sichtbar.
Keine Radio-Firmwareänderung, kein direkter Gerätezugriff erforderlich.

## D-068 · 19.12.2026 · Sendersuche über die native Eingabe

SqueezePlay stellt eine Texteingabe bereit. Deshalb ein Menüpunkt mit
getaggtem Parameter search statt einer eigenen Tastatur oder neuer
Weboberfläche. Nur der Suchtext gelangt als Namensfilter zum vorhandenen
Radio-Browser-Client. Das bestehende 96-Byte-Limit und die Pausenregel
bleiben bestehen. Keine zusätzliche Trefferliste und keine Speicherung
des Suchbegriffs in NVS. CometD-Anfrageinhalte nicht protokollieren.
Die Änderung erfolgt auf dem ESP32 ohne Eingriff in die Radio-Firmware.

## D-069 · 19.12.2026 · Senderdetails im vorhandenen Playerstatus

*Bestätigt im Quelltext* · Die bestehende Ansicht unterstützt drei
Textfelder und ein Bild. Wir verwenden diese Felder ohne Eingriff in
die Radio-Firmware. Der Interpret stammt aus dem vorhandenen ICY-Parser.
Die Albumzeile bündelt die Senderangaben. Stream-Bitrate hat Vorrang
vor dem Verzeichniswert. Änderungen an Interpret, Favorit oder den
Zusatzdaten aktualisieren den Playlist-Zeitstempel und den Status-Push.

Pro Suchtreffer maximal 31 Byte Genre und 127 Byte Bildadresse.
Zusätzliche Treffer speichern die tatsächlichen Stringlängen. Kein
Bilddownload auf dem ESP32. Bildadressen mit Zugangsdaten, IP-Literalen,
explizitem Port oder Query werden ausgefiltert. Das ist keine Prüfung des
DNS-Ziels. Die Radio-Software kann einen externen Bilddienst verwenden.
Favoriten nutzen die optionale info-Zeile und das bestehende Logo-Feld.
Das Binärformat der Tasten bleibt unverändert. Ohne passenden Eintrag
im Katalog haben diese keine zusätzlichen Verzeichnisdaten.

## D-070 · 19.12.2026 · Webplanung 4q

*Bestätigt* · Die alte GET-Steuerung ist deaktiviert. Port 9000 bedient
bereits CometD und JSON-RPC. In 4q keine Freischaltung, kein Geräteumbau.

*Entwurf* · Eine Vanilla-JS-Quelle, zwei Buildziele. Gemeinsame Ressourcen
vermeiden auseinanderlaufende Oberflächen. Gzip-Arrays im Flash statt
Dateisystempflicht. Port 9000 mit begrenzten Schreibabschnitten und
HTTP-Polling statt zweitem Server oder WebSockets. Die Audioverbindung
hat Vorrang. web/contract.json legt Routen und Grenzen fest.

Nur positiv gelistete HTTP-Befehle vor dem gemeinsamen Parser freigeben.
Gerätetoken über USB, restriktive Origin- und Host-Prüfung, keine
administrativen LAN-Operationen. Alte GET-Aktionen entfernen und
Legacy-Zugriff separat begrenzen. Physische Tasten weiterhin nur am Radio
belegen. Pages-Zugriff optional mit lokalem Direktlink. Browsergrenzen,
Zugriffsschutz und Speicherziele müssen in 4r–4z praktisch geprüft werden.

## D-071 · 19.12.2026 · 4r · Gemeinsame statische Vorschau

**Kontext** – Der WROOM-32 hat kein vorausgesetztes PSRAM. Der alte
GET-Zweig konnte den Player steuern. Eine zweite Oberfläche oder ein
zusätzlicher Webserver würde Wartungs- und Speicheraufwand erhöhen.

**Entscheidung** – web/src ist die einzige Quelle für die spätere
Pages-Ausgabe und die Firmware. Python erzeugt Gzip-Arrays im Build
mit festem Zeitstempel und ETags aus den komprimierten Bytes.
Der bestehende Server auf Port 9000 sendet aus dem Flash pro Durchlauf
höchstens 512 Byte und setzt kurze Schreibvorgänge am Byteoffset fort.
GET liefert nur fest zugeordnete Ressourcen, die alte WebPage bleibt
isolierte Testreferenz. Die Vorschau arbeitet mit synthetischen Daten.

**Folgen** – Python wird beim Build benötigt. Kein neuer Task und keine
komplette Seite im Heap. Bestätigte Größen siehe TEST_REPORT §27.
HTTP-SCPI und die Prüfung der Legacy-Zugriffe folgen in 4s.

## D-072 · 20.12.2026 · 4s · USB-Kopplung und Zugriffsgrenzen

**Kontext** · Der HTTP-Server wird mit dem Originalradio geteilt.
Der serielle Parser kann bereits beim Parsen Nebenwirkungen auslösen.

**Entscheidung** · Statt alle USB-Kommandos nachträglich zu filtern,
vor dem gemeinsamen Parser Methode, Quelle, Token und vollständigen
Befehl prüfen. Status direkt aus dem RAM. Eine kleine wartende Aktion
nach Abschluss der Antwort im Loop ausführen. Für API-Antworten den
4r-Puffer wiederverwenden. Sechs IP-Einträge mit 60 s Inaktivitätsfrist
und ein gemeinsames Limit von 180/min mit Burst 15. Nur Geräte-IP als
Host. Pages pro Boot über USB aktivierbar. Ein einziger SHA-256-Digest
in Preferences statt eines Klartext-Tokens, PSA aus dem ESP32-Core.

**Folgen** · Erneute Kopplung ersetzt den vorherigen Zugang. USB und
lokales HTTP setzen eine vertrauenswürdige Umgebung voraus. CometD
verwendet weiterhin Sitzungskennung und Gegenstelle, kein Browser-Token.
IP-Bindung ist kein Identitätsnachweis. Testumfang siehe §28.

## D-073 · 21.12.2026 · Zweites Arduino-Ziel für 4s

**Kontext** · Nutzerauftrag für den zusätzlich angeschlossenen ESP32-S2.
Erster Linker-Lauf 800 Byte über der statischen DRAM-Grenze.

**Entscheidung** · Eine Codebasis, zwei getrennte Builds mit min_spiffs.
Der S2 verwendet natives USB-CDC und eigene Server- und DHCP-Namen.
Statt Senderplätze zu streichen oder PSRAM vorauszusetzen, pro Eintrag
die flüchtige Statuskopie auf 31 Zeichenbytes plus Nullbyte beschränken.

**Folgen** · Längere Diagnosen dort abgeschnitten. Playerfehler und
NVS-Format bleiben unverändert. 736 Byte Segmentreserve im Linker,
siehe MEMORY_USAGE. Kein Firmwareaustausch zwischen Chiptypen.

## D-074 · 30.12.2026 · Stabilitätskorrektur 4s

**Kontext** · RX blieb vor den dokumentierten Abbrüchen stehen.
Der Schreibpfad über NetworkClient konnte danach die gemeinsame
Schleife sekundenlang blockieren. Der Auslöser bleibt ungeklärt.

**Optionen** · Kürzere Socket-Timeouts, separater Task oder wie beim
Proxy nicht blockierend senden. Ein zusätzlicher Task kostet Stack
und erfordert Synchronisierung. Die Core-Retryschleife hat eine
eigene Wartezeit. Daher MSG_DONTWAIT mit getrennten Puffern für
SlimProto, HTTP-Anfragen und CometD-Streaming. Nur Reste dynamisch
halten, maximal 2.048 / 8.192 / 8.192 Byte. Bei Überlauf, Speicherfehler
oder drei Sekunden Rückstau den betroffenen Socket schließen.
Nach Ende der Warteschlange den Speicher freigeben.

**Folgen** · Ein Schreibaufruf pro wartendem Puffer und Schleifenrunde,
höchstens 1.024 Byte beim Nachsenden. TX zählt angenommene Frames,
keine Bestätigung des Empfängers. Zeitgrenzen sind Projektentscheidungen.
Einmalige Wiederaufnahme für denselben Player gemäß RECONNECTION §6.
Kein Eingriff am Logitech-Gerät. Größen und Tests siehe TEST_REPORT §29.
## D-075 · USB-WLAN als Teilauftrag 4v

Der Nutzer priorisiert die WLAN-Einrichtung vor 4t und 4u. Diese bleiben
offen. Statt LAN-Zugriff nutzt die statische Seite in docs/ ausschließlich
USB und das vorhandene NVS-Testprofil. Der asynchrone Scan liefert Namen
hexadezimal, um Zeilengrenzen zu schützen. Ein NVS-Marker unterscheidet
Fehlversuche auch bei identischer SSID. Pro Test entstehen zusätzliche
NVS-Schreibzugriffe. Das Terminal erlaubt nur Diagnoseabfragen.
Der Installer und die Radioansicht bleiben separate Aufgaben.

## D-076 · Installer als eigenes Pages-Dokument
Ein allgemeiner Installationsdialog genügt für den geforderten Vergleich
von OTA-Daten und Partitionen nicht. Daher direkt Espressifs esptool-js
mit eigener Prüfung statt des ESP-Web-Tools-Dialogs. GitHub Actions
erzeugt ein gemeinsames Pages-Artefakt ohne Binärdateien in Git. Nur
die aktuelle Version steht bereit. Der WLAN-Dialog behält connect-src
'none'. Die Flash-Seite lädt nur eigene Dateien und erhält kein Passwort.

## D-077 · 4t · Bedienung am Radio und statische Speichergrenzen

30.12.2026. Bestätigt durch Code und Zielbuilds. Die alte Oberfläche
zu löschen würde die optionale 4s-API verlieren. Den ganzen Server
abzuschalten würde die Menüs des Radios unterbrechen. Deshalb steuert
ENABLE_WEB_FRONTEND nur Assets, Zusatz-API, Antwortzustand und
Webaktionen. Headerprüfung, Herkunftsschutz und Slim-Berechtigungen
sowie die USB-Kommandos einschließlich Schlüsselverwaltung bleiben.
Der separate Pages-Build braucht keinen Asset-Generator.

Der Request für strm wird vor dem Frameversand ins Startpayload kopiert.
Der Sendepuffer kann daher zuvor als Arbeitsbereich dienen. Status je
Sender bleibt flüchtig und auf 31 Zeichenbytes plus Abschluss begrenzt.
Der Proxy leiht einen Ringabschnitt bis zum synchronen send und konsumiert
nur bestätigte Bytes. Dekodierung erfolgt erst bei leerem pending-Puffer.
Keine Änderung an NVS-Formaten, Taskgröße oder Standardpuffer. Feste
Testwerte mit absteigendem Fallback nach dem TLS-Aufbau. Dynamische
Anpassung und PSRAM-Nutzung bleiben 4v vorbehalten.

## D-078 · 4t · UTF-8 an der Puffergrenze und vor JSON-Ausgabe

31.12.2026. Bestätigt durch synthetische Hosttests. Statt den
96-Byte-Titelpuffer zu vergrößern prüft die ICY-Normalisierung den
Platz für das gesamte nächste Zeichen und den Nullabschluss. Bei
Platzmangel endet der Text. Der gemeinsame Prüfer in Utf8.h erkennt
auch ungültige Sequenzen in anderen JSON-Textfeldern. Dort wird jedes
ungültige Byte durch ein Fragezeichen ersetzt. Unveränderte Durchleitung
der Original-Streamdaten. Keine Änderung der Verbindungslogik.
Ein Zusammenhang mit dem Verschwinden des Radios aus der DHCP-Liste
ist unbelegt.
