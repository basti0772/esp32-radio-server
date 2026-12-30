# Gemeinsames Webprojekt

Stand 4s. Im Browser `http://<ESP32-IP>:9000/` öffnen. Die IP ist über USB
mit `NET:IP?` abrufbar. Die Vorschau zeigt **synthetische Beispieldaten**.
Sie spielt keinen Ton und sendet keine Steuerbefehle. Neuladen setzt
die Demo zurück. [contract.json](contract.json) beschreibt das geplante Protokoll.
Die Datei ist die Referenz für künftige Generatoren und Tests. Sie darf
keine Konfiguration von Geräten oder Zugangsdaten enthalten.

| Pfad | Zuständigkeit ab nächster Etappe |
|---|---|
| src/index.html | gemeinsamer Einstieg |
| src/css/style.css | Layout und Farben |
| src/js | ES-Module für Transport, Ansichten und Zustand |
| src/icons | eigene SVG-Symbole |
| github | nur Pages, einschließlich USB und Installer |
| tools | Python-Generatoren auf dem Build-Rechner |
| ../firmware/generated | generierte Flash-Assets, beim Arduino-Build im temporären Sketch |
| ../tests/test_web_contract.py | offline ausführbare Vertragsprüfung |

Die fünf Dateien in der Positivliste von tools/build_web.py werden direkt
aus src verarbeitet. Der spätere Pages-Build kann dieselben relativen
Pfade übernehmen. github bleibt für Pages-Erweiterungen reserviert.
Keine externen Pakete. Python 3.13 auf dem Build-Rechner verwenden.

Aus dem Projektverzeichnis in PowerShell

```powershell
python web/tools/build_web.py
python tests/run_tests.py
& ./firmware/test/run_host_tests.ps1
& ./firmware/tools/compile_arduino_cli.ps1
python web/tools/check_browser.py 'C:\Program Files\Google\Chrome\Application\chrome.exe'
```

Der Browser-Test startet einen temporären Testserver nur auf 127.0.0.1
und benutzt isolierte Profile. Optional `--port 9001` bei lokal belegtem
Testport oder `--screenshots <existierendes Verzeichnis>` angeben.
Für die Prüfung am ESP32 nach Flash mit 4r zusätzlich
`python web/tools/check_device.py <ESP32-IP>` aufrufen. Das Skript
prüft komprimierte Bytes, MIME-Typ, ETag, 304, 406 und inaktive API.
Für 4s zusätzlich `--stage 4s` angeben. Dann werden 405 und 401
erwartet. Nach USB-Kopplung im vertrauten LAN prüft
`python web/tools/check_api.py <ESP32-IP>` den Status, die
Befehlsabfrage und Ablehnungen ohne Playeränderung. Token nur in
der verdeckten Eingabe eingeben. Keine Shell-Argumente oder Logs.
Siehe [WEB_API](../docs/WEB_API.md) und [WEB_UI](../docs/WEB_UI.md).
