#!/usr/bin/env python3
"""Wertet pcap/pcapng-Dateien aus und erzeugt Markdown-/JSON-Berichte."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

from radio_tools.analyze import (  # noqa: E402
    analysis_json,
    analyze_file,
    render_markdown,
    summary_line,
)
from radio_tools.pcap import CaptureError  # noqa: E402


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="PCAP/PCAPNG auswerten: DHCP, DNS, TCP/UDP, HTTP, TLS-Metadaten."
    )
    parser.add_argument("capture", help="pcap- oder pcapng-Datei")
    parser.add_argument("--md", help="Markdown-Bericht in diese Datei schreiben")
    parser.add_argument("--json-out", help="JSON-Bericht in diese Datei schreiben")
    parser.add_argument("--stdout", action="store_true", help="Markdown auf stdout ausgeben")
    parser.add_argument(
        "--redact",
        action="store_true",
        help="IP-/MAC-Adressen durch Pseudonyme ersetzen",
    )
    parser.add_argument(
        "--max-rows", type=int, default=100, help="maximale Zeilen pro Tabelle"
    )
    parser.add_argument("--quiet", action="store_true", help="keine Zusammenfassung")
    parser.add_argument(
        "--fail-on-anomaly",
        action="store_true",
        help="Exitcode 4, wenn Auffälligkeiten gefunden wurden",
    )
    args = parser.parse_args(argv)

    try:
        analysis = analyze_file(args.capture)
    except (CaptureError, OSError) as exc:
        print(f"Fehler beim Lesen: {exc}", file=sys.stderr)
        return 2

    markdown = render_markdown(
        analysis, max_rows=max(1, args.max_rows), redact=args.redact
    )
    json_text = analysis_json(analysis, redact=args.redact)

    if args.md:
        Path(args.md).write_text(markdown, encoding="utf-8")
    if args.json_out:
        Path(args.json_out).write_text(json_text, encoding="utf-8")
    if args.stdout:
        print(markdown)

    if not args.quiet:
        print(f"Analyse: {analysis['source']}")
        print(summary_line(analysis))
        if analysis["synthetic"]:
            print(
                "Hinweis: SYNTHETISCHE TESTDATEN – kein Nachweis für "
                "reales Geräteverhalten."
            )
        if args.md:
            print(f"Markdown: {args.md}")
        if args.json_out:
            print(f"JSON:     {args.json_out}")
        if analysis["findings"] and not args.stdout:
            print("Auffälligkeiten:")
            for finding in analysis["findings"][:10]:
                print(f"  - {finding}")
            if len(analysis["findings"]) > 10:
                print(f"  … {len(analysis['findings']) - 10} weitere")

    if args.fail_on_anomaly and analysis["findings"]:
        return 4
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
