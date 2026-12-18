"""Auswertung von pcap/pcapng-Dateien und Erzeugung strukturierter Berichte.

Die Analyse ist bewusst konservativ: Sie zeigt nur, was im Mitschnitt sichtbar
ist, und kennzeichnet Grenzen (keine TCP-Reassemblierung, keine Entschlüsselung,
keine Aussage über nicht mitgeschnittene Pakete).
"""

from __future__ import annotations

import ipaddress
import json
import re
from pathlib import Path
from typing import Any

from . import decode
from .pcap import Packet, capture_format, iter_capture, read_capture

IPV4_RE = re.compile(r"\b(?:\d{1,3}\.){3}\d{1,3}\b")
MAC_RE = re.compile(
    r"\b[0-9a-fA-F]{2}(?::[0-9a-fA-F]{2}){5}\b"
    r"|\b[0-9a-fA-F]{2}(?:-[0-9a-fA-F]{2}){5}\b"
)
IPV6_RE = re.compile(r"\b(?:[0-9A-Fa-f]{1,4}:){3,7}[0-9A-Fa-f]{0,4}\b")


class Redactor:
    """Ersetzt IP- und MAC-Adressen stabil durch Pseudonyme."""

    def __init__(self) -> None:
        self._ip_map: dict[str, str] = {}
        self._mac_map: dict[str, str] = {}
        self._ipv6_map: dict[str, str] = {}

    @staticmethod
    def _pseudonym(mapping: dict[str, str], value: str, prefix: str) -> str:
        if value not in mapping:
            mapping[value] = f"{prefix}-{len(mapping) + 1:03d}"
        return mapping[value]

    def text(self, value: str) -> str:
        value = IPV4_RE.sub(
            lambda match: self._pseudonym(self._ip_map, match.group(0), "ip"),
            value,
        )
        value = MAC_RE.sub(
            lambda match: self._pseudonym(self._mac_map, match.group(0), "mac"),
            value,
        )
        value = IPV6_RE.sub(
            lambda match: self._pseudonym(self._ipv6_map, match.group(0), "ipv6"),
            value,
        )
        return value

    def walk(self, value: Any) -> Any:
        if isinstance(value, str):
            return self.text(value)
        if isinstance(value, list):
            return [self.walk(item) for item in value]
        if isinstance(value, dict):
            return {key: self.walk(item) for key, item in value.items()}
        return value


def _ts(value: float | None) -> str:
    if not value:
        return "-"
    import datetime as _dt

    return _dt.datetime.fromtimestamp(value, _dt.timezone.utc).strftime(
        "%Y-%m-%d %H:%M:%S.%f"
    )[:-3] + " UTC"


def _iso(value: float | None) -> str | None:
    if not value:
        return None
    import datetime as _dt

    return _dt.datetime.fromtimestamp(value, _dt.timezone.utc).isoformat()


def _special_ip(ip: str) -> bool:
    if ip in {"0.0.0.0", "255.255.255.255", "::"}:
        return True
    try:
        address = ipaddress.ip_address(ip)
    except ValueError:
        return True
    return address.is_multicast or address.is_unspecified


def _is_synthetic(path: Path, packets: list[Packet]) -> bool:
    if path.name.lower().startswith("synthetic"):
        return True
    sidecar = path.with_suffix(".json")
    if sidecar.exists():
        try:
            meta = json.loads(sidecar.read_text(encoding="utf-8"))
            if meta.get("synthetic") is True:
                return True
        except (OSError, json.JSONDecodeError):
            pass
    return any(
        packet.comment and "SYNTHETIC" in packet.comment.upper()
        for packet in packets
    )


