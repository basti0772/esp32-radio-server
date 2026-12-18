#!/usr/bin/env python3
"""Startet/stoppt gezielte Netzwerkaufnahmen (dumpcap oder tshark)."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

from radio_tools.capture import (  # noqa: E402
    CAPTURE_DIR,
    CaptureError,
    find_tool,
    npcap_installed,
    start_capture,
    status_capture,
    stop_capture,
)


def _print_state(state: dict) -> None:
    print(f"Aufnahme: {state.get('out')}")
    print(f"Werkzeug: {state.get('tool')}  PID: {state.get('pid')}")
    print(f"Adapter:  {state.get('adapter_index')} ({state.get('adapter_name')})")
    if state.get("filter"):
        print(f"Filter:   {state['filter']}")
    if state.get("duration"):
        print(f"Dauer:    {state['duration']} s")
    print(f"Log:      {state.get('log')}")
    if state.get("file_size") is not None:
        print(f"Datei:    {state['file_size']} Byte")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Netzwerkaufnahme für das Radio-Projekt steuern."
    )
    subparsers = parser.add_subparsers(dest="command", required=True)

    check = subparsers.add_parser("check", help="Werkzeuge und Npcap prüfen")
    check.add_argument("--json", action="store_true")

    start = subparsers.add_parser("start", help="Aufnahme starten")
    start.add_argument("--adapter-index", type=int, required=True)
    start.add_argument("--out", help="Zieldatei (muss in captures/ liegen)")
    start.add_argument(
        "--filter",
        help="BPF-Filter, z. B. 'host 198.51.100.50 and (port 3483 or port 9000)'",
    )
    start.add_argument("--duration", type=int, help="Automatisch nach N Sekunden stoppen")
    start.add_argument("--tool", choices=["dumpcap", "tshark"], default="dumpcap")
    start.add_argument("--dry-run", action="store_true", help="nur Befehl anzeigen")
    start.add_argument("--force", action="store_true", help="vorhandene Datei ersetzen")
    start.add_argument("--json", action="store_true")

    stop = subparsers.add_parser("stop", help="Aufnahme beenden")
    stop.add_argument("--force", action="store_true", help="Prozess notfalls hart beenden")
    stop.add_argument("--json", action="store_true")

    status = subparsers.add_parser("status", help="Status der Aufnahme")
    status.add_argument("--json", action="store_true")

    args = parser.parse_args(argv)

    try:
        if args.command == "check":
            info = {
                "dumpcap": find_tool("dumpcap"),
                "tshark": find_tool("tshark"),
                "npcap": npcap_installed(),
                "capture_dir": str(CAPTURE_DIR),
            }
            if args.json:
                print(json.dumps(info, indent=2, ensure_ascii=False))
            else:
                print(f"dumpcap: {info['dumpcap'] or 'FEHLT'}")
                print(f"tshark:  {info['tshark'] or 'FEHLT'}")
                print(f"Npcap:   {'OK' if info['npcap'] else 'FEHLT – Aufnahme nicht möglich'}")
                print(f"Ziel:    {info['capture_dir']}")
            return 0 if info["dumpcap"] and info["npcap"] else 2

        if args.command == "start":
            out = Path(args.out) if args.out else None
            state = start_capture(
                adapter_index=args.adapter_index,
                out=out,
                bpf_filter=args.filter,
                duration=args.duration,
                tool=args.tool,
                dry_run=args.dry_run,
                force=args.force,
            )
            if args.json:
                print(json.dumps(state, indent=2, ensure_ascii=False))
            elif args.dry_run:
                print("Geplanter Befehl:")
                print(" ".join(state["command"]))
            else:
                print("Aufnahme gestartet.")
                _print_state(state)
            return 0

        if args.command == "stop":
            result = stop_capture(force=args.force)
            if args.json:
                print(json.dumps(result, indent=2, ensure_ascii=False))
            else:
                print("Aufnahme beendet.")
                _print_state(result)
            return 0

        if args.command == "status":
            state = status_capture()
            if state is None:
                if args.json:
                    print(json.dumps({"active": False}, indent=2))
                else:
                    print("Keine Aufnahme vermerkt.")
                return 0
            if args.json:
                print(json.dumps(state, indent=2, ensure_ascii=False))
            else:
                print("Aufnahme läuft." if state.get("alive") else "Aufnahme ist beendet.")
                _print_state(state)
            return 0
    except CaptureError as exc:
        print(f"Fehler: {exc}", file=sys.stderr)
        return 2
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
