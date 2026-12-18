"""Netzwerkadapter unter Windows auflisten und auswählen (nur lesend).

Die Abfrage erfolgt über PowerShell-Cmdlets (``Get-NetAdapter``,
``Get-NetIPAddress``, ``Get-NetRoute``). Es werden keine Einstellungen
verändert und keine Pakete gesendet.
"""

from __future__ import annotations

import json
import subprocess
import time
from typing import Any

POWERSHELL = "powershell"


class AdapterError(Exception):
    """PowerShell-Abfrage fehlgeschlagen oder kein Adapter gefunden."""


def _run_powershell(script: str, timeout: int = 30) -> str:
    command = [
        POWERSHELL,
        "-NoProfile",
        "-NonInteractive",
        "-ExecutionPolicy",
        "Bypass",
        "-Command",
        "[Console]::OutputEncoding=[System.Text.UTF8Encoding]::new(); " + script,
    ]
    try:
        completed = subprocess.run(
            command,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )
    except FileNotFoundError as exc:
        raise AdapterError("PowerShell wurde nicht gefunden.") from exc
    except subprocess.TimeoutExpired as exc:
        raise AdapterError("PowerShell-Abfrage hat das Zeitlimit überschritten.") from exc

    if completed.returncode != 0:
        raise AdapterError(
            "PowerShell-Fehler: "
            + (completed.stderr.strip() or completed.stdout.strip() or "unbekannt")
        )
    return completed.stdout.strip().lstrip("\ufeff")


def _ps_json(script: str) -> Any:
    output = _run_powershell(script)
    if not output:
        return []
    try:
        return json.loads(output)
    except json.JSONDecodeError as exc:
        raise AdapterError(f"PowerShell lieferte kein gültiges JSON: {exc}") from exc


def _classify(adapter: dict) -> str:
    description = " ".join(
        str(adapter.get(key, ""))
        for key in ("Name", "InterfaceDescription", "MediaType", "PhysicalMediaType")
    ).lower()
    if any(
        token in description
        for token in ("wi-fi", "wifi", "wireless", "wlan", "802.11")
    ):
        return "wifi"
    if "bluetooth" in description:
        return "bluetooth"
    if "802.3" in description or "ethernet" in description:
        return "ethernet"
    return "other"


def list_adapters() -> list[dict]:
    """Liefert Adapter inklusive IPv4-Adresse und Standard-Gateway."""
    adapters_raw = _ps_json(
        "@(Get-NetAdapter | Select-Object ifIndex,Name,InterfaceDescription,"
        "Status,LinkSpeed,MacAddress,MediaType,PhysicalMediaType,InterfaceGuid) "
        "| ConvertTo-Json -Compress"
    )
    if isinstance(adapters_raw, dict):
        adapters_raw = [adapters_raw]
    if not isinstance(adapters_raw, list):
        adapters_raw = []

    addresses_raw = _ps_json(
        "@(Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue "
        "| Select-Object InterfaceIndex,IPAddress,PrefixLength) "
        "| ConvertTo-Json -Compress"
    )
    if isinstance(addresses_raw, dict):
        addresses_raw = [addresses_raw]
    if not isinstance(addresses_raw, list):
        addresses_raw = []

    routes_raw = _ps_json(
        "@(Get-NetRoute -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue "
        "| Select-Object InterfaceIndex,NextHop) | ConvertTo-Json -Compress"
    )
    if isinstance(routes_raw, dict):
        routes_raw = [routes_raw]
    if not isinstance(routes_raw, list):
        routes_raw = []

    addresses: dict[int, list[str]] = {}
    prefixes: dict[int, list[int]] = {}
    for item in addresses_raw:
        try:
            index = int(item.get("InterfaceIndex"))
        except (TypeError, ValueError):
            continue
        addresses.setdefault(index, []).append(str(item.get("IPAddress", "")))
        try:
            prefixes.setdefault(index, []).append(int(item.get("PrefixLength")))
        except (TypeError, ValueError):
            pass

    gateways: dict[int, str] = {}
    for item in routes_raw:
        try:
            index = int(item.get("InterfaceIndex"))
        except (TypeError, ValueError):
            continue
        gateways.setdefault(index, str(item.get("NextHop", "")))

    result: list[dict] = []
    for adapter in adapters_raw:
        try:
            index = int(adapter.get("ifIndex"))
        except (TypeError, ValueError):
            continue
        status = str(adapter.get("Status", ""))
        result.append(
            {
                "index": index,
                "name": str(adapter.get("Name", "")),
                "description": str(adapter.get("InterfaceDescription", "")),
                "status": status,
                "link_speed": str(adapter.get("LinkSpeed", "")),
                "mac": str(adapter.get("MacAddress", "")),
                "media_type": str(adapter.get("MediaType", "")),
                "physical_media_type": str(adapter.get("PhysicalMediaType", "")),
                "guid": str(adapter.get("InterfaceGuid", "")),
                "ipv4": addresses.get(index, []),
                "prefix_lengths": prefixes.get(index, []),
                "gateway": gateways.get(index),
                "kind": _classify(adapter),
                "is_up": status.lower() == "up",
            }
        )
    result.sort(key=lambda item: item["index"])
    return result


def select_adapter(
    index: int | None = None,
    kind: str | None = None,
    require_up: bool = False,
) -> dict:
    adapters = list_adapters()
    candidates = adapters
    if index is not None:
        candidates = [item for item in candidates if item["index"] == index]
    if kind and kind != "any":
        candidates = [item for item in candidates if item["kind"] == kind]
    if require_up:
        candidates = [item for item in candidates if item["is_up"]]
    if not candidates:
        criteria = []
        if index is not None:
            criteria.append(f"Index {index}")
        if kind:
            criteria.append(f"Typ {kind}")
        if require_up:
            criteria.append("Status Up")
        raise AdapterError(
            "Kein passender Netzwerkadapter gefunden"
            + (f" ({', '.join(criteria)})" if criteria else "")
            + "."
        )
    return candidates[0]


def wait_for_adapter(
    kind: str = "ethernet", timeout: float = 60.0, interval: float = 1.0
) -> dict | None:
    """Wartet lesend, bis ein Adapter des Typs ``Up`` ist."""
    deadline = time.monotonic() + max(timeout, 0)
    while True:
        try:
            return select_adapter(kind=kind, require_up=True)
        except AdapterError:
            if time.monotonic() >= deadline:
                return None
            time.sleep(interval)


def format_table(adapters: list[dict]) -> str:
    if not adapters:
        return "Keine Netzwerkadapter gefunden."
    header = (
        f"{'Idx':>4}  {'Typ':<10} {'Status':<14} {'IPv4':<18} "
        f"{'Name':<24} Beschreibung"
    )
    lines = [header, "-" * len(header)]
    for item in adapters:
        ipv4 = ",".join(item["ipv4"]) if item["ipv4"] else "-"
        lines.append(
            f"{item['index']:>4}  {item['kind']:<10} {item['status']:<14} "
            f"{ipv4:<18} {item['name'][:24]:<24} {item['description']}"
        )
    return "\n".join(lines)
