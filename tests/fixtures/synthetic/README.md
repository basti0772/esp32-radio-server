# Synthetische Testdaten

Diese Dateien wurden mit `tools/make_testdata.py` erzeugt. Sie enthalten
**keinen** echten Netzwerkverkehr.

- Alle IP-Adressen liegen in den Dokumentationsnetzen nach RFC 5737:
  192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24.
- Alle MAC-Adressen sind lokal verwaltet (`02:...`).
- Szenario: DHCP DORA, DNS (inkl. NXDOMAIN), HTTP 200/404, TLS-ClientHello
  mit SNI, abgelehnter und nicht beantworteter TCP-Verbindungsversuch,
  UDP-Discovery.
- `synthetic_radio_session.json` markiert die Daten als synthetisch und
  beschreibt das Szenario.

**Nicht als Beleg für das Verhalten eines echten Radios verwenden.**
