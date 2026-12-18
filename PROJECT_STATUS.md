# Projektstatus – ESP32 Radio Server

Stand 18.12.2026 · Etappe 4b · Firmware `0.6.0-stage04b` · D-059

## Radio Browser im Menü

Unter **Internetradio → Radio Browser** eine Liste und einen Sender wählen.
Für freie Suchbegriffe seriell suchen und am Radio **Letzte Suche** öffnen.
Alternativ fordert `RADIO:PLAY 1` die Wiedergabe von Treffer 1 an.
Keine automatische Speicherung. [Bedienung](docs/SCPI_COMMANDS.md#radio-browser)
und [Teststand](docs/TEST_REPORT.md#14-radio-browser-4b).

*Bestätigt* auf dem geflashten ESP32 sind Menüabruf und MP3-Wiedergabe
per HTTPS-Proxy. Bei beiden seriellen Starts von Groove Salad 2 brach
die Player-Verbindung ab. Ursache offen. Die Programmpartition ist zu 98 % belegt.

4b kompiliert mit Arduino CLI, 1.289.359 Byte Programm (21.361 Byte frei),
103.404 Byte globale Variablen. 1.340 C++-Prüfungen und 25 Python-Tests
bestanden. Das Flashen an COM4 wurde per Hash und Versionsabfrage geprüft.

## Übernahme

*Bestätigt*: Bei Übernahme war `main` auf `f938197` sauber, ohne Remote.
Die vorhandene Implementierung liegt in `firmware/`. `server/` ist historisch.
`tools/` und `tests/` betreffen die lokale Analyse. Die Hardwarebelege
stammen aus den früheren LMS-Mitschnitten und ESP32-Läufen
([Protokoll](docs/PROTOCOL.md), [Testbericht](docs/TEST_REPORT.md)).
Das Radio bleibt auf der originalen Firmware 7.7.3 r16676.

Die frühere Firmware 3d steuert HTTP-Streams direkt und leitet HTTPS
über einen Einzel-Proxy weiter. Menü, Favoriten, Senderdatenbank und
SCPI bleiben erhalten. Die Web-UI ist wegen Speicherknappheit aus
(`kWebUiEnabled=false`, GET / liefert 404). Aus 3d sind HTTPS-AAC und
die gezielte WLAN-Unterbrechung am Radio noch offen. Einzelheiten
zum bisherigen Hardwarestand stehen in [STATUS.md](STATUS.md).

## Was 4a leistet

Die [neuen Befehle](docs/SCPI_COMMANDS.md#radio-browser) suchen auf
Anfrage in Radio Browser. Im Leerlauf mit `RADIO:SEARCH? "MDR"`
beginnen, mit `RADIO:INFO? 1` Details lesen. Ergebnisse bleiben
flüchtig und getrennt von StationStore. Das Menü kam mit 4b hinzu.

In `firmware/include/Config.h` legt `kRadioBrowser` vier Werte fest.
Standard sind 10 Treffer (1–10), Offset 0, 4.500 ms für den
Verbindungsaufbau und 6.000 ms für das Lesen je Server. Der TLS-Handshake
rundet auf volle Sekunden auf. DNS, Zeitsynchronisation und ein zweiter
Versuch kommen gegebenenfalls hinzu. Keine garantierte Gesamtzeit.
Die Hostnamen fi1 und de1 werden per DNS aufgelöst. Start zufällig,
bei Fehler Wechsel zum jeweils anderen Server. Siehe D-055 und D-056.

## Historischer Prüfstand 4a

- **Kompiliert, bestätigt:** NodeMCU-32S ohne PSRAM, Arduino CLI Exit 0.
  Flash 1.281.923 von 1.310.720 B (97 %), 28.797 B Reserve.
  Globale Variablen 103.372 B (31 %), siehe [Speicherbericht](docs/MEMORY_USAGE.md).
- **Software, bestätigt:** 1.325 C++-Prüfungen ohne Fehler, 25/25
  Python-Tests. Acht öffentliche HTTPS-Abfragen am PC und acht
  erfolgreiche HTTP-Replays durch den C++-Parser, je zehn Treffer.
- **Gerät, bestätigt:** ESP32 geflasht und Hash geprüft. Nach PSA −141
  in Vorläufen gelangen mit D-057/D-058 alle zehn Befehle, HTTP-MP3,
  zwei HTTPS-Starts und ein Redirect auf HTTPS. SlimProto-Trennungen
  im finalen Kurztest 0, Heap-Minimum 57.540 B. Bei laufender Wiedergabe
  sind neue Suchen gesperrt. INFO funktioniert aus dem Cache.
- **Offen:** Langzeitbetrieb, Hörbestätigung, Stack-Minimum und Ausweichserver
  auf echter Hardware. Die synchrone Suche kann Keepalives verzögern.

## Reproduktion und nächster Schritt

Vorhandene Werkzeuge unter Windows sind Python 3.13, g++ aus der lokalen
Lyrion-Installation und Arduino CLI mit ESP32-Core 4.0.0. Keine neue
Abhängigkeit. Aus dem Projektverzeichnis in PowerShell ausführen:

```powershell
python tests/run_tests.py
& ./firmware/test/run_host_tests.ps1
& ./firmware/tools/compile_arduino_cli.ps1
```

Der letzte Befehl erzeugt nur einen Build. Das Skript nutzt die lokale,
ignorierte `firmware/include/Secrets.h`, ersatzweise die Vorlage.
Die API-Tests sind in [TEST_REPORT §13](docs/TEST_REPORT.md) beschrieben.

**Empfehlung:** Den finalen Stand in einem separaten HTTPS-Dauerlauf
mit anschließender Suche und erneutem Senderwechsel absichern.

**GitHub-Ausgabe** · 18.12.2026 · Bereinigter Stand 4b ohne lokale
Git-Historie, ohne Lizenz, alle Rechte vorbehalten (D-006).
