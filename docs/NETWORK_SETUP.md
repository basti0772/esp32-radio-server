# NETWORK_SETUP – Testumgebung ohne Hardware

**Stand:** 2026-12-09 · **Etappe:** 2a
**Status:** Dokumentation und Planung. Es wurden **keine** Netzwerkeinstellungen
geändert.

---

## 1. Zieltopologie

```
                Internet
                   │
             WLAN (privat)
                   │
        ┌──────────┴──────────┐
        │  Entwicklungs-PC     │
        │  Windows 11          │
        │  WLAN: 192.0.2.170 │
        │  Ethernet: 198.51.100.1 (geplant)
        └──────────┬──────────┘
                   │ Ethernet-Kabel (direkt)
                   │
        ┌──────────┴──────────┐
        │  Squeezebox / UE     │
        │  Smart Radio         │
        │  DHCP: 198.51.100.x │
        └──────────────────────┘
```

Der PC bleibt über WLAN mit dem Internet verbunden. Das Radio hängt an einem
separaten Ethernet-Adapter (oder einem USB-Ethernet-Adapter). Der PC stellt für
diesen Link DHCP, DNS-Weiterleitung und NAT bereit. Der gesamte Verkehr des
Radios läuft dann über den PC und kann dort aufgezeichnet werden.

**Wichtig:** Das Radio bleibt unverändert. Es bekommt per DHCP eine Adresse;
es werden keine statischen Einstellungen am Radio vorgenommen und keine
Firmware angefasst.

---

## 2. Adressplan (Vorschlag)

| Komponente | Adresse | Vergabe |
|------------|---------|---------|
| WLAN / Internet | 192.0.2.0/24 | vorhandener Router |
| PC WLAN | 192.0.2.170 | DHCP des Routers |
| PC Ethernet | 198.51.100.1/24 | ICS (typischer Standard) |
| Radio | 198.51.100.2–254 | DHCP über ICS |
| DNS für das Radio | 198.51.100.1 | ICS-DNS-Proxy |
| Gateway für das Radio | 198.51.100.1 | ICS |

Der Bereich 198.51.100.0/24 ist der übliche ICS-Standard. Nach dem Aktivieren
muss er mit `Get-NetIPAddress` überprüft werden; er kann je nach
Windows-Konfiguration abweichen.

---

## 3. Varianten im Vergleich

| Variante | DHCP | DNS | NAT | Admin nötig | Aufwand | Bewertung |
|----------|------|-----|-----|-------------|---------|-----------|
| **A: Windows ICS** | ja | ja (Proxy) | ja | ja | niedrig | **Empfohlen** für den ersten Test |
| B: Statische IP + WinNAT | nein | nein | ja | ja | hoch | Nur mit separatem DHCP/DNS sinnvoll |
| C: Netzwerkbrücke WLAN↔Ethernet | vom Router | vom Router | nein | ja | mittel | Nicht empfohlen, bricht oft WLAN |
| D: Mobiler Hotspot | ja | ja | ja | nein/ja | niedrig | Teilt WLAN über WLAN, nicht über Ethernet |
| E: USB-Ethernet + ICS | ja | ja | ja | ja | niedrig | Wie A, besser isolierbar |
| F: Linux-/Raspberry-Pi-Router | ja | ja | ja | – | hoch | Maximale Kontrolle, außerhalb Windows |

### Variante A – Windows Internet Connection Sharing (ICS)

**Funktionsweise:** Die WLAN-Verbindung wird mit dem Ethernet-Adapter
„geteilt“. Windows richtet auf dem Ethernet-Adapter eine feste Adresse
(typisch 198.51.100.1), einen DHCP-Server, einen DNS-Proxy und NAT ein.

**Vorteile**

- Wenige Klicks, kein zusätzliches Programm.
- Das Radio bekommt automatisch Adresse, Gateway und DNS.
- Der Verkehr ist auf dem Ethernet-Adapter sichtbar.

**Nachteile**

