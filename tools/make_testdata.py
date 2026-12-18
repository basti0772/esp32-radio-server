#!/usr/bin/env python3
"""Erzeugt synthetische pcap-/pcapng-Testdaten (klar gekennzeichnet)."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

from radio_tools.synthetic import write_scenario  # noqa: E402

PROJECT_ROOT = Path(__file__).resolve().parents[1]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Synthetische Testdaten für die PCAP-Auswertung erzeugen."
    )
    parser.add_argument(
        "--outdir",
        default=str(PROJECT_ROOT / "tests" / "fixtures" / "synthetic"),
        help="Zielverzeichnis (Standard: tests/fixtures/synthetic)",
    )
    parser.add_argument(
        "--force", action="store_true", help="vorhandene Dateien überschreiben"
    )
    parser.add_argument("--json", action="store_true", help="Pfade als JSON ausgeben")
    args = parser.parse_args(argv)

    try:
        paths = write_scenario(Path(args.outdir), force=args.force)
    except FileExistsError as exc:
        print(f"Fehler: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps({key: str(value) for key, value in paths.items()}, indent=2))
    else:
        print("Synthetische Testdaten erzeugt:")
        for key, value in paths.items():
            print(f"  {key:<7} {value}")
        print(
            "Hinweis: Alle Adressen liegen in Dokumentationsnetzen; "
            "keine echten Gerätedaten."
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