def analyze_file(path: str | Path) -> dict:
    path = Path(path)
    packets = read_capture(path)
    fmt = capture_format(path)
    synthetic = _is_synthetic(path, packets)

    macs: dict[str, dict] = {}
    ips: dict[str, dict] = {}
    dns_events: list[dict] = []
    pending_dns: dict[tuple[str, str, int], list[dict]] = {}
    dhcp_events: list[dict] = []
    tcp_flows: dict[tuple, dict] = {}
    udp_flows: dict[tuple, dict] = {}
    http_events: list[dict] = []
    tls_events: list[dict] = []
    unsupported_linktypes: dict[int, int] = {}
    malformed = 0

    def bump(table: dict[str, dict], key: str, timestamp: float, size: int) -> None:
        item = table.get(key)
        if item is None:
            item = {"packets": 0, "bytes": 0, "first": timestamp, "last": timestamp}
            table[key] = item
        item["packets"] += 1
        item["bytes"] += size
        item["last"] = timestamp

    def flow_for(
        table: dict[tuple, dict],
        endpoints: tuple[tuple[str, int], tuple[str, int]],
        timestamp: float,
        protocol: str,
    ) -> dict:
        key = tuple(sorted(endpoints))
        flow = table.get(key)
        if flow is None:
            a, b = key
            flow = {
                "proto": protocol,
                "a": {"ip": a[0], "port": a[1]},
                "b": {"ip": b[0], "port": b[1]},
                "initiator": {"ip": endpoints[0][0], "port": endpoints[0][1]},
                "initiator_seen": False,
                "packets": 0,
                "bytes": 0,
                "start": timestamp,
                "end": timestamp,
                "syn": False,
                "synack": False,
                "ack": False,
                "rst": False,
                "fin": False,
                "payload_packets": 0,
                "payload_bytes": 0,
            }
            table[key] = flow
        flow["packets"] += 1
        flow["bytes"] += 0
        flow["end"] = max(flow["end"], timestamp)
        return flow

    for packet in packets:
        frame = None
        ip_packet = None
        if packet.linktype == 1:
            frame = decode.decode_ethernet(packet.data)
            if frame is None:
                malformed += 1
                continue
            bump(macs, frame.src, packet.timestamp, len(packet.data))
            bump(macs, frame.dst, packet.timestamp, len(packet.data))
            if frame.ethertype == decode.ETHERTYPE_IPV4:
                ip_packet = decode.decode_ipv4(frame.payload)
            elif frame.ethertype == decode.ETHERTYPE_IPV6:
                ip_packet = decode.decode_ipv6(frame.payload)
        elif packet.linktype == 101:
            if packet.data and (packet.data[0] >> 4) == 4:
                ip_packet = decode.decode_ipv4(packet.data)
            elif packet.data and (packet.data[0] >> 4) == 6:
                ip_packet = decode.decode_ipv6(packet.data)
        else:
            unsupported_linktypes[packet.linktype] = (
                unsupported_linktypes.get(packet.linktype, 0) + 1
            )
            continue

        if ip_packet is None:
            continue
        size = ip_packet.total_length or len(packet.data)
        bump(ips, ip_packet.src, packet.timestamp, size)
        bump(ips, ip_packet.dst, packet.timestamp, size)
        if ip_packet.fragmented:
            continue

        if ip_packet.protocol == 6:
            tcp = decode.decode_tcp(ip_packet.payload)
            if tcp is None:
                malformed += 1
                continue
            endpoints = (
                (ip_packet.src, tcp.sport),
                (ip_packet.dst, tcp.dport),
            )
            flow = flow_for(tcp_flows, endpoints, packet.timestamp, "TCP")
            flow["bytes"] += size
            if tcp.flags & 0x02 and not tcp.flags & 0x10:
                flow["syn"] = True
                if not flow["initiator_seen"]:
                    flow["initiator"] = {"ip": ip_packet.src, "port": tcp.sport}
                    flow["initiator_seen"] = True
            if tcp.flags & 0x02 and tcp.flags & 0x10:
                flow["synack"] = True
                if not flow["initiator_seen"]:
                    flow["initiator"] = {"ip": ip_packet.dst, "port": tcp.dport}
                    flow["initiator_seen"] = True
            if tcp.flags & 0x10 and not tcp.flags & 0x02:
                flow["ack"] = True
            if tcp.flags & 0x04:
                flow["rst"] = True
            if tcp.flags & 0x01:
                flow["fin"] = True

            if tcp.payload:
                flow["payload_packets"] += 1
                flow["payload_bytes"] += len(tcp.payload)
                http = decode.parse_http(tcp.payload)
                if http:
                    event = {
                        "time": packet.timestamp,
                        "time_iso": _iso(packet.timestamp),
                        "src_ip": ip_packet.src,
                        "src_port": tcp.sport,
                        "dst_ip": ip_packet.dst,
                        "dst_port": tcp.dport,
                        **http,
                    }
                    http_events.append(event)
                tls = decode.parse_tls(tcp.payload)
                if tls:
                    tls_events.append(
                        {
                            "time": packet.timestamp,
                            "time_iso": _iso(packet.timestamp),
                            "src_ip": ip_packet.src,
                            "src_port": tcp.sport,
                            "dst_ip": ip_packet.dst,
                            "dst_port": tcp.dport,
                            **tls,
                        }
                    )

        elif ip_packet.protocol == 17:
            udp = decode.decode_udp(ip_packet.payload)
            if udp is None:
                malformed += 1
                continue
            endpoints = (
                (ip_packet.src, udp.sport),
                (ip_packet.dst, udp.dport),
            )
            flow = flow_for(udp_flows, endpoints, packet.timestamp, "UDP")
            flow["bytes"] += size

            if 67 <= udp.sport <= 68 or 67 <= udp.dport <= 68:
                dhcp = decode.parse_dhcp(udp.payload)
                if dhcp:
                    if udp.sport == 67:
                        client_ip, server_ip = ip_packet.dst, ip_packet.src
                    else:
                        client_ip, server_ip = ip_packet.src, ip_packet.dst
                    dhcp_events.append(
                        {
                            "time": packet.timestamp,
                            "time_iso": _iso(packet.timestamp),
                            "client_ip": client_ip,
                            "server_ip": server_ip,
                            **dhcp,
                        }
                    )
                else:
                    malformed += 1

            if 53 in (udp.sport, udp.dport):
                dns = decode.parse_dns(udp.payload)
                if dns is None:
                    malformed += 1
                elif dns["is_response"]:
                    client, server = ip_packet.dst, ip_packet.src
                    key = (client, server, dns["id"])
                    question = dns["questions"][0]["name"] if dns["questions"] else None
                    candidates = pending_dns.get(key, [])
                    match = next(
                        (
                            item
                            for item in candidates
                            if not item.get("response")
                            and (
                                question is None
                                or not item.get("questions")
                                or item["questions"][0]["name"] == question
                            )
                        ),
                        None,
                    )
                    if match is not None:
                        match["response"] = {
                            "time": packet.timestamp,
                            "time_iso": _iso(packet.timestamp),
                            "response_time_ms": round(
                                (packet.timestamp - match["time"]) * 1000, 3
                            ),
                            "rcode": dns["rcode"],
                            "rcode_name": dns["rcode_name"],
                            "answers": dns["answers"],
                        }
                        candidates.remove(match)
                    else:
                        dns_events.append(
                            {
                                "time": packet.timestamp,
                                "time_iso": _iso(packet.timestamp),
                                "client_ip": client,
                                "server_ip": server,
                                "id": dns["id"],
                                "questions": dns["questions"],
                                "response": {
                                    "time": packet.timestamp,
                                    "rcode": dns["rcode"],
                                    "rcode_name": dns["rcode_name"],
                                    "answers": dns["answers"],
                                },
                                "standalone_response": True,
                            }
                        )
                else:
                    event = {
                        "time": packet.timestamp,
                        "time_iso": _iso(packet.timestamp),
                        "client_ip": ip_packet.src,
                        "server_ip": ip_packet.dst,
                        "id": dns["id"],
                        "questions": dns["questions"],
                        "response": None,
                    }
                    dns_events.append(event)
                    pending_dns.setdefault(
                        (ip_packet.src, ip_packet.dst, dns["id"]), []
                    ).append(event)

    # IP -> Hostnamen aus DNS-Antworten
    ip_to_names: dict[str, list[str]] = {}
    for event in dns_events:
        response = event.get("response")
        if not response:
            continue
        question_name = (
            event["questions"][0]["name"] if event.get("questions") else None
        )
        for answer in response.get("answers", []):
            if answer.get("type") in (1, 28):
                name = question_name or answer.get("name")
                if name:
                    ip_to_names.setdefault(answer["value"], [])
                    if name not in ip_to_names[answer["value"]]:
                        ip_to_names[answer["value"]].append(name)

    tcp_flow_list: list[dict] = []
    for flow in tcp_flows.values():
        if flow["rst"]:
            state = "abgelehnt (RST)"
        elif flow["syn"] and not flow["synack"]:
            state = "keine Antwort (Timeout?)"
        elif flow["syn"] and flow["synack"] and flow["ack"]:
            state = "aufgebaut" + (" / beendet" if flow["fin"] else "")
        elif flow["syn"] and flow["synack"]:
            state = "halb offen"
        elif not flow["syn"]:
            state = "Midstream erfasst (kein SYN gesehen)"
        else:
            state = "unvollständig"

        a = flow["a"]
        b = flow["b"]
        initiator = flow["initiator"]
        if (initiator["ip"], initiator["port"]) == (a["ip"], a["port"]):
            client, server = a, b
        else:
            client, server = b, a
        flow["client"] = client
        flow["server"] = server
        flow["state"] = state
        flow["duration"] = max(0.0, flow["end"] - flow["start"])
        flow["server_names"] = ip_to_names.get(server["ip"], [])
        tcp_flow_list.append(flow)

    udp_flow_list: list[dict] = []
    for flow in udp_flows.values():
        a = flow["a"]
        b = flow["b"]
        initiator = flow["initiator"]
        if (initiator["ip"], initiator["port"]) == (a["ip"], a["port"]):
            client, server = a, b
        else:
            client, server = b, a
        flow["client"] = client
        flow["server"] = server
        flow["duration"] = max(0.0, flow["end"] - flow["start"])
        flow["server_names"] = ip_to_names.get(server["ip"], [])
        udp_flow_list.append(flow)

    tcp_flow_list.sort(key=lambda item: item["start"])
    udp_flow_list.sort(key=lambda item: item["start"])
    dns_events.sort(key=lambda item: item["time"])
    dhcp_events.sort(key=lambda item: item["time"])
    http_events.sort(key=lambda item: item["time"])
    tls_events.sort(key=lambda item: item["time"])

    # Server-Aggregation
    servers: dict[tuple[str, int, str], dict] = {}
    for flow in tcp_flow_list + udp_flow_list:
        server = flow["server"]
        if _special_ip(server["ip"]):
            continue
        # Ein hoher Zielport ist in der Regel ein Client-Ephemeralport
        # (z. B. die Antwort auf eine UDP-Discovery-Anfrage), kein Dienst.
        if flow["proto"] == "UDP" and server["port"] >= 49152:
            continue
        key = (server["ip"], server["port"], flow["proto"])
        item = servers.setdefault(
            key,
            {
                "ip": server["ip"],
                "port": server["port"],
                "protocol": flow["proto"],
                "packets": 0,
                "bytes": 0,
                "flows": 0,
                "first": flow["start"],
                "last": flow["end"],
                "_clients": set(),
                "_names": set(),
            },
        )
        item["packets"] += flow["packets"]
        item["bytes"] += flow["bytes"]
        item["flows"] += 1
        item["first"] = min(item["first"], flow["start"])
        item["last"] = max(item["last"], flow["end"])
        item["_clients"].add(flow["client"]["ip"])
        item["_names"].update(flow.get("server_names", []))

    for event in http_events:
        if event.get("host"):
            for item in servers.values():
                if item["ip"] == event["dst_ip"] and item["protocol"] == "TCP":
                    item["_names"].add(event["host"])
    for event in tls_events:
        hello = event.get("client_hello") or {}
        if hello.get("sni"):
            for item in servers.values():
                if item["ip"] == event["dst_ip"] and item["protocol"] == "TCP":
                    item["_names"].add(hello["sni"])

    server_list: list[dict] = []
    for item in sorted(servers.values(), key=lambda entry: entry["first"]):
        server_list.append(
            {
                "ip": item["ip"],
                "port": item["port"],
                "protocol": item["protocol"],
                "packets": item["packets"],
                "bytes": item["bytes"],
                "flows": item["flows"],
                "first": item["first"],
                "first_iso": _iso(item["first"]),
                "last": item["last"],
                "last_iso": _iso(item["last"]),
                "clients": sorted(item["_clients"]),
                "hostnames": sorted(item["_names"]),
            }
        )

    findings: list[str] = []
    for event in dns_events:
        response = event.get("response")
        if not response:
            name = event["questions"][0]["name"] if event.get("questions") else "?"
            findings.append(f"DNS ohne Antwort: {name}")
        elif response.get("rcode", 0) != 0:
            name = event["questions"][0]["name"] if event.get("questions") else "?"
            findings.append(
                f"DNS-Fehler {response.get('rcode_name')} für {name}"
            )
    for flow in tcp_flow_list:
        if flow["state"] not in {
            "aufgebaut",
            "aufgebaut / beendet",
            "Midstream erfasst (kein SYN gesehen)",
        }:
            findings.append(
                f"TCP {flow['client']['ip']}:{flow['client']['port']} -> "
                f"{flow['server']['ip']}:{flow['server']['port']}: {flow['state']}"
            )
    for event in http_events:
        if event["kind"] == "response" and event.get("status", 0) >= 400:
            findings.append(
                f"HTTP {event['status']} von {event['src_ip']}:{event['src_port']} "
                f"für {event['dst_ip']}:{event['dst_port']}"
            )
    for event in tls_events:
        for alert in event.get("alerts", []):
            findings.append(
                f"TLS-Alert {alert['level']}/{alert['description']} "
                f"von {event['src_ip']}:{event['src_port']}"
            )
    for event in dhcp_events:
        if event["message_type"] == "NAK":
            findings.append(
                f"DHCP NAK von {event['server_ip']} an {event['client_mac']}"
            )

    packets_with_payload = sum(
        flow["payload_packets"] for flow in tcp_flow_list
    )
    established = sum(
        1 for flow in tcp_flow_list if flow["state"].startswith("aufgebaut")
    )
    refused = sum(1 for flow in tcp_flow_list if "RST" in flow["state"])
    timeout = sum(1 for flow in tcp_flow_list if "Timeout" in flow["state"])

    first_ts = packets[0].timestamp if packets else None
    last_ts = packets[-1].timestamp if packets else None

    return {
        "source": str(path),
        "format": fmt,
        "synthetic": synthetic,
        "packet_count": len(packets),
        "first_timestamp": first_ts,
        "first_iso": _iso(first_ts),
        "last_timestamp": last_ts,
        "last_iso": _iso(last_ts),
        "duration_seconds": round((last_ts - first_ts), 6)
        if first_ts and last_ts
        else 0,
        "linktypes": sorted({packet.linktype for packet in packets}),
        "unsupported_linktypes": unsupported_linktypes,
        "malformed_packets": malformed,
        "macs": [
            {"mac": mac, **stats}
            for mac, stats in sorted(
                macs.items(), key=lambda pair: pair[1]["first"]
            )
        ],
        "ips": [
            {"ip": ip, **stats}
            for ip, stats in sorted(ips.items(), key=lambda pair: pair[1]["first"])
        ],
        "dhcp": dhcp_events,
        "dns": dns_events,
        "tcp": tcp_flow_list,
        "udp": udp_flow_list,
        "http": http_events,
        "tls": tls_events,
        "servers": server_list,
        "findings": findings,
        "summary": {
            "macs": len(macs),
            "ips": len(ips),
            "dhcp_messages": len(dhcp_events),
            "dns_events": len(dns_events),
            "tcp_flows": len(tcp_flow_list),
            "tcp_established": established,
            "tcp_refused": refused,
            "tcp_timeout": timeout,
            "tcp_payload_packets": packets_with_payload,
            "udp_flows": len(udp_flow_list),
            "http_events": len(http_events),
            "tls_events": len(tls_events),
            "servers": len(server_list),
            "findings": len(findings),
        },
    }


