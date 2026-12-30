# Webprojekt · 4r · Lokale Vorschau

**Implementiert** · Die gemeinsame Quelle unter web/src wird von
web/tools/build_web.py als fünf Ressourcen mit festen Pfaden erfasst.
Neu sind ein lokaler Bildplatzhalter, eigene SVG-Symbole, sieben Ansichten
und simulierte Sender. Keine API-Aufrufe, keine dauerhaften Änderungen,
kein Steuern des Radios. Die spätere Pages-Ausgabe kann dieselben Quellen
über relative Verweise laden. Anleitung in [web/README](../web/README.md).

WebResponse.h erzeugt den Antwortkopf im verbrauchten Request-Puffer.
HttpServer sendet je Loop höchstens 512 Byte mit MSG_DONTWAIT, behandelt
Teilschreibvorgänge und bricht langsame Übertragungen ab. Gzip ist nötig.
Cache-Treffer mit identischem If-None-Match erhalten 304. Browserantworten
schließen den Request-Slot. Der separate CometD-Slot bleibt erhalten.
Der bisher deaktivierte GET-Aktionszweig ist entfernt. CSP connect-src
ist für diese Vorschau gesperrt. Erst in 4s nach Prüfung der Zugriffsregeln
für die eigene API öffnen. Ergebnisse und offene Punkte siehe TEST_REPORT §27.

## Historische Architekturgrundlage 4q

Stand 19.12.2026. **Bestätigt** bezeichnet geprüften Bestand.
**Entwurf** bezeichnet Entscheidungen für die nächsten Etappen.
**Offen** bezeichnet Messungen oder Funktionen ohne Nachweis.

## Bestand vor 4q

Lokal ist 4j als 39620c6 integriert, einschließlich 4h und 4i.
Für 4k bis 4p gibt es keine eigenständigen Einträge in Roadmap, Changelog
oder lokaler Commitfolge. Keine Etappe daraus als abgeschlossen zählen.
Öffentliches main per ls-remote mit 50e78a9 abgeglichen, Stand 4i.
Beide Historien getrennt halten. Weder dort noch im lokalen Baum gibt
es unter .github/workflows bestehende Actions. tools/monitor_playback.ps1
ist lokale, unversionierte Vorarbeit zu 4f. Kein Teil dieses Builds.

| Baustein | Bestätigter Iststand | Entwurf für Integration |
|---|---|---|
| HttpServer | Port 9000, ein Request-Slot mit 4096 Byte, 512-Byte-Leseabschnitte, 3 s Leerlauf, eigener CometD-Push-Slot | API und Asset-Routen vor Fallback prüfen. Browserantworten schließen, Logitech-Keepalive erhalten |
| WebPage | kWebUiEnabled=false, serverseitige GET-Formulare und 512-Byte-Senke | Alten Aktionszweig vollständig abtrennen. Sein Einschalten wäre eine Umgehung |
| ScpiCommands und main | ScpiHandler::handle, buildScpiStatus, executeScpiAction, pollScpi. 256 Byte Eingabepuffer, response[1600]. Einige Handler wirken bereits beim Parsen | Richtlinie vor dem Parser. USB-Ausgabe und HTTP-Transport getrennt, gleicher Dispatcher |
| PlaybackController | Zustände, ICY, Format, Bitrate, Fehler, Pufferdaten | Quelle für Istwerte. displayTitle hat Fallback, metaTitle ist der eigentliche Titel |
| SlimProtoServer | Steuert das Radio auf 3483, direkte und über Proxy geführte Streams, Auswahl und Lautstärke | Einziger Player. Keine simulierten Tasten- oder CometD-Schreibbefehle aus der UI |
| RadioBrowserClient | Synchroner DNS/TLS-Abruf, zwei Server, Zehnerblöcke, bis 50 Treffer, gemeinsame Revision. HttpServer setzt Nachladen schrittweise fort | Abfragen außerhalb des Request-Handlers takten. Auch ein Block kann blockieren. Latenz vor Freigabe prüfen |
| StationStore | 24 Sender einschließlich bis zu 14 eigener, Favoriten, 10 zuletzt gespielte Sender, NVS-Snapshot und Altleser | Keine zweite Senderdatenbank. Titelhistorie fehlt, MRU ist eine Senderliste |
| WifiManager und main | WLAN-Verbindung und Wiederanlauf, Profiltest mit Rückfall, USB-Provisionierung | WLAN-Geheimnisse ausschließlich über USB, Webstatus nur RSSI und Erreichbarkeit |
| StreamProxy | Port 9001 für Audio, 16 KiB Ring bei Bedarf, TLS, ICY und Wiederanläufe | Unverändert reservieren. Keine Assets auf diesem Port, keine Logo-Dekodierung |
| Build | PowerShell spiegelt src und Config.h, optional private Secrets.h, Arduino CLI prüft min_spiffs. PlatformIO hat entsprechendes Profil | In 4r generierte Dateien explizit in beide Builds aufnehmen. Public-Build ausschließlich aus sauberer Kopie |

## Messbasis

NodeMCU-32S, ESP32-WROOM-32, 4 MiB Flash, kein PSRAM vorausgesetzt.
Die tatsächliche Flashgröße und Partitionen wurden in TEST_REPORT §22
geprüft. Buildmessungen mit identischem Profil, Angaben in Byte.

| Stand | Programm | Slot frei | Globale Variablen | rechnerischer Rest laut CLI |
|---|---:|---:|---:|---:|
| 4j vor Webplanung | 1.309.991 | 656.089 | 89.076 | 238.604 |
| 4q Kontrollbuild | 1.309.991 | 656.089 | 89.076 | 238.604 |

