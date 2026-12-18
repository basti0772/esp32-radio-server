# TESTED_RADIO_STATIONS – Getestete Sender und Ergebnisse

**Stand:** 2026-12-10  
**Mitschnitt:** `captures/radio_20261210_005444.pcapng` (Versuch 5, 300 s, lokal, nicht versioniert)  
**Referenz:** `docs/DIRECT_STREAMING.md`, `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`, `docs/TEST_REPORT.md` §8

**Legende:**  
✅ *bestätigt* = im Mitschnitt framegenau nachgewiesen (SlimProto-Frames, TCP-Flüsse, RESP/cont/META)  
◐ *plausibel* = aus Quelle/Messung abgeleitet, aber nicht direkt getestet  
○ *unbelegt* = offen, nicht getestet

**Datenschutz:** Alle Adressen sind Pseudonyme. `<Radio-IP>` = Radio im ICS-Subnetz, `<LMS-IP>` = `198.51.100.1`, `<ext-001>` = per DNS aufgelöste IPv4-Adresse von `ice1.somafm.com` (kein TLS für das Radio im Direct-Fall).

---

## 1. Testmatrix (Versuch 5)

Alle drei Tests liefen nacheinander in einer 300-s-Aufnahme (ca. 35 s je Test), über LMS-CLI auf dasselbe bereits verbundene Radio. Hörbarkeit wurde vom Nutzer bestätigt (alle drei Tests hörbar).

| # | Start (UTC) | URL | Schema/Codec | Erwartung (LMS-Quelle) | SlimProto `strm s` | Audio-Pfad | RESP | `cont` | META | Hörbar (Nutzer) |
|---|-------------|-----|--------------|------------------------|--------------------|------------|------|--------|------|-----------------|
| 1 | 23:55:06Z | `http://ice1.somafm.com/groovesalad-128-mp3` | HTTP / MP3 | Direct (*bestätigt*) | Autostart **`3`**, `format='m'`, `server_port=80`, `server_ip=<ext-001>`, Request an Stationsserver | **Direkt** `<Radio-IP> → <ext-001>:80` (803.520 B Station→Radio) | 729 B, `200 OK`, Icecast, `audio/mpeg`, `icy-metaint: 45000` | **Ja**, `metaint=45000`, loop=0, guids=0 (23:55:08.772Z) | Ja (23:55:10.408Z, Titel) | ✅ |
| 2 | 23:55:42Z | `http://ice1.somafm.com/groovesalad-128-aac` | HTTP / AAC (ADTS) | Direct (*bestätigt*) | Autostart **`3`**, `format='a'`, `pcm_sample_size='2'` (ADTS), `server_port=80`, `server_ip=<ext-001>`, Request an Stationsserver | **Direkt** `<Radio-IP> → <ext-001>:80` (804.960 B Station→Radio) | 675 B, `200 OK`, Icecast, `audio/aac`, `icy-metaint: 45000` | **Ja**, `metaint=45000` (23:55:43.850Z) | Ja (23:55:45.592Z, Titel) | ✅ |
| 3 | 23:56:17Z | `https://ice1.somafm.com/groovesalad-128-mp3` | HTTPS / MP3 | **Proxy** (*bestätigt*, kein `CanHTTPS`) | Autostart **`1`**, `format='m'`, `server_port=9000`, `server_ip=0.0.0.0`, `GET /stream.mp3?player=<MAC> HTTP/1.0` an LMS | **Proxy** `<Radio-IP> → <LMS-IP>:9000` (802.679 B LMS→Radio) | 480 B, `200 OK`, LMS-Server, `audio/mpeg` | **Nein** (wie bei Proxy beobachtet) | Nein | ✅ |

---

## 2. Einzelheiten je Test

### 2.1 Test 1 – HTTP-MP3 (Groove Salad 128 kbit/s MP3)

- **Zeitfenster:** 23:55:07.658Z `strm s` → ~23:55:42Z (nächster Test)
- **DNS:** LMS löste `ice1.somafm.com` auf (`<ext-001>`); **keine** Stations-DNS-Abfrage des Radios im Ethernet-Mitschnitt.
- **Request-String** (im `strm s`, 300 Byte):
  ```
  GET /groovesalad-128-mp3 HTTP/1.0
  Cache-Control: no-cache
  Connection: close
  Accept: */*
  Host: ice1.somafm.com
  Range: bytes=0-
  User-Agent: iTunes/4.7.1 (Windows; N; Windows 11 (64-bit); 8664; DE; cp1252) SqueezeCenter, Squeezebox Server, Lyrion Music Server/9.1.1/1779815526
  Icy-MetaData: 1
  ```