- Benötigt Administratorrechte und ändert die Adapterkonfiguration.
- ICS vergibt keine dauerhaften Reservierungen.
- Bei Problemen muss die Freigabe vollständig zurückgenommen werden.
- Der DNS-Proxy kann Fehler verschleiern; für die Analyse ist der
  DNS-Verkehr zum Proxy sichtbar, nicht die Antwort des externen Resolvers.

**Einrichtung (erst nach Freigabe, nicht in Etappe 2a):**

1. Ethernet-Adapter mit dem Radio verbinden; Link prüfen.
2. `ncpa.cpl` öffnen (oder Einstellungen → Netzwerk → Erweiterte
   Netzwerkadaptereinstellungen).
3. Eigenschaften des **WLAN**-Adapters → Reiter **Freigabe**.
4. „Anderen Benutzern im Netzwerk gestatten, die Internetverbindung dieses
   Computers zu verwenden“ aktivieren.
5. Als Ziel den **Ethernet**-Adapter auswählen.
6. Übernehmen; Windows setzt die Adresse des Ethernet-Adapters.
7. Prüfen: `Get-NetIPAddress -InterfaceAlias Ethernet` zeigt 198.51.100.1/24.
8. Radio einschalten; es sollte per DHCP eine Adresse aus 198.51.100.0/24
   erhalten.

**Nicht Bestandteil dieser Etappe:** Diese Schritte wurden nicht ausgeführt.

### Variante B – Statische IP + WinNAT

Manuell 203.0.113.1/24 auf Ethernet setzen, IP-Weiterleitung aktivieren und
`New-NetNat` einrichten. Windows bringt dabei **keinen** DHCP- und DNS-Server
mit. Das Radio müsste statisch konfiguriert werden (unzulässig) oder es braucht
einen zusätzlichen DHCP/DNS-Dienst (z. B. in einer VM). Aufwand und
Fehleranfälligkeit sind deutlich höher; nur als Ausweichweg dokumentiert.

### Variante C – Netzwerkbrücke

WLAN und Ethernet werden gebrückt. Das Radio hängt dann direkt im Heimnetz.
In der Praxis brechen viele WLAN-Treiber beim Bridging die Verbindung ab, und
die Aufzeichnung wird unübersichtlich. **Nicht empfohlen.**

### Variante D – Mobiler Hotspot

Windows kann Internet über WLAN teilen, aber nicht über Ethernet. Für ein
kabelgebundenes Radio ungeeignet.

### Variante E – USB-Ethernet-Adapter

Gleiche Funktionsweise wie A, aber mit einem dedizierten Adapter. Vorteil: Der
integrierte Ethernet-Port bleibt frei, und die Zuordnung „dieser Adapter gehört
zum Radio“ ist eindeutig. Empfehlenswert, falls ein USB-Adapter vorhanden ist.

### Variante F – Linux-/Raspberry-Pi-Router

Ein separater Linux-Rechner übernimmt DHCP (dnsmasq), DNS und NAT; dort kann
mit `tcpdump` aufgezeichnet werden. Technisch am saubersten, aber ein
zusätzliches Gerät und mehr Konfiguration. Für Etappe 2b nicht nötig.

---

## 4. Aufzeichnungspunkt und Sichtbarkeit

Bei ICS wird auf dem **Ethernet-Adapter** aufgezeichnet:

- Der Radio-Verkehr erscheint mit der Radio-IP (198.51.100.x) als Quelle.
- Antworten erscheinen mit Ziel 198.51.100.x.
- DNS-Anfragen gehen an 198.51.100.1 (ICS-DNS-Proxy).
- Der NAT-Verkehr zum Internet ist ebenfalls sichtbar, aber ohne
  Entschlüsselung nur als TLS-Metadaten.

**Nicht** auf dem WLAN-Adapter aufzeichnen, wenn das Radio über Ethernet
läuft: Dort sieht man nur die NAT-Adresse des PCs, nicht das Radio.

**Sichtbar:**

