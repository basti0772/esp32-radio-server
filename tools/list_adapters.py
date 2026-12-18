#!/usr/bin/env python3
"""Listet Netzwerkadapter und wählt gezielt einen aus (nur lesend)."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

from radio_tools.adapters import (  # noqa: E402
    AdapterError,
    format_table,
    list_adapters,
    select_adapter,
    wait_for_adapter,
)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Netzwerkadapter auflisten (Ethernet/WLAN) – ohne Änderungen."
    )
    parser.add_argument("--json", action="store_true", help="JSON ausgeben")
    parser.add_argument(
        "--kind",
        choices=["any", "ethernet", "wifi", "bluetooth", "other"],
        default="any",
        help="nur Adapter dieses Typs",
    )
    parser.add_argument("--up", action="store_true", help="nur Adapter mit Status Up")
    parser.add_argument(
        "--wait",
        type=float,
        metavar="SEKUNDEN",
        help="warten, bis ein Adapter des Typs Up ist (Standardtyp: ethernet)",
    )
    parser.add_argument(
        "--index-only",
        action="store_true",
        help="nur den ifIndex des ausgewählten Adapters ausgeben",
    )
    parser.add_argument(
        "--select", action="store_true", help="ausgewählten Adapter als JSON ausgeben"
    )
    args = parser.parse_args(argv)

    try:
        if args.wait is not None:
            kind = "ethernet" if args.kind == "any" else args.kind
            adapter = wait_for_adapter(kind=kind, timeout=args.wait)
            if adapter is None:
                print(
                    f"Kein Adapter vom Typ '{kind}' innerhalb von {args.wait:g} s Up.",
                    file=sys.stderr,
                )
                return 3
            if args.index_only:
                print(adapter["index"])
            elif args.json or args.select:
                print(json.dumps(adapter, indent=2, ensure_ascii=False))
            else:
                print(format_table([adapter]))
            return 0

        adapters = list_adapters()
        if args.kind != "any":
            adapters = [item for item in adapters if item["kind"] == args.kind]
        if args.up:
            adapters = [item for item in adapters if item["is_up"]]

        if args.index_only or args.select:
            if not adapters:
                print("Kein passender Adapter gefunden.", file=sys.stderr)
                return 3
            adapter = adapters[0]
            if args.index_only:
                print(adapter["index"])
            else:
                print(json.dumps(adapter, indent=2, ensure_ascii=False))
            return 0

        if args.json:
            print(json.dumps(adapters, indent=2, ensure_ascii=False))
        else:
            print(format_table(adapters))
        return 0
    except AdapterError as exc:
        print(f"Fehler: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