def _cell(value: Any) -> str:
    text = "-" if value is None or value == "" else str(value)
    return text.replace("|", "\\|").replace("\n", " ")


def _table(rows: list[list[Any]], headers: list[str], limit: int = 100) -> str:
    lines = [
        "| " + " | ".join(headers) + " |",
        "|" + "|".join(["---"] * len(headers)) + "|",
    ]
    for row in rows[:limit]:
        lines.append("| " + " | ".join(_cell(item) for item in row) + " |")
    if len(rows) > limit:
        note = f"*({len(rows) - limit} weitere Zeilen nicht angezeigt)*"
        cells = ["…"] + [""] * max(len(headers) - 2, 0) + [note]
        lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines)


def render_markdown(analysis: dict, max_rows: int = 100, redact: bool = False) -> str:
    synthetic = analysis.get("synthetic")
    lines: list[str] = []
    lines.append("# Netzwerk-Analysebericht")
    lines.append("")
    if synthetic:
        lines.append(
            "> **SYNTHETISCHE TESTDATEN** – Diese Datei wurde künstlich erzeugt. "
            "Sie belegt **nichts** über das Verhalten eines echten Radios."
        )
    else:
        lines.append(
            "> **Hinweis:** Dieser Bericht kann echte MAC- und IP-Adressen "
            "enthalten. Vor einer Veröffentlichung `--redact` verwenden."
        )
    lines.append("")
    lines.append(f"- **Quelle:** `{analysis['source']}`")
    lines.append(f"- **Format:** {analysis['format']}")
    lines.append(f"- **Pakete:** {analysis['packet_count']}")
    lines.append(
        f"- **Zeitraum:** {_ts(analysis.get('first_timestamp'))} – "
        f"{_ts(analysis.get('last_timestamp'))} "
        f"({analysis.get('duration_seconds', 0):.3f} s)"
    )
    lines.append(f"- **Linktypen:** {analysis.get('linktypes')}")
    lines.append("")

    summary = analysis["summary"]
    lines.append("## 1. Übersicht")
    lines.append("")
    lines.append("| Kennzahl | Wert |")
    lines.append("|---|---|")
    for label, key in [
        ("MAC-Adressen", "macs"),
        ("IP-Adressen", "ips"),
        ("DHCP-Nachrichten", "dhcp_messages"),
        ("DNS-Ereignisse", "dns_events"),
        ("TCP-Verbindungen", "tcp_flows"),
        ("davon aufgebaut", "tcp_established"),
        ("davon abgelehnt (RST)", "tcp_refused"),
        ("davon ohne Antwort", "tcp_timeout"),
        ("UDP-Flows", "udp_flows"),
        ("HTTP-Ereignisse", "http_events"),
        ("TLS-Ereignisse", "tls_events"),
        ("angesprochene Server", "servers"),
        ("Auffälligkeiten", "findings"),
    ]:
        lines.append(f"| {label} | {summary.get(key, 0)} |")
    lines.append("")

    lines.append("## 2. DHCP")
    lines.append("")
    if analysis["dhcp"]:
        rows = [
            [
                _ts(event["time"]),
                event["message_type"],
                event["client_mac"],
                event["hostname"] or "-",
                event["yiaddr"],
                event["server_id"] or event["server_ip"],
                event.get("router") or "-",
                ", ".join(event.get("dns_servers", [])) or "-",
            ]
            for event in analysis["dhcp"]
        ]
        lines.append(
            _table(
                rows,
                [
                    "Zeit",
                    "Typ",
                    "Client-MAC",
                    "Hostname",
                    "Angebotene IP",
                    "Server",
                    "Gateway",
                    "DNS",
                ],
                max_rows,
            )
        )
    else:
        lines.append("_Keine DHCP-Nachrichten im Mitschnitt._")
    lines.append("")

    lines.append("## 3. DNS")
    lines.append("")
    if analysis["dns"]:
        rows = []
        for event in analysis["dns"]:
            question = event["questions"][0] if event.get("questions") else {}
            response = event.get("response")
            if response:
                answers = ", ".join(
                    f"{answer['value']}" for answer in response.get("answers", [])
                ) or "-"
                rcode = response.get("rcode_name", "-")
                rtt = (
                    f"{response.get('response_time_ms')} ms"
                    if response.get("response_time_ms") is not None
                    else "-"
                )
            else:
                answers = "-"
                rcode = "keine Antwort"
                rtt = "-"
            rows.append(
                [
                    _ts(event["time"]),
                    event["client_ip"],
                    question.get("name", "-"),
                    question.get("type_name", "-"),
                    rcode,
                    answers,
                    rtt,
                ]
            )
        lines.append(
            _table(
                rows,
                ["Zeit", "Client", "Anfrage", "Typ", "Status", "Antwort", "RTT"],
                max_rows,
            )
        )
    else:
        lines.append("_Keine DNS-Ereignisse im Mitschnitt._")
    lines.append("")

    lines.append("## 4. TCP-Verbindungen")
    lines.append("")
    if analysis["tcp"]:
        rows = [
            [
                _ts(flow["start"]),
                f"{flow['client']['ip']}:{flow['client']['port']}",
                f"{flow['server']['ip']}:{flow['server']['port']}",
                flow["state"],
                flow["packets"],
                flow["bytes"],
                f"{flow['duration']:.3f} s",
                ", ".join(flow.get("server_names", [])) or "-",
            ]
            for flow in analysis["tcp"]
        ]
        lines.append(
            _table(
                rows,
                [
                    "Start",
                    "Client",
                    "Server",
                    "Zustand",
                    "Pakete",
                    "Bytes",
                    "Dauer",
                    "Hostname (DNS)",
                ],
                max_rows,
            )
        )
    else:
        lines.append("_Keine TCP-Verbindungen im Mitschnitt._")
    lines.append("")

    lines.append("## 5. UDP-Flows")
    lines.append("")
    if analysis["udp"]:
        rows = [
            [
                _ts(flow["start"]),
                f"{flow['client']['ip']}:{flow['client']['port']}",
                f"{flow['server']['ip']}:{flow['server']['port']}",
                flow["packets"],
                flow["bytes"],
                f"{flow['duration']:.3f} s",
            ]
            for flow in analysis["udp"]
        ]
        lines.append(
            _table(rows, ["Start", "Client", "Server", "Pakete", "Bytes", "Dauer"], max_rows)
        )
    else:
        lines.append("_Keine UDP-Flows im Mitschnitt._")
    lines.append("")

    lines.append("## 6. HTTP")
    lines.append("")
    if analysis["http"]:
        rows = []
        for event in analysis["http"]:
            if event["kind"] == "request":
                rows.append(
                    [
                        _ts(event["time"]),
                        f"{event['src_ip']}:{event['src_port']}",
                        event["method"],
                        event["target"],
                        event.get("host") or "-",
                        "-",
                        event.get("user_agent") or "-",
                    ]
                )
            else:
                rows.append(
                    [
                        _ts(event["time"]),
                        f"{event['src_ip']}:{event['src_port']}",
                        "-",
                        "-",
                        "-",
                        f"{event.get('status')} {event.get('reason', '')}".strip(),
                        event.get("server") or "-",
                    ]
                )
        lines.append(
            _table(
                rows,
                ["Zeit", "Quelle", "Methode", "Ziel", "Host", "Status", "Server/UA"],
                max_rows,
            )
        )
    else:
        lines.append("_Keine HTTP-Nachrichten im Mitschnitt._")
    lines.append("")

    lines.append("## 7. TLS-Metadaten")
    lines.append("")
    if analysis["tls"]:
        rows = []
        for event in analysis["tls"]:
            hello = event.get("client_hello") or {}
            server_hello = event.get("server_hello") or {}
            alerts = ", ".join(
                f"{alert['level']}/{alert['description']}"
                for alert in event.get("alerts", [])
            )
            rows.append(
                [
                    _ts(event["time"]),
                    f"{event['src_ip']}:{event['src_port']}",
                    f"{event['dst_ip']}:{event['dst_port']}",
                    hello.get("sni") or "-",
                    ", ".join(hello.get("alpn", [])) or "-",
                    server_hello.get("selected_version")
                    or server_hello.get("version")
                    or hello.get("version")
                    or "-",
                    alerts or "-",
                ]
            )
        lines.append(
            _table(
                rows,
                ["Zeit", "Quelle", "Ziel", "SNI", "ALPN", "TLS-Version", "Alert"],
                max_rows,
            )
        )
        lines.append("")
        lines.append(
            "_TLS wird nicht entschlüsselt. Sichtbar sind nur Handshake- und "
            "Record-Metadaten._"
        )
    else:
        lines.append("_Keine TLS-Metadaten im Mitschnitt._")
    lines.append("")

    lines.append("## 8. Angesprochene Server")
    lines.append("")
    if analysis["servers"]:
        rows = [
            [
                server["ip"],
                server["port"],
                server["protocol"],
                ", ".join(server.get("hostnames", [])) or "-",
                server["flows"],
                server["packets"],
                server["bytes"],
            ]
            for server in analysis["servers"]
        ]
        lines.append(
            _table(
                rows,
                ["IP", "Port", "Proto", "Hostnamen", "Flows", "Pakete", "Bytes"],
                max_rows,
            )
        )
    else:
        lines.append("_Keine Server-Endpunkte erkannt._")
    lines.append("")

    lines.append("## 9. Auffälligkeiten")
    lines.append("")
    if analysis["findings"]:
        for finding in analysis["findings"]:
            lines.append(f"- {finding}")
    else:
        lines.append("_Keine Auffälligkeiten erkannt._")
    lines.append("")

    lines.append("## 10. Grenzen der Auswertung")
    lines.append("")
    lines.append("- Keine TCP-Reassemblierung: HTTP-Header über mehrere Segmente")
    lines.append("  werden möglicherweise nicht vollständig erkannt.")
    lines.append("- Keine Entschlüsselung von TLS; nur Metadaten des Handshakes.")
    lines.append("- Keine Aussage über Pakete, die nicht im Mitschnitt enthalten sind.")
    lines.append("- DHCP/DNS werden nur über die Standardports erkannt.")
    if analysis.get("unsupported_linktypes"):
        lines.append(
            f"- Nicht unterstützte Linktypen: {analysis['unsupported_linktypes']}"
        )
    if analysis.get("malformed_packets"):
        lines.append(
            f"- Beschädigte/unklare Pakete: {analysis['malformed_packets']}"
        )
    if synthetic:
        lines.append("")
        lines.append(
            "**Erinnerung:** Diese Auswertung basiert auf synthetischen Daten und "
            "ist kein Nachweis für reales Geräteverhalten."
        )

    text = "\n".join(lines) + "\n"
    if redact:
        text = Redactor().text(text)
    return text


def analysis_json(analysis: dict, redact: bool = False) -> str:
    data = Redactor().walk(analysis) if redact else analysis
    return json.dumps(data, indent=2, ensure_ascii=False) + "\n"


def summary_line(analysis: dict) -> str:
    summary = analysis["summary"]
    return (
        f"{analysis['packet_count']} Pakete, {summary['dns_events']} DNS, "
        f"{summary['tcp_flows']} TCP ({summary['tcp_established']} aufgebaut), "
        f"{summary['http_events']} HTTP, {summary['tls_events']} TLS, "
        f"{summary['findings']} Auffälligkeiten"
    )