- **Stations-Antwort** (GET 23:55:08.340Z, 200 OK ab 08.614Z): `Content-Type: audio/mpeg`, `icy-br: 128`, `icy-metaint: 45000`.
- **`RESP`** (23:55:08.765Z): Voller Icecast-Kopf, `icy-metaint: 45000`.
- **`cont`** (23:55:08.772Z): `0000afc8000000` → `metaint=45000`, `loop=0`, `guids=0`.
- **`META`** (23:55:10.408Z): `StreamTitle='Oine & Thomas Lemmer - About You';StreamUrl='https://somafm.com/logos/512/groovesalad512.jpg';` + NUL-Padding.
- **Datenvolumen:** Station→Radio 803.520 Byte (559 Payload-Pakete, 34 s); Radio→Station 300 Byte (Request). **LMS→Radio in diesem Fenster: 0 Audio-Byte** (nur SlimProto-Steuerframes).

### 2.2 Test 2 – HTTP-AAC (Groove Salad 128 kbit/s AAC/ADTS)

- **Zeitfenster:** 23:55:42.716Z `strm s` → ~23:56:17Z
- **`strm s`**: `'s' '3' 'a' '2' '?' '?' '?'` (Format `a`, `pcm_sample_size='2'` = ADTS), `threshold=20`, `output_threshold=0`, sonst wie Test 1.
- **Request:** identische Header, Pfad `/groovesalad-128-aac`.
- **`RESP`** (23:55:43.845Z): `Content-Type: audio/aac`, `icy-metaint: 45000`.
- **`cont`** (23:55:43.850Z): identisch `0000afc8000000`.
- **`META`** (23:55:45.592Z): gleicher Titel wie Test 1.
- **Datenvolumen:** Station→Radio 804.960 Byte (560 Payload-Pakete, 34 s).
- **Bewertung:** AAC-Direktwiedergabe im ADTS-Container **bestätigt** (Formatbyte `a`, Feld 3 = `'2'`, hörbar).

### 2.3 Test 3 – HTTPS-MP3 (Groove Salad 128 kbit/s MP3 über TLS)

- **Zeitfenster:** 23:56:19.154Z `strm s` → 23:56:52Z (Ende der Aufnahme)
- **`strm s`**: Autostart `'1'`, Format `'m'`, `threshold=48`, `server_port=9000`, `server_ip=0.0.0.0`, Request `GET /stream.mp3?player=<MAC> HTTP/1.0`.
- **TCP:** Radio baut Verbindung zu `<LMS-IP>:9000` auf (GET 23:56:19.187Z); LMS antwortet ab 23:56:19.209Z `HTTP/1.1 200 OK`, `Content-Type: audio/mpeg`.
- **`RESP`** (23:56:19.267Z): 480 Byte, LMS-Server-Header.
- **Kein `cont`**, **kein TLS**, **keine Radio→443-Verbindung** (0 TLS-Ereignisse im offiziellen Bericht).
- **Datenvolumen:** LMS→Radio 802.679 Byte (reassembled 795.438 Byte, 640 Payload-Pakete, 33 s); Radio→LMS 53 Byte.
- **Ursache:** Radio meldet **kein `CanHTTPS`** in HELO-Capabilities (Versuch 4, *bestätigt*). LMS 9.1.1 leitet HTTPS für diesen Player daher **immer** über den HTTP-Proxy (`/stream.mp3`).

---

## 3. Vergleich mit Versuch 4 (Etappe 2b, interaktiv)

| Merkmal | Versuch 4 (2026-12-09 23:12:49Z) | Versuch 5 Test 1/2 (Direct) | Versuch 5 Test 3 (Proxy) |
|---------|----------------------------------|----------------------------|--------------------------|
| Sender | LMS-eigene Senderliste (MP3) | HTTP-MP3 / HTTP-AAC SomaFM | HTTPS-MP3 SomaFM |
| `strm s` Autostart | `1` (Proxy) | **`3` (Direct + Autostart)** | `1` (Proxy) |
| Ziel-IP im Frame | `0.0.0.0` (Steuerungsserver) | **`<ext-001>` (Stations-IP)** | `0.0.0.0` |
| Ziel-Port | 9000 | **80** | 9000 |
| Request | `/stream.mp3?player=<MAC>` | **Stations-GET mit Host/Range/UA/Icy** | `/stream.mp3?player=<MAC>` |
| `RESP` Quelle | LMS (Server-Kopf) | **Station (Icecast-Kopf)** | LMS |
| `cont` | **Nein** | **Ja** (Metaint aus `RESP`) | **Nein** |
| `META` | Nein | **Ja** (Titel-Updates) | Nein |
| Audio-Pfad | LMS → Radio (4.447.280 B) | **Station → Radio (~804 KB/35 s)** | LMS → Radio (~803 KB/35 s) |
| Hörbar | ✅ | ✅ | ✅ |

