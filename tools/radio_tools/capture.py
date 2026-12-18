"""Startet und stoppt Netzwerkaufnahmen über dumpcap oder tshark.

Es werden nur Prozesse gestartet/beendet, die dieses Werkzeug selbst angelegt
hat (PID-Datei). Vor dem Beenden wird geprüft, ob die PID noch zum erwarteten
Programm gehört. Ohne Npcap ist keine Aufnahme möglich.
"""

from __future__ import annotations

import datetime as _dt
import json
import os
import shutil
import subprocess
import time
from pathlib import Path

from .adapters import AdapterError, select_adapter

PROJECT_ROOT = Path(__file__).resolve().parents[2]
CAPTURE_DIR = PROJECT_ROOT / "captures"
STATE_FILE = CAPTURE_DIR / ".capture_state.json"
LOG_DIR = CAPTURE_DIR

KNOWN_TOOLS = {
    "dumpcap": r"C:\Program Files\Wireshark\dumpcap.exe",
    "tshark": r"C:\Program Files\Wireshark\tshark.exe",
}


class CaptureError(Exception):
    """Aufnahme konnte nicht gestartet/gestoppt werden."""


def find_tool(name: str) -> str | None:
    found = shutil.which(name)
    if found:
        return found
    candidate = KNOWN_TOOLS.get(name)
    if candidate and Path(candidate).exists():
        return candidate
    return None


def npcap_installed() -> bool:
    candidates = [
        Path(r"C:\Windows\System32\Npcap\wpcap.dll"),
        Path(r"C:\Windows\System32\wpcap.dll"),
        Path(r"C:\Program Files\Npcap"),
    ]
    return any(path.exists() for path in candidates)


def _ensure_inside_captures(path: Path) -> Path:
    resolved = path.resolve()
    try:
        resolved.relative_to(CAPTURE_DIR.resolve())
    except ValueError as exc:
        raise CaptureError(
            f"Ausgabedatei muss innerhalb von {CAPTURE_DIR} liegen: {resolved}"
        ) from exc
    return resolved


