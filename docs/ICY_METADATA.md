# ICY_METADATA – ICY-Metadaten und Titelanzeige (Etappe 3d.3)

Stand: 2026-12-13. Module: `firmware/src/IcyMetadata.{h,cpp}` (reine
Logik, host-getestet), `PlaybackController` (Anzeigezustand),
`StreamProxy` (Durchleitung). Entscheidungen: D-040, D-041.
Hardware-Abnahme offen (TEST_REPORT §12).

## 1. Felder

Gelesen werden die ICY-Kopffelder `icy-name`, `icy-description`,
`icy-br`, `icy-genre`, `icy-metaint`, `icy-url` (Auflösung und
Proxy-Kopf) sowie die In-Stream-Blöcke `StreamTitle`/`StreamUrl`
(nach je `icy-metaint` Audiodaten ein Längenbyte + Block mit
Nullfüllung). Anzeigezustand im Controller: Stationsname
(`streamName_`), Titel/Interpret (`metaTitle_`/`metaArtist_`) und
`StreamUrl`; die Anzeige folgt `displayTitle()` = Titel, sonst
Stationsname, sonst Sendername. Begrenzungen: Titel/Interpret je
96 Byte, `StreamUrl` 256 Byte, Kopf-Felder in den jeweiligen
Puffergrößen - längere Werte werden begrenzt, nie unbegrenzt
gespeichert.

## 2. Zustandsmaschine (`icy::Filter`, host-getestet)

- Zählt Audiodaten bis zum Metaint-Abstand, liest danach das
  Längenbyte (Vielfaches von 16) und den Block - auch wenn Block
  oder Abstand über viele TCP-Segmente fragmentiert ankommen
  (byteweise gefütterte Tests inklusive).
- Der Block wird zeichenweise als `StreamTitle='…';StreamUrl='…';`
  ausgewertet (einfache Anführungszeichen entkommbar nicht
  vorgesehen; Semikolons im Titel nach dem LMS-/Icecast-Muster
  begrenzt behandelt - s. Tests).
- Textnormalisierung: Steuerzeichen werden zu Leerzeichen,
  Mehrfach-Leerzeichen kollabieren, gültige UTF-8-Sequenzen bleiben,
  einzelne Bytes ≥ 0x80 werden als Latin-1 nach UTF-8 überführt
  (Overlongs/Surrogate werden verworfen). Titelwechsel werden dem
  Controller gemeldet (`setIcyMetadata`), ohne den Audiostrom zu
  unterbrechen; `StreamTitle="Artist - Titel"` wird in Interpret
  und Titel getrennt (`splitArtistTitle`).
- Modus `kStrip` (Auflösungs-/Vorschaupart): Metadaten werden
  entfernt, nur Anzeige steht. Modus `kPassThrough`: alle Bytes
  unverändert weiter - damit das Radio die Blöcke selbst parst.

## 3. Durchleitung im Proxy (D-040)

Liefert der Upstream `icy-metaint > 0`, arbeitet der Filter im
Proxy im **PassThrough-Modus**: Audiodaten und Metadatenblöcke
fließen unverändert (die Filterlogik beobachtet nur Titel/URL
mit). Begründung (*bestätigt*): Im Direktpfad (3b/3c) parst das
Radio genau diese Blöcke selbst, wenn `cont` den Metaint gesetzt
bekommt; der Proxy-Kopf sendet denselben `icy-metaint` mit
(`docs/HTTPS_PROXY.md` §5). Ohne Metaint gibt es keine Blöcke
(Strip-Modus mit Abstand 0 verändert nichts). Im LMS-Proxy-Fall
(Versuch 5) wurden dagegen keine Metadaten beobachtet - ob das
Radio im ESP32-Proxy-Fall Titel weiterhin selbst zieht, ist
*unbelegt* und Teil der 3d.4-Hardwarematrix (Anzeige im Radio
prüfen; Fallback wäre Strip + eigener Titelanzeige-Pfad).

## 4. Verhältnis zum Direktpfad

Direkt spielt das Radio die Blöcke selbst; der ESP32 erhält
`StreamTitle` zusätzlich als SlimProto-`META` und speichert ihn
(`setMetaTitleFromIcy`, Interpret-Trennung wie oben). Beide Wege
speisen dieselbe Anzeige (Web/SCPI: `PLAY:TITLE?`, `PLAY:ARTIST?`,
Playerstatus-`current_title`). Fehler in Metadaten (zu lang,
kaputtes UTF-8) sind nie ein Wiedergabefehler - die Anzeige bleibt
beim vorherigen Stand.

## 5. Nicht enthalten

Keine Sender-Logo-Auslieferung (Logo ist nur ein optionaler
Referenzstring im Senderdatensatz); kein Parsen von
`icy-genre`-Anzeige im Radio (*unbelegt*); keine Metadaten aus
Playlist-Titeln über den übernommene Eintrags-Titel hinaus.
