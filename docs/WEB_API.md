# HTTP-API · Spezifikation 4q

**4s, 20.12.2026** · Im Code umgesetzt sind nur GET /api/status und
POST /api/scpi mit USB-Kopplung (SCPI_COMMANDS). Testergebnisse in
TEST_REPORT §28. Spätere Routen bleiben Entwurf. [Vertrag](../web/contract.json).
Alle Pfade auf dem vorhandenen Server an Port 9000. UTF-8. API-Antworten
mit Cache-Control: no-store. JSON verwendet application/json. Unbekannte
Werte sind null, bekannte Nullwerte bleiben Zahlen. JSON nur mit korrektem
Escaping erzeugen, möglichst direkt in begrenzte Schreibfragmente.

## Routen und Daten

| Methode und Pfad | Inhalt | Ab |
|---|---|---|
| GET /api/status | Aktueller Playerzustand, keine Netzabfrage | 4s |
| POST /api/scpi | Ein erlaubter Befehl als text/plain, optional charset=utf-8 | 4s |
| GET /api/info | Firmware, Uptime, Heap-Minimum, größter Block, verfügbare Fähigkeiten und Fehlerzähler | 4t |
| GET /api/stations | Katalog in Speicherreihenfolge | 4u |
| GET /api/favorites | Markierte Katalogeinträge, dieselbe Reihenfolge | 4u |
| GET /api/history | Zuletzt gemeldete Titel, höchstens zehn, flüchtig | 4u |
| POST /api/radiobrowser | Suche einreihen oder aktuelle Treffer-ID abspielen bzw. als Favorit übernehmen | 4u |
| GET /api/radiobrowser | Gespeicherten Auftragsstatus und bereits geladene Treffer lesen | 4u |

### Status

- connected = initialisierte Radio-Sitzung, state = PLAY:STAT?, volume =
  0–100 oder null ohne Player. station = aktueller Sendername, favorite =
  Markierung des zugehörigen Katalogeintrags, bei keinem Treffer false.
- artist und title = tatsächliche ICY-Felder. album bleibt null ohne
  Musik-Album. Die CometD-Albumzeile aus 4j enthält Senderinformationen.
  logo = optionale geprüfte Bildadresse. codec = MP3 oder AAC, bitrate
  in kbit/s. Fehlende Angaben durch null kennzeichnen.
- rssi in dBm, freeHeap in Byte, uptime in Sekunden. Keine SSID, MAC,
  Stream-URL, NVS-Inhalte oder Zugangsdaten. /api/info liefert zusätzlich
  version, heapMin, heapLargest, stackFreeMin (Byte oder null), reconnects
  und capabilities. Keine Mutmaßung über Stummschaltung oder Stackreserve.

### Befehlsweg

USB und HTTP nutzen einen gemeinsamen Dispatcher aus main.cpp mit
buildScpiStatus, ScpiHandler::handle und executeScpiAction. Die serielle
Zeilenpumpe bleibt Transport. HTTP prüft **vor** handle die vollständige
Zeile. Bereits handle kann WLAN-Änderungen anstoßen oder die API abfragen.
Exakte Großschreibung, keine Präfixfreigabe, keine Aliase, keine zweite
Zeile, NUL, Steuerzeichen, Semikolon oder zusätzliche Argumente.

| Erlaubt | Argument |
|---|---|
| PLAY:START, PLAY:STOP, PLAY:VOL?, PLAY:STAT?, PLAY:CONN?, NET:IP? | keines |
| PLAY:VOL | eine Dezimalzahl 0–100 |
| STAT:SEL, STAT:FAV:ADD, STAT:FAV:DEL | eine bekannte ID aus dem Katalog, 1–31 ASCII-Zeichen, nur Buchstaben, Ziffern, Bindestrich und Unterstrich |

Alles andere standardmäßig verweigern. Insbesondere NET:WIFI samt
Varianten, *RST, Moduswechsel, PLAY:URL, freie Netzwerkziele, Tokenverwaltung
und RADIO:* nie durch die HTTP-SCPI-Brücke reichen. USB-Verhalten bleibt
erhalten. POST mit PLAY:VOL 50 liefert bei Annahme OK, Abfragen liefern
nur den SCPI-Wert. Erfolg bedeutet Annahme, nicht abgeschlossenen Streamstart.
Zustandswechsel im Loop ausführen und über Status nachlesen. Während eine
Aktion wartet, keine zweite annehmen. Geräteseitige Fehler als SCPI-Code
und kurze Meldung ohne Echo von Eingaben.

### Listen und Suche

Abfrageparameter offset ab 0, limit 1–10, Standard 10. Doppelte Parameter,
Überlauf und unbekannte Schlüssel zurückweisen. Antwort mit offset, limit,
total (ggf. null), more, revision und items. Senderfelder id, name, codec,
bitrate, favorite, country, genre, logo. Keine vollständigen Suchdaten
duplizieren. Historie enthält Sender, Titel, Interpret und Messzeit seit Boot,
nur bei Titeländerung ergänzen, keine persistente Hörchronik.

