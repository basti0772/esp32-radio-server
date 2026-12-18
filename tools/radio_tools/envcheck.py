"""Prüfung der Entwicklungsumgebung – ausschließlich lesend."""

from __future__ import annotations

import ctypes
import datetime as _dt
import json
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

from . import __version__
from .adapters import AdapterError, list_adapters

PROJECT_ROOT = Path(__file__).resolve().parents[2]

KNOWN_PATHS = {
    "git": [
        r"C:\Program Files\Git\cmd\git.exe",
        r"C:\Program Files (x86)\Git\cmd\git.exe",
    ],
    "wireshark": [r"C:\Program Files\Wireshark\Wireshark.exe"],
    "tshark": [r"C:\Program Files\Wireshark\tshark.exe"],
    "dumpcap": [r"C:\Program Files\Wireshark\dumpcap.exe"],
}


def _which(name: str) -> str | None:
    found = shutil.which(name)
    if found:
        return found
    for candidate in KNOWN_PATHS.get(name, []):
        if Path(candidate).exists():
            return candidate
    return None


def _run(args: list[str], timeout: int = 15) -> tuple[int, str]:
    try:
        completed = subprocess.run(
            args,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )
    except (FileNotFoundError, subprocess.TimeoutExpired) as exc:
        return 127, str(exc)
    output = (completed.stdout or "").strip()
    if completed.stderr and completed.stderr.strip():
        output = (output + "\n" + completed.stderr.strip()).strip()
    return completed.returncode, output


def _is_admin() -> bool:
    try:
        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except (AttributeError, OSError):
        return False


def _npcap_installed() -> bool:
    candidates = [
        Path(r"C:\Windows\System32\Npcap\wpcap.dll"),
        Path(r"C:\Windows\System32\wpcap.dll"),
        Path(r"C:\Program Files\Npcap"),
    ]
    if any(path.exists() for path in candidates):
        return True
    code, _ = _run(["sc", "query", "npcap"])
    return code == 0


def check_environment(include_adapters: bool = True) -> dict:
    checks: list[dict] = []

    def add(name: str, ok: bool, detail: str, role: str) -> None:
        checks.append(
            {"name": name, "ok": ok, "detail": detail, "role": role}
        )

    add("Python", True, f"{platform.python_version()} ({sys.executable})", "core")

    git_path = _which("git")
    if git_path:
        code, output = _run([git_path, "--version"])
        add("Git", code == 0, output if output else git_path, "core")
    else:
        add("Git", False, "nicht gefunden", "core")

    wireshark = _which("wireshark")
    add(
        "Wireshark (GUI)",
        bool(wireshark),
        wireshark or "nicht gefunden",
        "capture",
    )

    tshark = _which("tshark")
    if tshark:
        code, output = _run([tshark, "-v"])
        first_line = output.splitlines()[0] if output else tshark
        add("TShark", code == 0, first_line, "analysis")
    else:
        add("TShark", False, "nicht gefunden", "analysis")

    dumpcap = _which("dumpcap")
    npcap = _npcap_installed()
    if dumpcap:
        code, output = _run([dumpcap, "-D"])
        if npcap and code == 0:
            detail = f"{dumpcap} – Interfaces verfügbar"
            ok = True
        else:
            detail = (
                f"{dumpcap} – ohne Npcap nicht aufnahmefähig "
                "(wpcap.dll fehlt)"
            )
            ok = False
    else:
        detail = "nicht gefunden"
        ok = False
    add("Dumpcap (Aufnahme)", ok, detail, "capture")
    add(
        "Npcap",
        npcap,
        "installiert" if npcap else "nicht installiert (Aufnahme nicht möglich)",
        "capture",
    )

    code, output = _run(
        [
            "powershell",
            "-NoProfile",
            "-NonInteractive",
            "-Command",
            "$PSVersionTable.PSVersion.ToString()",
        ]
    )
    add(
        "PowerShell",
        code == 0,
        f"{output}" if code == 0 else "nicht gefunden",
        "core",
    )

    add(
        "Administratorrechte",
        _is_admin(),
        "vorhanden" if _is_admin() else "nicht vorhanden (für Aufnahme ggf. nötig)",
        "info",
    )

    result = {
        "tool_version": __version__,
        "generated_at": _dt.datetime.now(_dt.timezone.utc).isoformat(),
        "os": platform.platform(),
        "project_root": str(PROJECT_ROOT),
        "checks": checks,
    }

    if include_adapters:
        try:
            result["adapters"] = list_adapters()
        except AdapterError as exc:
            result["adapters"] = []
            result["adapter_error"] = str(exc)

    return result


def missing_roles(result: dict) -> set[str]:
    """Liefert die Rollen (core/capture/analysis), in denen etwas fehlt."""
    missing = {
        check["role"]
        for check in result.get("checks", [])
        if not check["ok"] and check["role"] in {"core", "capture", "analysis"}
    }
    return missing


def format_report(result: dict) -> str:
    lines = [
        "Entwicklungsumgebung – Logitech Radio MiniServer",
        "=" * 52,
        f"Projekt: {result.get('project_root')}",
        f"System:  {result.get('os')}",
        f"Zeit:    {result.get('generated_at')}",
        "",
    ]
    for check in result.get("checks", []):
        marker = "OK   " if check["ok"] else "FEHLT"
        lines.append(f"[{marker}] {check['name']:<24} {check['detail']}")
    lines.append("")

    adapters = result.get("adapters") or []
    if adapters:
        lines.append("Netzwerkadapter:")
        for item in adapters:
            ipv4 = ",".join(item.get("ipv4", [])) or "-"
            lines.append(
                f"  [{item['index']:>2}] {item['kind']:<10} {item['status']:<14} "
                f"{ipv4:<16} {item['name']} – {item['description']}"
            )
    else:
        lines.append("Netzwerkadapter: keine ermittelt")
    if result.get("adapter_error"):
        lines.append(f"  Fehler: {result['adapter_error']}")

    missing = missing_roles(result)
    lines.append("")
    if missing:
        lines.append("Offene Voraussetzungen: " + ", ".join(sorted(missing)))
    else:
        lines.append("Alle Kern- und Aufnahmevoraussetzungen erfüllt.")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    import argparse

    parser = argparse.ArgumentParser(
        description="Prüft Python, Git, Wireshark, Npcap, TShark, PowerShell "
        "und Netzwerkadapter (nur lesend)."
    )
    parser.add_argument("--json", action="store_true", help="JSON ausgeben")
    parser.add_argument(
        "--no-adapters", action="store_true", help="Adapterabfrage überspringen"
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="Exitcode 2, wenn Capture-Werkzeuge fehlen",
    )
    parser.add_argument("--save", help="Ergebnis als JSON-Datei speichern")
    args = parser.parse_args(argv)

    result = check_environment(include_adapters=not args.no_adapters)
    text = (
        json.dumps(result, indent=2, ensure_ascii=False)
        if args.json
        else format_report(result)
    )
    print(text)
    if args.save:
        Path(args.save).write_text(
            json.dumps(result, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )

    if args.strict and ("capture" in missing_roles(result)):
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
