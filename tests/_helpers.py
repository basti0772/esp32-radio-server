"""Gemeinsame Helfer für die Tests."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))

FIXTURES = ROOT / "tests" / "fixtures" / "synthetic"
PCAP = FIXTURES / "synthetic_radio_session.pcap"
PCAPNG = FIXTURES / "synthetic_radio_session.pcapng"
META = FIXTURES / "synthetic_radio_session.json"
GENERATED = ROOT / "tests" / "_generated"