- DHCP (Ports 67/68), DNS (53), TCP/UDP inklusive Ports und Flags.
- HTTP im Klartext (Port 80/9000), inklusive Host und Pfad.
- TLS: ClientHello mit SNI, Versionen, ALPN, Zertifikats-/Alert-Metadaten.
- SlimProto auf TCP/UDP 3483 (Rohdaten, soweit nicht TLS).

**Nicht sichtbar:**

- Entschlüsselte HTTPS-Inhalte.
- Verkehr, der nicht über den PC läuft (z. B. wenn das Radio weiterhin
  WLAN nutzt).
- Pakete, die vor dem Start der Aufzeichnung gesendet wurden.

---

## 5. Firewall und Dienste

Für Etappe 2b sind **keine** eingehenden Dienste nötig: Das Radio initiiert
Discovery, SlimProto und HTTP selbst. Für den späteren eigenen Server werden
eingehende Regeln für TCP/UDP 3483 und TCP 9000 benötigt – **erst dann** und
nur mit Freigabe.

Die ICS-Firewall kann eingehenden Verkehr blockieren. Das betrifft in Etappe 2b
nur den Fall, dass der PC einen Dienst anbietet. Für die reine Beobachtung
ist keine Regeländerung erforderlich.

---

## 6. Prüfbefehle (nur lesend)

```powershell
# Adapter und Status
& $py tools\list_adapters.py --kind ethernet
& $py tools\list_adapters.py --kind ethernet --up --wait 30

# Adressen und Routen
Get-NetIPAddress -AddressFamily IPv4 |
  Select-Object InterfaceAlias,IPAddress,PrefixLength
Get-NetRoute -DestinationPrefix 0.0.0.0/0 |
  Select-Object InterfaceAlias,NextHop

# Nachbarschaftstabelle (kein Scan, nur lokaler Cache)
Get-NetNeighbor -InterfaceAlias Ethernet -AddressFamily IPv4
```

`Get-NetNeighbor` liest nur den lokalen ARP-Cache. Es werden keine Pakete an
fremde Geräte gesendet.

---

## 7. Rückbau

1. Aufzeichnung beenden (`python tools\capture.py stop`).
2. ICS-Freigabe im WLAN-Adapter deaktivieren.
3. Ethernet-Adapter wieder auf „DHCP beziehen“ stellen, falls er manuell
   geändert wurde.
4. Prüfen, dass die WLAN-Verbindung weiterhin funktioniert.
5. Radio vom Kabel trennen; keine Einstellungen am Radio ändern.

---

## 8. Risiken und Gegenmaßnahmen

| Risiko | Auswirkung | Gegenmaßnahme |
|--------|-----------|---------------|
| ICS ändert die Ethernet-IP | bestehende Regeln/Skripte brechen | Adresse notieren, Rückbau dokumentieren |
| WLAN-Treiber verträgt ICS nicht | Internet weg | ICS deaktivieren, alternative Variante E/F |
| Firewall blockiert Antworten | Radio wirkt offline | erst beobachten, keine blinden Regeländerungen |
| Radio verbindet sich mit mysqueezebox.com | keine LMS-/Server-Daten | im Radio-Menü lokalen Server wählen (ohne Reset) |
| Falscher Adapter aufgezeichnet | leere Datei | `list_adapters.py` und `capture.py check` nutzen |
| DHCP liefert keine Adresse | Radio bleibt offline | Linkstatus, ICS-Dienst und Ereignisanzeige prüfen |

---

## 9. Was in Etappe 2a bewusst nicht gemacht wurde

- Keine Aktivierung von ICS.
- Keine statische IP, kein NAT, keine Firewallregel.
- Keine Änderung an Adaptern, Routing oder VPN.
- Kein Anschluss des Radios.
- Keine Netzwerk-Scans.

Die tatsächliche Einrichtung erfolgt in Etappe 2b nach ausdrücklicher Freigabe
und anhand von `docs/FIRST_HARDWARE_CONNECTION.md`.
