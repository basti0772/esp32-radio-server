# tests/

Automatisierte Tests. Ab Etappe 3 werden hier Unit-Tests für
Paketkodierung und Protokollabläufe abgelegt.

Geplant:

- `test_discovery.py` – TLV-Kodierung, Antwortpakete
- `test_slimproto.py` – Framing, HELO-Parsing, strm-Aufbau
- `test_jsonrpc.py` – Menüantworten
- `fixtures/` – Rohpakete als Hex-Dumps (keine echten MACs/IPs)

In Etappe 1 existieren noch keine Tests; die Nichtausführbarkeit ist in
`docs/TESTPLAN.md` dokumentiert.