POST als JSON mit op=search, filter=name|country|language|tag|top,
value (1–96 UTF-8-Byte, bei country zwei Buchstaben, bei top weglassen)
und optional offset für die nächste API-Seite. Nur feste API-Hosts.
Antwort 202 mit job. GET mit job, offset, limit liefert pending, ready
oder failed. GET löst niemals eine Suche aus. op=play oder op=favorite
akzeptiert ausschließlich job, revision und eine aktuelle spielbare
Treffer-ID. Gemeinsamen Warteschritt und vorhandene Auswahl- und
Favoritenlogik nutzen. Veraltete Revision nach Radio- oder USB-Suche → 409.
Nur ein Auftrag, begrenzte Lebensdauer, bei laufender Wiedergabe keine
neue TLS-Suche. Weder DNS noch Streamstart im Handler. Vor 4u prüfen,
ob der synchrone Einzelblock für CometD rechtzeitig zurückkehrt und bei
Bedarf weiter aufteilen. Kein zusätzlicher dauerhafter Task.

## Zugriffsschutz vor Freischaltung in 4s

1. **USB-Kopplung.** Erst nach bewusster lokaler Aktion ein zufälliges
   gerätespezifisches Token mit 32 Zufallsbytes erzeugen. Nur über USB
   einmalig ausgeben, Ausgabe im Terminal unterdrücken. Nur dessen Digest
   in NVS speichern, zeitkonstant vergleichen, Rotation und Widerruf nur
   über USB. Ohne Einrichtung API gesperrt. Kein Standardkennwort. Die
   USB-Kommandos stehen in SCPI_COMMANDS. Das Terminal muss die
   einmalige Antwort vertraulich behandeln.
2. **Authentisierung.** Authorization: Bearer für alle API-Pfade, auch
   Lesezugriffe. Token nur im flüchtigen Zustand der Oberfläche, nie in
   HTML, URL, Logs, Browser-Speichern, Cookies oder Weiterleitungen.
   Fetch ohne credentials, ohne Referrer, redirects ablehnen. Bei direktem
   Wechsel zur lokalen Seite dort erneut koppeln bzw. Token eingeben.
3. **Host und Origin.** Genau ein Host aus aktueller Geräte-IP oder
   explizit konfiguriertem Gerätenamen mit Port 9000. Keine beliebige
   Namensauflösung, Wildcards oder Vertrauen in Forwarded-Header.
   Lokale Origin exakt gleich dem Geräteursprung. Bei schreibenden
   API-Anfragen Origin erzwingen. GET ohne Origin nur mit gültigem
   Host und Token erlauben. Fremde, mehrfache und null-Origin ablehnen.
4. **CORS.** Optionaler Pages-Zugriff standardmäßig aus, lokal über USB
   freigeben. Nur https://basti0772.github.io exakt zulassen. Der
   Repositorypfad ist keine Sicherheitsgrenze, alle Seiten dieses
   Ursprungs teilen das Vertrauen. OPTIONS nur für passende API-Route,
   Origin, angeforderte Methode und Authorization/Content-Type ohne Token
   mit 204 beantworten. Vary: Origin, keine Credentials und kein Stern.
   Preflight löst keine Aktionen aus. Auch einfache Formular-POSTs
   benötigen Token und Origin. CORS ersetzt keine Authentisierung.
5. **Begrenzung.** Gesamte Anfrage höchstens 4096 Byte, SCPI-Body
   1–255 Byte, Such-JSON maximal 512 Byte. Eindeutige Content-Length
   bei POST, kein Transfer-Encoding, keine mehrdeutigen Längen oder
   Pipeline. Idle 3 s, absolute Browserfrist 5 s. Pro IP begrenzter
   Token-Bucket mit 60 Anfragen/min und Burst 5, volumenbezogen max.
   4/s. Kleine feste Tabelle, globales Limit und 429 mit Retry-After.
   Ein Tab fragt regulär 24-mal pro Minute ab. Logitech getrennt behandeln.
6. **Altpfade.** GET / mit action, url, mode, station oder vol darf
   niemals steuern. Alten Formularzweig entfernen, WebPage nicht einfach
   einschalten. POST /cometd ist ein eigener, bisher nicht vollständig
   geschützter Steuerpfad. Favoriten und Tasten prüfen schon radioPeer,
   Play, Mixer, Handshake und Suche jedoch nicht durchgängig. Vor 4s
   Browser-Origin auf Legacy-Pfaden abweisen, schreibende Player-Aufrufe
   an initialisierte SlimProto-Gegenstelle und gültige Sitzung binden.
   Frühe Handshakes und Reconnect separat am Radio testen. /jsonrpc.js
   nur bestehende Leseoperation erlauben. Keine API-Tokens für das
   Originalradio erzwingen. Peer-IP ist kein Identitätsnachweis.
7. **Vertrauensgrenze.** Lokales HTTP schützt weder vor Mitlesen noch
   Manipulation. Token und Seite können im Netz abgefangen werden. Nur
   vertrauenswürdiges LAN, keine Portfreigabe, kein öffentliches WLAN.
   USB-Einrichtung bleibt vom LAN unabhängig.

Fehlercodes 400 Syntax, 401 Token, 403 Quelle/Befehl, 404 Route, 405
Methode, 408 Timeout, 409 Konflikt, 413 Größe, 415 Medientyp, 422 Wert,
429 Rate, 503 ausgelastet. Keine internen URLs, Stacktraces oder Secrets
in Fehlermeldungen. In 4s alle Grenzen und Autorisierungsfehler mit
synthetischen Requests prüfen und fehlende Nebenwirkungen nachweisen.
