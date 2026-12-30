# THIRD_PARTY_LICENSES – Fremdkomponenten und Lizenzen

Stand: 2026-12-12 (Etappe 3b). Regel 21: Nur Quellen mit klarer Lizenz
werden verwendet; Herkunft und Lizenz werden hier genannt. Es wird
**kein** fremder Code in die Firmware übernommen; LMS-Quelltext
(GPL) wurde in 2b/02c/3b ausschließlich gelesen, um Protokoll-Fakten
(Byte-Formen, Mapping-Formeln) zu belegen – Implementierungen sind
eigenständig (s. `docs/SCPI_COMMANDS.md`, D-029).

| Komponente | Verwendung | Lizenz (Herkunft) |
|------------|------------|-------------------|
| ESP32 Arduino Core (`esp32:esp32` 4.0.0, Arduino IDE) | Build-Ziel der Firmware (System-Artefakte, `/lib`-Basis) | LGPL-2.1 (Espressif/Arduino; im Toolchain-Paket enthalten) |
| `arduino-cli` (gebündelt in der Arduino IDE) | Nur lokales Kompilier-/Flash-Werkzeug, keine Weitergabe | Modul-/Tool-Lizenz der Arduino IDE (GPL-3.0 für arduino-cli selbst) |
| Strawberry-Perl `g++` (aus lokaler LMS-Installation) | Host-Tests lokal | GPL (Compiler, keine Weitergabe) |
| Lyrion Music Server 9.1.1 (lokal installiert) | Referenzverhalten/Protokoll-Fakten, LMS in 3b-Finaltest nicht benötigt | GPL-2.0 (nur gelesen, nicht übernommen) |
| SomaFM-Streams | Default-Testsender (HTTP-MP3), keine Einbettung von Inhalten im Repo | Stationsbedingungen (nur Verlinkung/Streaming durch das Radio) |

Die Lizenz des **eigenen Projekts** ist noch nicht festgelegt
(offene Entscheidung lt. `README.md`); bis dahin wird nichts
(fremd) veröffentlicht. Quellen und Abrufdatum: `docs/RESEARCH.md`.

## 4w · 30.12.2026
[esptool-js 0.8.3](https://github.com/espressif/esptool-js) Apache-2.0,
[esp-flasher-stub](https://www.npmjs.com/package/esp-flasher-stub)
Apache-2.0 oder MIT, [pako](https://www.npmjs.com/package/pako)
MIT und zlib, [atob-lite](https://www.npmjs.com/package/atob-lite) MIT.
Versionsbindung in web/installer/package-lock.json. Die Distribution
enthält die Paketlizenztexte in firmware/licenses.txt. Build-Werkzeug
[esbuild](https://github.com/evanw/esbuild) MIT.
