#!/usr/bin/env python3
"""Prüft die Entwicklungsumgebung (nur lesend)."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

from radio_tools.envcheck import main  # noqa: E402

if __name__ == "__main__":
    raise SystemExit(main())
