"""Erzeugt synthetische pcap-/pcapng-Testdaten.

Alle Adressen liegen in den für Dokumentation reservierten Netzen
(192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24). MAC-Adressen sind lokal
verwaltet (02:...). Die Daten sind absichtlich als synthetisch markiert und
taugen **nicht** als Nachweis für das Verhalten eines echten Radios.
"""

from __future__ import annotations

import ipaddress
import json
import struct
from pathlib import Path

BASE_TS = 1_768_478_400.0  # 2026-01-15 12:00:00 UTC

CLIENT_IP = "192.0.2.100"
CLIENT_MAC = "02:00:00:00:00:01"
SERVER_IP = "192.0.2.1"
SERVER_MAC = "02:00:00:00:00:02"
HTTP_IP = "198.51.100.10"
TLS_IP = "198.51.100.20"
REFUSED_IP = "203.0.113.50"
TIMEOUT_IP = "203.0.113.60"
TLSFAIL_IP = "203.0.113.70"

MAC_BY_IP = {
    CLIENT_IP: CLIENT_MAC,
    SERVER_IP: SERVER_MAC,
    HTTP_IP: "02:00:00:00:00:03",
    TLS_IP: "02:00:00:00:00:04",
    REFUSED_IP: "02:00:00:00:00:05",
    TIMEOUT_IP: "02:00:00:00:00:06",
    TLSFAIL_IP: "02:00:00:00:00:07",
}

FIN, SYN, RST, PSH, ACK = 0x01, 0x02, 0x04, 0x08, 0x10

TCP_EPHEMERAL = 49152


