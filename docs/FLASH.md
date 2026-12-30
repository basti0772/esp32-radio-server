# Firmware über USB installieren

[Installer öffnen](https://basti0772.github.io/esp32-radio-server/flash.html) · [WLAN einrichten](https://basti0772.github.io/esp32-radio-server/)

1. Chrome oder Edge am Desktop verwenden. Andere serielle Programme schließen, in der WLAN-Seite USB trennen. Datenkabel anschließen. Der ESP32 startet neu und die Wiedergabe stoppt.
2. Klassischen ESP32 (NodeMCU-32S, CP210x) oder ESP32-S2 mit nativem USB wählen. Nur für unverschlüsselte Entwicklerboards ohne Secure Boot mit genau 4 MiB Flash. S2 ist experimentell.
3. **Update** schreibt ausschließlich app0. Nur bei identischer Projekt-Partitionstabelle und identischen Startdaten für app0 möglich. Bei Abweichung bricht die Seite ab. Vorher sichern. Bei Stromausfall während des Schreibens kann die App unbrauchbar werden.
4. **Neuinstallation** ist für leere Boards oder einen bewusst gewählten Neuanfang. Nach Häkchen und Bestätigungsdialog wird der gesamte Flash gelöscht, inklusive aller WLAN-Profile, Sender und anderer Firmware. Die neue Firmware enthält keine WLAN-Vorgabe.
5. Beim S2 vor der Portwahl BOOT halten, RESET antippen, BOOT loslassen. Den Bootloader-Port wählen. Beim klassischen ESP32 startet der USB-UART-Wandler den Bootloader normalerweise automatisch. Falls nötig BOOT während des Verbindens halten. Bei fehlendem Port Datenkabel, CP210x-Treiber und USB-Belegung prüfen.
6. „USB auswählen und prüfen“ drücken und den passenden Anschluss auswählen. Chip und Flash-Größe sowie SHA-256 der Dateien werden kontrolliert. Erst den Schreibdialog bestätigen, wenn alles passt. Kabel bis zur Verifikation angeschlossen lassen.
7. Bei Bedarf RESET drücken. Im WLAN-Dialog erneut verbinden, beim S2 den TinyUSB-Port wählen. Firmware-Version mit der Installer-Seite vergleichen. WLAN einrichten oder vorhandenes Profil prüfen.

## Build und Grenzen

Nur die aktuell gebaute Version wird angeboten. Kein Downgrade-Archiv. Das Manifest enthält für jeden Chip vier Dateinamen, Byte-Offsets, Größen und SHA-256. Die Prüfsummen erkennen Übertragungsfehler, sie sind keine unabhängige Signatur.

GitHub Actions baut nur aus dem öffentlichen Checkout auf main. Der Build erfordert eine fehlende Secrets.h, erzeugt im temporären Sketch eine leere Vorlage und prüft das aufgelöste Upload-Rezept und das zusammengeführte Image. Die Firmware und der gebündelte Treiber existieren nur im Pages-Artefakt. Ein einfacher docs-Webserver stellt nur die Bedienoberfläche bereit. Für die Arduino-Builds wird Core 4.0.0 verwendet.

Der Installer nutzt esptool-js und den RAM-Flasher von Espressif. Die Lizenztexte liegen im Build neben dem Treiber. Keine automatische Löschung bei Lesefehlern. Bei Abbruch im Bootloader RESET drücken. Ein unterbrochenes Update mit derselben Auswahl wiederholen.