def _read_state() -> dict | None:
    if not STATE_FILE.exists():
        return None
    try:
        return json.loads(STATE_FILE.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise CaptureError(f"Zustandsdatei ist unlesbar: {exc}") from exc


def _write_state(state: dict) -> None:
    STATE_FILE.parent.mkdir(parents=True, exist_ok=True)
    STATE_FILE.write_text(
        json.dumps(state, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )


def _process_info(pid: int) -> tuple[str, bool]:
    """Liefert (ImageName, läuft) über tasklist – nur lesend."""
    try:
        completed = subprocess.run(
            ["tasklist", "/FI", f"PID eq {pid}", "/FO", "CSV", "/NH"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=10,
        )
    except (FileNotFoundError, subprocess.TimeoutExpired):
        return "", False
    line = completed.stdout.strip().splitlines()
    if not line or "INFO:" in line[0]:
        return "", False
    first = line[0]
    if not first.startswith('"'):
        return "", False
    parts = first.split('","')
    image = parts[0].strip('"')
    return image, True


def _build_command(
    tool: str,
    executable: str,
    adapter: dict,
    out: Path,
    bpf_filter: str | None,
    duration: int | None,
) -> list[str]:
    # dumpcap/tshark erwarten unter Windows den NPF-Gerätenamen, nicht den
    # Windows-ifIndex. Die GUID stammt aus Get-NetAdapter.
    guid = adapter.get("guid") or ""
    interface = f"\\Device\\NPF_{guid}" if guid else str(adapter["index"])
    command = [executable, "-i", interface, "-w", str(out), "-q"]
    if bpf_filter:
        command += ["-f", bpf_filter]
    if duration and duration > 0:
        command += ["-a", f"duration:{duration}"]
    return command


def start_capture(
    adapter_index: int,
    out: Path | None = None,
    bpf_filter: str | None = None,
    duration: int | None = None,
    tool: str = "dumpcap",
    dry_run: bool = False,
    force: bool = False,
) -> dict:
    if tool not in KNOWN_TOOLS:
        raise CaptureError(f"Unbekanntes Werkzeug: {tool}")
    executable = find_tool(tool)
    if not executable:
        raise CaptureError(f"{tool} wurde nicht gefunden.")
    if tool == "dumpcap" and not npcap_installed():
        raise CaptureError(
            "Npcap ist nicht installiert. Ohne Npcap kann dumpcap keine Pakete "
            "aufnehmen. Installation nur mit ausdrücklicher Freigabe."
        )

    try:
        adapter = select_adapter(index=adapter_index)
    except AdapterError as exc:
        raise CaptureError(str(exc)) from exc
    if not adapter.get("is_up"):
        raise CaptureError(
            f"Adapter {adapter_index} ({adapter.get('name')}) ist nicht Up "
            f"(Status: {adapter.get('status')})."
        )

    CAPTURE_DIR.mkdir(parents=True, exist_ok=True)
    if out is None:
        stamp = _dt.datetime.now().strftime("%Y%m%d_%H%M%S")
        out = CAPTURE_DIR / f"radio_{stamp}.pcapng"
    out = _ensure_inside_captures(Path(out))
    if out.exists() and not force:
        raise CaptureError(f"Datei existiert bereits: {out} (--force verwenden).")
    if out.exists() and force:
        out.unlink()

    existing = _read_state()
    if existing:
        image, alive = _process_info(int(existing.get("pid", 0)))
        if alive and image.lower() in {"dumpcap.exe", "tshark.exe"}:
            raise CaptureError(
                f"Es läuft bereits eine Aufnahme (PID {existing['pid']}, "
                f"{existing.get('out')}). Zuerst 'stop' ausführen."
            )
        STATE_FILE.unlink(missing_ok=True)

    command = _build_command(tool, executable, adapter, out, bpf_filter, duration)
    log_path = out.with_suffix(".log")
    state = {
        "pid": None,
        "tool": tool,
        "command": command,
        "out": str(out),
        "adapter_index": adapter_index,
        "adapter_name": adapter.get("name"),
        "adapter_guid": adapter.get("guid"),
        "filter": bpf_filter,
        "duration": duration,
        "started_at": _dt.datetime.now(_dt.timezone.utc).isoformat(),
        "log": str(log_path),
    }

    if dry_run:
        state["dry_run"] = True
        return state

    creation_flags = 0
    if os.name == "nt":
        creation_flags = getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0) | getattr(
            subprocess, "CREATE_NO_WINDOW", 0
        )
    with log_path.open("ab") as log_handle:
        process = subprocess.Popen(
            command,
            stdout=log_handle,
            stderr=subprocess.STDOUT,
            creationflags=creation_flags,
        )
    state["pid"] = process.pid
    _write_state(state)

    time.sleep(0.8)
    if process.poll() is not None:
        STATE_FILE.unlink(missing_ok=True)
        tail = ""
        if log_path.exists():
            tail = log_path.read_text(encoding="utf-8", errors="replace")[-800:]
        raise CaptureError(
            f"{tool} wurde sofort beendet (Exitcode {process.returncode}).\n{tail}"
        )

    return state


def status_capture() -> dict | None:
    state = _read_state()
    if not state:
        return None
    pid = int(state.get("pid") or 0)
    image, alive = _process_info(pid) if pid else ("", False)
    state["process_image"] = image
    state["alive"] = alive
    out = Path(state.get("out", ""))
    if out.exists():
        state["file_size"] = out.stat().st_size
        state["file_mtime"] = _dt.datetime.fromtimestamp(
            out.stat().st_mtime, _dt.timezone.utc
        ).isoformat()
    else:
        state["file_size"] = 0
    return state


def stop_capture(force: bool = False) -> dict:
    state = _read_state()
    if not state:
        raise CaptureError("Keine laufende Aufnahme vermerkt.")
    pid = int(state.get("pid") or 0)
    if not pid:
        STATE_FILE.unlink(missing_ok=True)
        raise CaptureError("Zustandsdatei enthält keine PID.")

    image, alive = _process_info(pid)
    if not alive:
        STATE_FILE.unlink(missing_ok=True)
        return {**state, "alive": False, "stopped": True, "note": "Prozess war bereits beendet."}
    if image.lower() not in {"dumpcap.exe", "tshark.exe"}:
        raise CaptureError(
            f"PID {pid} gehört zu '{image}', nicht zu dumpcap/tshark. "
            "Aus Sicherheitsgründen wird nicht beendet."
        )

    subprocess.run(
        ["taskkill", "/PID", str(pid), "/T"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=20,
    )
    for _ in range(25):
        _, still_alive = _process_info(pid)
        if not still_alive:
            break
        time.sleep(0.2)
    else:
        if not force:
            raise CaptureError(
                f"Prozess {pid} reagiert nicht. Mit --force beenden."
            )
        subprocess.run(
            ["taskkill", "/PID", str(pid), "/T", "/F"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=20,
        )

    STATE_FILE.unlink(missing_ok=True)
    out = Path(state.get("out", ""))
    size = out.stat().st_size if out.exists() else 0
    return {**state, "alive": False, "stopped": True, "file_size": size}
