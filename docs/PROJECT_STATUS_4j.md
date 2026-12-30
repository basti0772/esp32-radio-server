# Projektstatus – ESP32 Radio Server

Stand 19.12.2026 · Etappe 4j · 0.13.0 · D-069

Senderdetails implementiert und geflasht. Gerät meldet PLAYING.
Sichtprüfung inklusive Bilddienst offen, siehe TEST_REPORT §25.

## Freie Sendersuche

„Internetradio → Radio Browser → Sender suchen“ implementiert und
zusammen mit 4h geflasht. *Bestätigt* durch einen vom PC nachgebildeten
Menürequest am ESP32 mit Live-Suche und anschließender Wiederaufnahme
des bisherigen Streams. 661.345 Byte Programmreserve. Siehe TEST_REPORT §24.

## Favoriten am Radio

Kontextmenü für lokale und Online-Sender implementiert, Build und
Hosttests bestanden. Als Nächstes am Gerät Texteingabe und Mehr-Taste
prüfen sowie eine Favoritenänderung über einen Neustart testen.
Die bisherige Liste wurde unverändert geladen.

## Flash-Aufteilung

*Bestätigt* · 4 MiB, min_spiffs, 665.993 Byte frei pro App-Slot nach
Arduino-Build. ESP32 geflasht, Tabelle zurückgelesen, WLAN und Listen
geprüft, kurze AUTO- und Proxy-Wiedergabe (TEST_REPORT §22).
4g auf Wunsch vorgezogen. Zurückgestellt bleibt 4f
mit Tastentest und Anzeigeprüfung. Kein laufender Dauertest.

## Stationstasten 1–6

Lange drücken zum Speichern, kurz drücken zum Abspielen. Die Belegung
erfolgt am Radio und wird separat von der Favoritenliste auf dem ESP32
gespeichert. Build, Hosttests, Flash und Wiederverbindung bestätigt.
Als Nächstes Speichern und Abruf am Radio prüfen, auch nach Neustart.
Die physische Bedienprobe ist offen (TEST_REPORT §21).

## WLAN über die Konsole

[NET:WIFI](SCPI_COMMANDS.md#wlan) setzt ein Profil. *Bestätigt*
mit dem bisherigen Netz über zwei ESP32-Neustarts (TEST_REPORT §20).
Für den Betrieb ohne PC reicht eine geeignete USB-Stromversorgung.
ESP32 und Radio benötigen ein gemeinsames erreichbares Netzwerk mit
Internetzugang, das unabhängig vom PC bereitsteht. Direkter Test mit
Netzteil offen. Die Web-UI ist aus.

Anzeigefix für alte Sendernamen enthalten. Statusübertragung am
ESP32 bestätigt (TEST_REPORT §19 und §20).

## 50 Sender pro Liste

Unter **Internetradio → Radio Browser** bis zu 50 Treffer pro Seite.
Für weitere API-Abrufe zuerst pausieren. Die Liste wird blockweise
geladen und dann angezeigt. Serielle Befehle arbeiten wie bisher
mit Zehnerblöcken. WLAN-Konfiguration und Favoriten bleiben unverändert.

*Bestätigt* · Kompiliert und geflasht, 1.446 C++-Prüfungen und 25
Python-Tests bestanden. Der ESP32 hat über simulierte CometD-Anfragen
50 Treffer über fi1 geladen und Treffer 43 abgespielt (TEST_REPORT §18).
Der Nutzer bestätigte die Anzeige aller 50 Treffer am Radio.
Offen bleibt der kontrollierte Ausfalltest aus 4b.

## Langzeittest 0.6.2

*Bestätigt* · Kompiliert und geflasht. 1.365 C++-Prüfungen und 25
Python-Tests bestanden. 103 Radio und 1HITS jeweils eine Stunde
mit TX-Zuwachs in allen Zehnsekundenintervallen. Acht erfolgreiche
Radio-Browser-Abrufe über de1. Siehe TEST_REPORT §17.

Die neue Überwachung erkennt anhaltend fehlenden Audiofortschritt
nach 20 s sowie dauerhafte Socketfehler unmittelbar. Bis zu fünf
Wiederanläufe pro manuellem Start. *Offen* ist ein kontrollierter
Hardwaretest der Wiederaufnahme. Beide Läufe blieben störungsfrei
im Rahmen der Messauflösung.

## Langzeittest 0.6.1 · 18.12.2026

*Bestätigt* auf Hardware, siehe TEST_REPORT §16. Sechs Seitenabrufe
über de1 nach mehr als acht Stunden Betriebszeit erfolgreich. Der
HTTPS-Proxy blieb bei 103 Radio in beiden Läufen stehen, obwohl PLAYING
angezeigt wurde. Keine automatische Erholung bis zum manuellen Stopp.
Die begrenzte Wiederherstellung kam mit 0.6.2 hinzu.

## Wartung 0.6.1

*Bestätigt* · PSA −141 auf 0.6.0 reproduziert. 0.6.1 kompiliert und
geflasht, 20.832 Byte weniger statischer RAM. 1.345 C++-Prüfungen,
25 Python-Tests und neun API-Abrufe vom ESP32 erfolgreich, auch nach
HTTPS-Wiedergabe. Details in TEST_REPORT §15.
Zuletzt veröffentlicht wurde der bereinigte Stand 0.9.0, ohne Lizenz (D-006).

## Radio Browser im Menü und Ausgangsstand 0.6.0

Unter **Internetradio → Radio Browser** eine Liste und einen Sender wählen.
Für freie Suchbegriffe seriell suchen und am Radio **Letzte Suche** öffnen.
Alternativ fordert `RADIO:PLAY 1` die Wiedergabe von Treffer 1 an.
Keine automatische Speicherung. [Bedienung](SCPI_COMMANDS.md#radio-browser)
und [Teststand](TEST_REPORT.md#14-radio-browser-4b).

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
([Protokoll](PROTOCOL.md), [Testbericht](TEST_REPORT.md)).
Das Radio bleibt auf der originalen Firmware 7.7.3 r16676.

Die frühere Firmware 3d steuert HTTP-Streams direkt und leitet HTTPS
über einen Einzel-Proxy weiter. Menü, Favoriten, Senderdatenbank und
SCPI bleiben erhalten. Die Web-UI ist wegen Speicherknappheit aus
(`kWebUiEnabled=false`, GET / liefert 404). Aus 3d sind HTTPS-AAC und
die gezielte WLAN-Unterbrechung am Radio noch offen. Einzelheiten
zum bisherigen Hardwarestand stehen in [STATUS.md](../STATUS.md).

## Was 4a leistet

Die [neuen Befehle](SCPI_COMMANDS.md#radio-browser) suchen auf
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
  Globale Variablen 103.372 B (31 %), siehe [Speicherbericht](MEMORY_USAGE.md).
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
Die API-Tests sind in [TEST_REPORT §13](TEST_REPORT.md) beschrieben.

**Empfehlung:** Den finalen Stand in einem separaten HTTPS-Dauerlauf
mit anschließender Suche und erneutem Senderwechsel absichern.

**Veröffentlichung** · Nur bereinigte Änderungen auf die öffentliche
Historie übertragen. Lokale Historie, Mitschnitte, Build-Artefakte,
WLAN-Daten und API-Antworten bleiben lokal. Kein Remote eingerichtet.