*Bestätigt am ESP32* · Eine Stichprobe über USB bei 92 s Uptime,
PLAYING, verbunden, AUTO, TX 0. Heap frei 95.628, Minimum seit Boot
67.024, größter Block 53.236 Byte. Kein Vergleich mit aktiver HTTPS-Last.
Loop-Stack konfiguriert auf 32 KiB. Tatsächlicher Tiefststand offen.
Der rechnerische RAM-Rest ist kein Messwert für den freien Heap.

## Entwurf ab 4r

Eine HTML5-Quelle unter web/src, CSS3, eigene SVG und Vanilla-JS-Module
für API, Player, Listen, Favoriten und Diagnose. web/github ergänzt nur
Übersicht, Installation, USB, WLAN und Dokumentationsnavigation. Beide
Ausgaben aus denselben Quelldateien erzeugen. Modulpfade relativ zum
Einstieg. Lokale API relativ zu /api, Pages mit explizitem Geräteziel.
Keine weiteren Server, Tasks, Frameworks, externen Schriften oder lokalen
CDN-Abhängigkeiten. Keine Pflicht für Dateisystem oder PSRAM.

Hauptansicht wie ein dunkler Hi-Fi-Receiver mit türkisem Fokus, großen
Bedienelementen, Tastaturbedienung und sichtbaren Beschriftungen.
Mobil einspaltig, ab verfügbarer Breite Player und Listen nebeneinander.
Kopf mit ESP32 Radio Server und Verbindungszustand. Radio, Sender,
Favoriten, Radio Browser, Titelhistorie, System und Diagnose als Ansichten.
Logo, Sender, Interpret, Titel, echtes Album falls verfügbar, Format,
Bitrate, RSSI, Zustand, Start, Stopp, vor/zurück und Pegel. Mute nur bei
gemeldeter Unterstützung. Sechs Web-Schnellwahlen auf die ersten sechs
Favoriten, ohne Umbelegung der physischen Stationstasten. Keine
automatischen Bewegungen. Alle Fremdtexte über textContent. Bild nur als
img mit geprüfter öffentlicher HTTPS-URL, ohne Referrer oder Token,
sonst lokales SVG. Der Browser kontaktiert dabei ggf. den Bildanbieter.
Ohne Netz bleiben Bedienoberfläche und Ersatzbild vollständig lokal.

### Asset-Pipeline

1. Python-Standardbibliothek, explizite Pfadliste, feste Sortierung und
   UTF-8. Keine privaten Dateien, Symlinks außerhalb des Quellbaums oder
   Pages-Module einbetten. Kein fehleranfälliges Regex-Minifying.
2. Pro Ressource gzip mit Level 9, mtime=0 und leerem Dateinamen.
   Starke ETags aus SHA-256 der ausgelieferten Bytes. Zwei saubere Builds
   mit gleicher Toolchain byteweise vergleichen und rückdekomprimieren.
3. Ausgabe firmware/generated/WebAssets.h und .cpp mit const uint8_t
   PROGMEM und Flash-Tabelle für Pfad, MIME, Länge und ETag. Keine
   generierten Kopien von Hand pflegen. Pages bekommt normale Dateien.
4. GET /, CSS, JS und SVG als text/html, text/css, text/javascript
   (jeweils UTF-8) bzw. image/svg+xml. Content-Encoding gzip, exakte
   Content-Length, Cache-Control no-cache, Vary Accept-Encoding, ETag,
   304 bei Treffer. Ohne gzip-Unterstützung 406 vorsehen. Keine gesamte
   Datei im Heap. Kein paralleles Transfer-Encoding bei Content-Length.
5. Schreibmechanismus von HttpServer wiederverwenden. writeAllTo hat
   eine Schleifengrenze, aber keine harte Zeitgarantie für client.write.
   Ausschnitte von maximal 512 Byte direkt aus Flash, Offset bei Teilwrite
   fortsetzen, pro Loop begrenzen, langsame Clients abbrechen. Keine
   Browserarbeit in den langlebigen CometD-Slot schieben.

### Aktualisierung und Prüfplan

Pro Tab eine laufende Fetch-Anfrage. Status alle 3 s, System alle 15 s,
Listen bei Bedarf. Steuerbefehl priorisieren, danach Status sofort lesen.
Regleränderungen zusammenfassen, höchstens vier pro Sekunde, letzten Wert
übernehmen. Kein blindes Wiederholen von Schreibaktionen. Hintergrundtabs
pausieren, bei Rückkehr aktualisieren. AbortController nach 5 s, Offline-
Hinweis, Wiederholung nach 3, 6, 12, 24, maximal 30 s. Eingaben am Radio
werden beim nächsten Status übernommen.

4r prüft zunächst mit synthetischen Daten, deaktivierter Steuerung und
abgeschaltetem Internet bei 360 und 1280 Pixel Breite. Ziel unter 25 KiB
gzip gesamt und unter 2 KiB zusätzlichem statischem RAM gegenüber 4q.
Größe der komprimierten Nutzdaten und Linker-Differenz getrennt erfassen.
4s–4z messen freien Heap, Minimum, größten Block, Stack-Hochwassermarke
und Antwortzeiten vor, unter und nach Last. Kontrolllauf ohne Webzugriffe
gegen einen und zwei Browser mit gleichem Stream. Direkt und HTTPS,
Senderwechsel, 50 Treffer, Favoriten, Tasten, WLAN-Wiederverbindung,
CometD-Status, TX-Fortschritt bei Proxy und hörbare Aussetzer prüfen.
Geplante Grenzwerte und Tests sind noch keine Messergebnisse.