def _checksum(data: bytes) -> int:
    if len(data) % 2:
        data += b"\x00"
    total = sum(struct.unpack(f"!{len(data) // 2}H", data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return (~total) & 0xFFFF


def _ether(src_mac: str, dst_mac: str, payload: bytes, ethertype: int = 0x0800) -> bytes:
    frame = (
        bytes.fromhex(dst_mac.replace(":", ""))
        + bytes.fromhex(src_mac.replace(":", ""))
        + struct.pack("!H", ethertype)
        + payload
    )
    # Ethernet-Mindestgröße ohne FCS: 60 Byte
    if len(frame) < 60:
        frame += b"\x00" * (60 - len(frame))
    return frame


def _ipv4_packet(
    src: str,
    dst: str,
    protocol: int,
    payload: bytes,
    ident: int = 1,
    ttl: int = 64,
    flags_fragment: int = 0x4000,
) -> bytes:
    src_raw = ipaddress.IPv4Address(src).packed
    dst_raw = ipaddress.IPv4Address(dst).packed
    header = struct.pack(
        "!BBHHHBBH4s4s",
        0x45,
        0,
        20 + len(payload),
        ident & 0xFFFF,
        flags_fragment,
        ttl,
        protocol,
        0,
        src_raw,
        dst_raw,
    )
    checksum = _checksum(header)
    header = header[:10] + struct.pack("!H", checksum) + header[12:]
    return header + payload


def _tcp_segment(
    src: str,
    dst: str,
    sport: int,
    dport: int,
    seq: int,
    ack: int,
    flags: int,
    payload: bytes = b"",
    window: int = 64240,
) -> bytes:
    header = struct.pack(
        "!HHIIBBHHH",
        sport,
        dport,
        seq & 0xFFFFFFFF,
        ack & 0xFFFFFFFF,
        (5 << 4),
        flags,
        window,
        0,
        0,
    )
    pseudo = (
        ipaddress.IPv4Address(src).packed
        + ipaddress.IPv4Address(dst).packed
        + struct.pack("!BBH", 0, 6, len(header) + len(payload))
    )
    checksum = _checksum(pseudo + header + payload)
    header = header[:16] + struct.pack("!H", checksum) + header[18:]
    return header + payload


def _udp_segment(
    src: str, dst: str, sport: int, dport: int, payload: bytes
) -> bytes:
    length = 8 + len(payload)
    header = struct.pack("!HHHH", sport, dport, length, 0)
    pseudo = (
        ipaddress.IPv4Address(src).packed
        + ipaddress.IPv4Address(dst).packed
        + struct.pack("!BBH", 0, 17, length)
    )
    checksum = _checksum(pseudo + header + payload)
    if checksum == 0:
        checksum = 0xFFFF
    header = header[:6] + struct.pack("!H", checksum)
    return header + payload


class _Builder:
    def __init__(self) -> None:
        self.packets: list[tuple[float, bytes]] = []
        self.ident = 1

    def _frame(
        self,
        src_ip: str,
        dst_ip: str,
        protocol: int,
        l4: bytes,
        src_mac: str | None = None,
        dst_mac: str | None = None,
    ) -> bytes:
        src = src_mac or MAC_BY_IP.get(src_ip, "02:00:00:00:00:fe")
        if dst_mac:
            dst = dst_mac
        elif dst_ip == "255.255.255.255":
            dst = "ff:ff:ff:ff:ff:ff"
        else:
            dst = MAC_BY_IP.get(dst_ip, "02:00:00:00:00:fd")
        ip = _ipv4_packet(src_ip, dst_ip, protocol, l4, self.ident)
        self.ident += 1
        return _ether(src, dst, ip)

    def add_tcp(
        self,
        ts: float,
        src: str,
        dst: str,
        sport: int,
        dport: int,
        seq: int,
        ack: int,
        flags: int,
        payload: bytes = b"",
    ) -> None:
        l4 = _tcp_segment(src, dst, sport, dport, seq, ack, flags, payload)
        self.packets.append((ts, self._frame(src, dst, 6, l4)))

    def add_udp(
        self,
        ts: float,
        src: str,
        dst: str,
        sport: int,
        dport: int,
        payload: bytes,
        src_mac: str | None = None,
        dst_mac: str | None = None,
    ) -> None:
        l4 = _udp_segment(src, dst, sport, dport, payload)
        self.packets.append(
            (ts, self._frame(src, dst, 17, l4, src_mac, dst_mac))
        )


def _dns_name(name: str) -> bytes:
    return b"".join(
        bytes([len(part)]) + part.encode("ascii") for part in name.split(".") if part
    ) + b"\x00"


def _dns_query(qid: int, name: str, qtype: int = 1) -> bytes:
    return (
        struct.pack("!HHHHHH", qid, 0x0100, 1, 0, 0, 0)
        + _dns_name(name)
        + struct.pack("!HH", qtype, 1)
    )


def _dns_response(
    qid: int,
    name: str,
    answer_ip: str | None = None,
    rcode: int = 0,
    qtype: int = 1,
) -> bytes:
    flags = 0x8180 | rcode
    if answer_ip is None:
        answers = b""
        ancount = 0
    else:
        answers = (
            b"\xc0\x0c"
            + struct.pack("!HHIH", qtype, 1, 60, 4)
            + ipaddress.IPv4Address(answer_ip).packed
        )
        ancount = 1
    return (
        struct.pack("!HHHHHH", qid, flags, 1, ancount, 0, 0)
        + _dns_name(name)
        + struct.pack("!HH", qtype, 1)
        + answers
    )


def _dhcp_options(items: list[tuple[int, bytes]]) -> bytes:
    out = b""
    for code, value in items:
        out += bytes([code, len(value)]) + value
    return out + b"\xff"


def _dhcp_packet(
    op: int,
    xid: int,
    ciaddr: str,
    yiaddr: str,
    siaddr: str,
    client_mac: str,
    options: list[tuple[int, bytes]],
    flags: int = 0x8000,
) -> bytes:
    fixed = struct.pack(
        "!BBBBIHH4s4s4s4s16s64s128s",
        op,
        1,
        6,
        0,
        xid,
        0,
        flags,
        ipaddress.IPv4Address(ciaddr).packed,
        ipaddress.IPv4Address(yiaddr).packed,
        ipaddress.IPv4Address(siaddr).packed,
        ipaddress.IPv4Address("0.0.0.0").packed,
        bytes.fromhex(client_mac.replace(":", "")).ljust(16, b"\x00"),
        b"\x00" * 64,
        b"\x00" * 128,
    )
    return fixed + b"\x63\x82\x53\x63" + _dhcp_options(options)


def _tls_client_hello(host: str) -> bytes:
    sni = (
        struct.pack("!H", len(host) + 3)
        + b"\x00"
        + struct.pack("!H", len(host))
        + host.encode("ascii")
    )
    alpn_names = [b"h2", b"http/1.1"]
    alpn_list = b"".join(bytes([len(p)]) + p for p in alpn_names)
    alpn = struct.pack("!H", len(alpn_list)) + alpn_list
    extensions = (
        struct.pack("!HH", 0, len(sni))
        + sni
        + struct.pack("!HH", 16, len(alpn))
        + alpn
        + struct.pack("!HH", 43, 3)
        + b"\x02\x03\x04"
    )
    body = (
        b"\x03\x03"
        + b"\x11" * 32
        + b"\x00"
        + struct.pack("!H", 6)
        + b"\x00\x2f\x00\x35\x00\x9c"
        + b"\x01\x00"
        + struct.pack("!H", len(extensions))
        + extensions
    )
    handshake = b"\x01" + len(body).to_bytes(3, "big") + body
    return b"\x16\x03\x01" + struct.pack("!H", len(handshake)) + handshake


def _tls_server_hello() -> bytes:
    body = (
        b"\x03\x03"
        + b"\x22" * 32
        + b"\x00"
        + b"\x00\x2f"
        + b"\x00"
        + struct.pack("!H", 0)
    )
    handshake = b"\x02" + len(body).to_bytes(3, "big") + body
    return b"\x16\x03\x03" + struct.pack("!H", len(handshake)) + handshake


def _tls_alert(description: int = 40) -> bytes:
    body = bytes([2, description])
    return b"\x15\x03\x03" + struct.pack("!H", len(body)) + body


def _http_exchange(
    builder: _Builder,
    t0: float,
    server_ip: str,
    port: int,
    host: str,
    path: str,
    status: int,
    reason: str,
    client_port: int,
) -> None:
    cseq = 1000
    sseq = 5000
    builder.add_tcp(t0 + 0.000, CLIENT_IP, server_ip, client_port, port, cseq, 0, SYN)
    builder.add_tcp(
        t0 + 0.002, server_ip, CLIENT_IP, port, client_port, sseq, cseq + 1, SYN | ACK
    )
    builder.add_tcp(
        t0 + 0.004, CLIENT_IP, server_ip, client_port, port, cseq + 1, sseq + 1, ACK
    )
    request = (
        f"GET {path} HTTP/1.1\r\n"
        f"Host: {host}\r\n"
        "User-Agent: Squeezebox-Radio (synthetisch)\r\n"
        "Accept: */*\r\n"
        "Connection: close\r\n"
        "\r\n"
    ).encode("ascii")
    builder.add_tcp(
        t0 + 0.010,
        CLIENT_IP,
        server_ip,
        client_port,
        port,
        cseq + 1,
        sseq + 1,
        PSH | ACK,
        request,
    )
    builder.add_tcp(
        t0 + 0.012,
        server_ip,
        CLIENT_IP,
        port,
        client_port,
        sseq + 1,
        cseq + 1 + len(request),
        ACK,
    )
    response = (
        f"HTTP/1.1 {status} {reason}\r\n"
        "Server: synthetic-http\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n"
        "\r\n"
    ).encode("ascii")
    builder.add_tcp(
        t0 + 0.020,
        server_ip,
        CLIENT_IP,
        port,
        client_port,
        sseq + 1,
        cseq + 1 + len(request),
        PSH | ACK,
        response,
    )
    builder.add_tcp(
        t0 + 0.022,
        CLIENT_IP,
        server_ip,
        client_port,
        port,
        cseq + 1 + len(request),
        sseq + 1 + len(response),
        ACK,
    )
    builder.add_tcp(
        t0 + 0.030,
        CLIENT_IP,
        server_ip,
        client_port,
        port,
        cseq + 1 + len(request),
        sseq + 1 + len(response),
        FIN | ACK,
    )
    builder.add_tcp(
        t0 + 0.032,
        server_ip,
        CLIENT_IP,
        port,
        client_port,
        sseq + 1 + len(response),
        cseq + 2 + len(request),
        FIN | ACK,
    )
    builder.add_tcp(
        t0 + 0.034,
        CLIENT_IP,
        server_ip,
        client_port,
        port,
        cseq + 2 + len(request),
        sseq + 2 + len(response),
        ACK,
    )


def _tls_exchange(
    builder: _Builder,
    t0: float,
    server_ip: str,
    host: str,
    client_port: int,
    alert: bool = False,
) -> None:
    cseq = 3000
    sseq = 7000
    builder.add_tcp(t0 + 0.000, CLIENT_IP, server_ip, client_port, 443, cseq, 0, SYN)
    builder.add_tcp(
        t0 + 0.002, server_ip, CLIENT_IP, 443, client_port, sseq, cseq + 1, SYN | ACK
    )
    builder.add_tcp(
        t0 + 0.004, CLIENT_IP, server_ip, client_port, 443, cseq + 1, sseq + 1, ACK
    )
    hello = _tls_client_hello(host)
    builder.add_tcp(
        t0 + 0.010,
        CLIENT_IP,
        server_ip,
        client_port,
        443,
        cseq + 1,
        sseq + 1,
        PSH | ACK,
        hello,
    )
    if alert:
        response = _tls_alert(40)
    else:
        response = _tls_server_hello()
    builder.add_tcp(
        t0 + 0.020,
        server_ip,
        CLIENT_IP,
        443,
        client_port,
        sseq + 1,
        cseq + 1 + len(hello),
        PSH | ACK,
        response,
    )
    builder.add_tcp(
        t0 + 0.024,
        CLIENT_IP,
        server_ip,
        client_port,
        443,
        cseq + 1 + len(hello),
        sseq + 1 + len(response),
        ACK,
    )


def build_scenario() -> tuple[list[tuple[float, bytes]], dict]:
    builder = _Builder()
    xid = 0x5A17C0DE

    # --- DHCP DORA ---------------------------------------------------------
    discover = _dhcp_packet(
        1,
        xid,
        "0.0.0.0",
        "0.0.0.0",
        "0.0.0.0",
        CLIENT_MAC,
        [
            (53, bytes([1])),
            (12, b"squeezebox-radio-synthetic"),
            (55, bytes([1, 3, 6, 12, 15, 28])),
            (60, b"synthetic-radio"),
            (61, b"\x01" + bytes.fromhex(CLIENT_MAC.replace(":", ""))),
        ],
    )
    builder.add_udp(
        0.000, "0.0.0.0", "255.255.255.255", 68, 67, discover,
        src_mac=CLIENT_MAC, dst_mac="ff:ff:ff:ff:ff:ff",
    )
    offer = _dhcp_packet(
        2,
        xid,
        "0.0.0.0",
        CLIENT_IP,
        SERVER_IP,
        CLIENT_MAC,
        [
            (53, bytes([2])),
            (54, ipaddress.IPv4Address(SERVER_IP).packed),
            (51, struct.pack("!I", 3600)),
            (1, ipaddress.IPv4Address("255.255.255.0").packed),
            (3, ipaddress.IPv4Address(SERVER_IP).packed),
            (6, ipaddress.IPv4Address(SERVER_IP).packed),
        ],
    )
    builder.add_udp(
        0.050, SERVER_IP, "255.255.255.255", 67, 68, offer,
        src_mac=SERVER_MAC, dst_mac="ff:ff:ff:ff:ff:ff",
    )
    request = _dhcp_packet(
        1,
        xid,
        "0.0.0.0",
        "0.0.0.0",
        "0.0.0.0",
        CLIENT_MAC,
        [
            (53, bytes([3])),
            (12, b"squeezebox-radio-synthetic"),
            (50, ipaddress.IPv4Address(CLIENT_IP).packed),
            (54, ipaddress.IPv4Address(SERVER_IP).packed),
        ],
    )
    builder.add_udp(
        0.100, "0.0.0.0", "255.255.255.255", 68, 67, request,
        src_mac=CLIENT_MAC, dst_mac="ff:ff:ff:ff:ff:ff",
    )
    ack = _dhcp_packet(
        2,
        xid,
        "0.0.0.0",
        CLIENT_IP,
        SERVER_IP,
        CLIENT_MAC,
        [
            (53, bytes([5])),
            (54, ipaddress.IPv4Address(SERVER_IP).packed),
            (51, struct.pack("!I", 3600)),
            (1, ipaddress.IPv4Address("255.255.255.0").packed),
            (3, ipaddress.IPv4Address(SERVER_IP).packed),
            (6, ipaddress.IPv4Address(SERVER_IP).packed),
        ],
    )
    builder.add_udp(
        0.150, SERVER_IP, "255.255.255.255", 67, 68, ack,
        src_mac=SERVER_MAC, dst_mac="ff:ff:ff:ff:ff:ff",
    )

    # --- DNS ---------------------------------------------------------------
    dns_cases = [
        (1, "radio.example.test", HTTP_IP, 0, 1.000),
        (2, "stream.example.test", TLS_IP, 0, 1.100),
        (3, "missing.example.test", None, 3, 1.200),
        (4, "time.example.test", REFUSED_IP, 0, 1.300),
        (5, "timeout.example.test", TIMEOUT_IP, 0, 1.400),
        (6, "tlsfail.example.test", TLSFAIL_IP, 0, 1.500),
    ]
    for qid, name, answer, rcode, t0 in dns_cases:
        builder.add_udp(
            t0, CLIENT_IP, SERVER_IP, 40000 + qid, 53, _dns_query(qid, name)
        )
        builder.add_udp(
            t0 + 0.050,
            SERVER_IP,
            CLIENT_IP,
            53,
            40000 + qid,
            _dns_response(qid, name, answer, rcode),
        )

    # --- HTTP --------------------------------------------------------------
    _http_exchange(
        builder, 2.000, HTTP_IP, 80, "radio.example.test", "/nowplaying",
        200, "OK", 49152,
    )
    _http_exchange(
        builder, 2.300, HTTP_IP, 80, "radio.example.test", "/missing",
        404, "Not Found", 49153,
    )

    # --- TLS ---------------------------------------------------------------
    _tls_exchange(builder, 2.600, TLS_IP, "stream.example.test", 49154)
    _tls_exchange(
        builder, 2.900, TLSFAIL_IP, "tlsfail.example.test", 49155, alert=True
    )

    # --- abgelehnte und nicht beantwortete Verbindungen --------------------
    builder.add_tcp(3.200, CLIENT_IP, REFUSED_IP, 49156, 9000, 9000, 0, SYN)
    builder.add_tcp(
        3.203, REFUSED_IP, CLIENT_IP, 9000, 49156, 0, 9001, RST | ACK
    )
    builder.add_tcp(3.400, CLIENT_IP, TIMEOUT_IP, 49157, 8080, 100, 0, SYN)
    builder.add_tcp(4.400, CLIENT_IP, TIMEOUT_IP, 49157, 8080, 100, 0, SYN)

    # --- UDP-Discovery (SlimProto) ----------------------------------------
    builder.add_udp(
        4.600,
        CLIENT_IP,
        "255.255.255.255",
        50000,
        3483,
        b"e",
        src_mac=CLIENT_MAC,
        dst_mac="ff:ff:ff:ff:ff:ff",
    )
    def tlv(tag: bytes, value: bytes) -> bytes:
        return tag + bytes([len(value)]) + value

    discovery_reply = (
        b"E"
        + tlv(b"NAME", b"SYNTHETIC")
        + tlv(b"JSON", b"9000")
        + tlv(b"VERS", b"7.999.999")
    )
    builder.add_udp(
        4.650,
        SERVER_IP,
        CLIENT_IP,
        3483,
        50000,
        discovery_reply,
        src_mac=SERVER_MAC,
        dst_mac=CLIENT_MAC,
    )

    packets = sorted(
        ((round(ts + BASE_TS, 6), frame) for ts, frame in builder.packets),
        key=lambda item: item[0],
    )
    meta = {
        "synthetic": True,
        "warning": (
            "SYNTHETISCHE TESTDATEN – kein Nachweis für das Verhalten eines "
            "echten Logitech-/UE-Radios."
        ),
        "scenario": "DHCP, DNS, HTTP, TLS, TCP-Fehler, UDP-Discovery",
        "packet_count": len(packets),
        "first_timestamp": packets[0][0] if packets else None,
        "last_timestamp": packets[-1][0] if packets else None,
        "address_ranges": [
            "192.0.2.0/24 (TEST-NET-1)",
            "198.51.100.0/24 (TEST-NET-2)",
            "203.0.113.0/24 (TEST-NET-3)",
        ],
        "generated_by": "tools/radio_tools/synthetic.py",
    }
    return packets, meta


def write_pcap(path: str | Path, packets: list[tuple[float, bytes]], endian: str = "<") -> None:
    path = Path(path)
    with path.open("wb") as handle:
        handle.write(struct.pack(endian + "I", 0xA1B2C3D4))
        handle.write(struct.pack(endian + "HHIIII", 2, 4, 0, 0, 65535, 1))
        for ts, frame in packets:
            seconds = int(ts)
            micros = int(round((ts - seconds) * 1_000_000))
            if micros >= 1_000_000:
                seconds += 1
                micros -= 1_000_000
            handle.write(
                struct.pack(
                    endian + "IIII", seconds, micros, len(frame), len(frame)
                )
            )
            handle.write(frame)


def _pcapng_options(options: list[tuple[int, bytes]], endian: str = "<") -> bytes:
    out = b""
    for code, value in options:
        out += struct.pack(endian + "HH", code, len(value)) + value
        out += b"\x00" * ((-len(value)) % 4)
    return out + struct.pack(endian + "HH", 0, 0)


def _pcapng_block(block_type: int, body: bytes, endian: str = "<") -> bytes:
    body += b"\x00" * ((-len(body)) % 4)
    total = 12 + len(body)
    return (
        struct.pack(endian + "II", block_type, total)
        + body
        + struct.pack(endian + "I", total)
    )


def write_pcapng(path: str | Path, packets: list[tuple[float, bytes]]) -> None:
    path = Path(path)
    endian = "<"
    shb_body = (
        struct.pack(endian + "I", 0x1A2B3C4D)
        + struct.pack(endian + "HH", 1, 0)
        + struct.pack(endian + "q", -1)
        + _pcapng_options(
            [
                (4, b"LogitechRadio synthetic generator"),
                (1, b"SYNTHETIC TEST DATA - not device evidence"),
            ],
            endian,
        )
    )
    idb_body = (
        struct.pack(endian + "HHI", 1, 0, 65535)
        + _pcapng_options(
            [
                (2, b"synthetic0"),
                (9, b"\x06"),
                (1, b"SYNTHETIC TEST DATA"),
            ],
            endian,
        )
    )
    with path.open("wb") as handle:
        handle.write(_pcapng_block(0x0A0D0D0A, shb_body, endian))
        handle.write(_pcapng_block(1, idb_body, endian))
        for ts, frame in packets:
            micros = int(round(ts * 1_000_000))
            high = (micros >> 32) & 0xFFFFFFFF
            low = micros & 0xFFFFFFFF
            body = (
                struct.pack(
                    endian + "IIIII", 0, high, low, len(frame), len(frame)
                )
                + frame
                + b"\x00" * ((-len(frame)) % 4)
                + _pcapng_options([(1, b"SYNTHETIC TEST DATA")], endian)
            )
            handle.write(_pcapng_block(6, body, endian))


FIXTURE_README = """# Synthetische Testdaten

Diese Dateien wurden mit `tools/make_testdata.py` erzeugt. Sie enthalten
**keinen** echten Netzwerkverkehr.

- Alle IP-Adressen liegen in den Dokumentationsnetzen nach RFC 5737:
  192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24.
- Alle MAC-Adressen sind lokal verwaltet (`02:...`).
- Szenario: DHCP DORA, DNS (inkl. NXDOMAIN), HTTP 200/404, TLS-ClientHello
  mit SNI, abgelehnter und nicht beantworteter TCP-Verbindungsversuch,
  UDP-Discovery.
- `synthetic_radio_session.json` markiert die Daten als synthetisch und
  beschreibt das Szenario.

**Nicht als Beleg für das Verhalten eines echten Radios verwenden.**
"""


def write_scenario(outdir: str | Path, force: bool = False) -> dict[str, Path]:
    outdir = Path(outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    paths = {
        "pcap": outdir / "synthetic_radio_session.pcap",
        "pcapng": outdir / "synthetic_radio_session.pcapng",
        "meta": outdir / "synthetic_radio_session.json",
        "readme": outdir / "README.md",
    }
    if not force and any(path.exists() for path in paths.values()):
        raise FileExistsError(
            f"Zieldateien existieren bereits in {outdir}; --force verwenden."
        )

    packets, meta = build_scenario()
    write_pcap(paths["pcap"], packets)
    write_pcapng(paths["pcapng"], packets)
    paths["meta"].write_text(
        json.dumps(meta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )
    paths["readme"].write_text(FIXTURE_README, encoding="utf-8")
    return paths