**Fazit:** Versuch 4 lief **nur** Proxy (Autostart `1`, kein `cont`). Versuch 5 belegt erstmals **Direkt-Streaming** für HTTP-MP3 und HTTP-AAC (Autostart `3`, `cont`, `META`). HTTPS ist für dieses Radio *bestätigt* Proxy-only.

---

## 4. Weitere getestete Stationen (historisch, vor Versuch 5)

| Sender / URL | Methode | Ergebnis | Quelle |
|--------------|---------|----------|--------|
| `http://ice1.somafm.com/groovesalad-128-mp3` | `curl` + LMS-UA | 206, `audio/mpeg`, `icy-metaint: 45000` | Vorabtest (DIRECT_STREAMING §6) |
| `http://ice1.somafm.com/groovesalad-128-aac` | `curl` + LMS-UA | 206, `audio/aac`, `icy-metaint: 45000` | Vorabtest |
| `https://ice1.somafm.com/groovesalad-128-mp3` | `curl` + LMS-UA | 206, `audio/mpeg`, `icy-metaint: 45000` | Vorabtest |
| (div. SomaFM-Endpunkte) | `curl` Standard-UA | teils 403/404 | Vorabtest → LMS-UA nötig |

*Anmerkung:* Die Vorabtests nutzten `Range: bytes=0-` und den LMS-Legacy-User-Agent; generische `curl`-Requests wurden von SomaFM teils abgelehnt. Für den ESP32 wird dieselbe UA-Vorlage empfohlen.

---

## 5. Empfehlung für die ESP32-Senderliste

Für den Minimal-Server (Etappe 3–7) sollen primär **HTTP-MP3** und **HTTP-AAC**-Sender gelistet werden, da diese **direkt** vom Radio spielbar sind, ohne dass der ESP32 Audiodaten weiterleitet.

- **HTTPS-Sender** nicht als „direct“ ausweisen; entweder HTTP-Alternativen suchen (viele Stationen bieten beides an) oder im Menü als „nur über Proxy spielbar“ kennzeichnen (dann ESP32 muss Audio puffern/forwarden – Etappe 7+).
- Codec-Erkennung anhand der URL-Endung und/oder `Content-Type` im Preflight; `format`/`pcm_sample_size` im `strm s` entsprechend setzen (MP3: `m`/`'?'`; AAC-ADTS: `a`/`'2'`).

---

## 6. Etappe 3b – ESP32-Direktstart (2026-12-12, *bestätigt*)

| # | Start (lokal) | URL | Schema/Codec | Auslöser | SlimProto `strm s` | Audio-Pfad | RESP | `cont` | META | Hörbar (Nutzer) |
|---|---------------|-----|--------------|----------|--------------------|------------|------|--------|------|-----------------|
| 3b-1 | 2026-12-12 (HW-Test) | `http://ice1.somafm.com/groovesalad-128-mp3` | HTTP / MP3 | ESP32-Firmware 0.2.0-stage03b per SCPI `PLAY:START` (Web-UI gleichwertig) | Autostart **`3`**, `format='m'`, `server_port=80`, `server_ip=<ext-002>` (per ESP32-DNS) | **Direkt** `<Radio-IP> → <Stations-IP>:80` (kein Audio durch ESP32) | 729 B, `200 OK`, `audio/mpeg`, `icy-metaint: 45000` | **Ja**, `metaint=45000`, loop=0, guids=0 | Ja (z. B. Titel „Saru – La Perla“) | ✅ (Nutzerbestätigung; Langzeitlauf s. `docs/TEST_REPORT.md` §10) |

Kein LMS im Finaltest (Radio am `ESP32 Radio Server`). Dieselbe
Station war bereits in Versuch 5 über LMS direkt spielbar (Zeile 1);
3b belegt den ESP32 als eigenständigen Steuerungs-Server.

---

## 7. Artefakte

- Rohmitschnitt: `captures/radio_20261210_005444.pcapng` (lokal, `.gitignore`)
- Redigierte Analyse: `captures/radio_20261210_005444.md`, `.json`
- Frame-Inspektion (Pseudonyme): `captures/_inspect12_direct2_out.txt`
- Spezifikationen: `docs/DIRECT_STREAMING.md`, `docs/SLIMPROTO_PLAYBACK_SEQUENCE.md`

---

