# AUDIO_FORMATS – Unterstützte Formate und Container (Etappe 3d.2)

Stand: 2026-12-13. Quelle der Klassifikation:
`streamresolver::formatFromContentType`/`kindFromContentTypeAndPath`
(host-getestet, `testStreamResolver`) und die Formatbyte-Politik in
`PlaybackController`/`SlimProtoServer`. Entscheidungen: D-042.
**Hardware-Belege:** HTTP-MP3 und HTTP-AAC/ADTS direkt (3b, Versuch 5);
alles Übrige in dieser Tabelle ist implementiert/host-getestet, aber
am Gerät noch nicht abgenommen (TEST_REPORT §12).

## 1. Tabelle

| Inhalt | Erkennung | SlimProto-Format | Weg | Stand |
|---|---|---|---|---|
| MP3 (`audio/mpeg`, `audio/mp3`, `audio/x-mp3`) | Content-Type | `m` | direkt oder Proxy | direkt *bestätigt* (3b/3c); Proxy offen |
| AAC/ADTS (`audio/aac`, `audio/aacp`, `audio/x-aac`, `audio/aac-adts`) | Content-Type | `a`, PCM-Feld `2` | direkt oder Proxy | direkt *bestätigt* (Versuch 5/3b-Katalog); Proxy offen |
| AAC in MP4 (`audio/mp4`, `audio/x-m4a`, `codecs=mp4a…`) | Content-Type/Parameter | - | **abgewiesen** (`aacInOtherContainer`, Fehler 1006) | host-getestet; begründet: Formatbyte `a` bedeutet ADTS, MP4-Wiedergabe *unbelegt* |
| HLS (`.m3u8`, Apple-MPEGURL-CT, `#EXT-X-`) | Pfad/CT/Body | - | **abgewiesen** (1006) | host-getestet, bewusst nicht in 3d |
| M3U/PLS-Playlists | CT/Pfad/Body | folgt Zieleintrag | Auflösung, dann Direkt/Proxy | host-getestet; Hardware offen |
| Andere `audio/*`-Typen | Content-Type | - | abgewiesen (1006) | host-getestet |
| Kein Audio (HTML, generisch) | Content-Type | - | abgewiesen (1006) | host-getestet |

Fallback über die URL-Endung (`.mp3`/`.aac`/`.adts`, sonst die
bisherige URL-Ableitung aus 3b) greift nur, wenn der Content-Type
keine Aussage trifft - z. B. bei `audio/*`-Fehldeklarationen;
das aufgelöste Format gewinnt immer gegen die Stations-Vorkonfiguration
(`setResolvedStream` setzt `currentFormat_`).

## 2. Plausibilitätsprüfung gegen die Radio-Antwort

Im Direktpfad prüft `onResp` die Radio-`RESP`-Content-Type gegen das
gestartete Format: AAC-Antwort bei MP3-Start (und umgekehrt) sowie
jede MP4-Art sind Formatfehler (1006) mit `strm q`; generische
`audio/*`-Angaben bleiben erlaubt. `STMn` (Format abgelehnt) wird
ebenfalls auf 1006 abgebildet. Diese Wächter sind host-getestet;
ihre Hardware-Wirkung im Direktpfad ist seit 3b belegt, im
Proxy-Pfad steht sie aus.

## 3. AAC-Vertiefung

- Der korrekte ADTS-Fall nutzt exakt die gemessene Form aus
  Versuch 5 (Format `a`, PCM-Sample-Size `2`, Threshold 20) - im
  Direktpfad hardware-belegt, im Proxy wird derselbe Frame gegen
  den ESP32-Proxy geschickt (das Radio sieht lokal MP3/AAC ohne
  TLS) - *plausibel*, Hardwaretest 3d.4 ausstehend.
- HE-AAC/AAC+ (`audio/aacp`) wird als AAC/ADTS klassifiziert und mit
  Formatbyte `a` gestartet - ob die konkrete Radio-Firmware
  HE-Profile dekodiert, ist *unbelegt* (kein Sender dieser Art im
  3c-Katalog). Kein separates Profil-Flag wird gesetzt.
- Container-Erkennung ist headerbasiert; ein Server, der ADTS als
  `audio/mp4` falsch deklariert, wird abgewiesen (sicherer Fehler
  statt stummer Fehlwiedergabe; als offene Frage vermerkt).

## 4. Bewusst nicht enthalten

Kein Transcoding, kein Decoding auf dem ESP32, kein HLS, keine
Ogg/FLAC/WMA-Unterstützung (HELO-Caps existieren, aber Wiedergabe
dieser Formate ist weder in 3b/3c gemessen noch in 3d adressiert).