## 8. Eingebauter Katalog Etappe 3c (2026-12-12, header-verifiziert)

Verfahren: `curl` mit Range-Abruf und LMS-Legacy-UA (wie §4), nur
HTTP-Status/Content-Type geprüft (kein Abspielen über den PC). Alle
folgenden Antworten: `200` mit angegebenem `Content-Type` (*bestätigt*
als Header-Eigenschaft; Hörbarkeit am Radio ist für die SomaFM-MP3/
AAC-Endpunkte aus §1/§6 belegt, für die übrigen Katalog-Sender erst
nach dem 3c-Hardwaretest *plausibel*).

| ID | Name | URL | Format | Header-Ergebnis |
|----|------|-----|--------|-----------------|
| `soma-groovesalad-mp3` | SomaFM Groove Salad | `http://ice1.somafm.com/groovesalad-128-mp3` | MP3 128 | 200 `audio/mpeg` (ESP32-hardwarebewährt, §6) |
| `soma-groovesalad-aac` | SomaFM Groove Salad (AAC) | `http://ice1.somafm.com/groovesalad-128-aac` | AAC 128 | 200 `audio/aac` (LMS-direkt hörbar, §1 Test 2) |
| `soma-dronezone-mp3` | SomaFM Drone Zone | `http://ice1.somafm.com/dronezone-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `soma-lush-mp3` | SomaFM Lush | `http://ice1.somafm.com/lush-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `soma-secretagent-mp3` | SomaFM Secret Agent | `http://ice1.somafm.com/secretagent-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `soma-fluid-mp3` | SomaFM Fluid | `http://ice1.somafm.com/fluid-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `soma-u80s-mp3` | SomaFM U80s | `http://ice1.somafm.com/u80s-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `soma-missioncontrol-mp3` | SomaFM Mission Control | `http://ice1.somafm.com/missioncontrol-128-mp3` | MP3 128 | 200 `audio/mpeg` |
| `dlf-mp3` | Deutschlandfunk | `http://st01.dlf.de/dlf/01/128/mp3/stream.mp3` | MP3 128 | 302 → 200 `audio/mpeg` (HTTP-Redirect, `rndfnk`-CDN; Redirect-Folge im ESP32 host-getestet) |
| `mdr-jump-mp3` | MDR Jump | `http://mdr-284320-0.cast.mdr.de/mdr/284320/0/mp3/high/stream.mp3` | MP3 128 | 302 → 200 `audio/mpeg` (HTTP-Redirect wie DLF) |

**Nicht aufgenommen:** `groovesaladclassic-128-mp3` (404, Stand
2026-12-12) und `vaporwaves-128-mp3` (200 `audio/mpeg`, header-verifiziert
am selben Tag, aber Katalog auf 10 begrenzt). HTTPS-Varianten (z. B.
`https://st01.sslstream.dlf.de/...`, `https://ice1.somafm.com/...`)
bleiben wegen fehlendem `CanHTTPS` vertagt (Etappe 3d, D-018).
Benutzerdefinierte Sender (Web/SCPI-URL) werden als
`custom-<FnvHash>` persistiert (D-030/D-031).

---

## 9. Etappe 3d – Stand beim ersten Build am 13.12.2026

Bis zum ersten Build von 3d.1–3d.4 sind **keine neuen Sender am Radio getestet**
worden (kein Flash in dieser Sitzung, Freigabe ausstehend). Der
eingebaute Katalog bleibt der 3c-Stand (§8, alle HTTP). Neu
implementiert, aber hardware-offen: HTTPS- und Playlist-Wiedergabe
über den ESP32-Proxy (`docs/HTTPS_PROXY.md`), ICY-Anzeige hinter
dem Proxy (`docs/ICY_METADATA.md`). Die H1–H13-Matrix in
`docs/TEST_REPORT.md` §12.2 ist die alleinige Grundlage künftiger
Einträge in dieser Datei (HTTPS-Varianten erst nach H3-Beleg
aufnehmen; Hörbarkeit je Sender einzeln als *bestätigt* werten).

### Nachtrag 17.12.2026 (*bestätigt*, TEST_REPORT §12.2)

- H4: `http://ice.abradio.cz/fajn128.mp3` → HTTPS am selben Host,
  MP3 über Proxy, hörbar, keine Wiederverbindung in den SCPI-Stichproben.
- H3: Deutschlandfunk HTTPS-MP3 hörbar und SomaFM HTTPS-MP3 im
  Dauerlauf belegt. HTTPS-AAC über den ESP32 bleibt *unbelegt*.
- H5/H6: Groove Salad über M3U und PLS bis PLAYING belegt.