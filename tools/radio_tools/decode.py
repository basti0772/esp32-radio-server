"""Dekodierung von Ethernet, IP, TCP/UDP sowie Anwendungsprotokollen.

Der Fokus liegt auf den für Etappe 2 relevanten Metadaten:
DHCP, DNS, HTTP und TLS-Handshake (keine Entschlüsselung).
Alle Funktionen sind absichtlich defensiv: Bei beschädigten Paketen wird
``None`` geliefert, statt eine Ausnahme bis zum Aufrufer durchzureichen.
"""

from __future__ import annotations

import ipaddress
import struct
from dataclasses import dataclass

ETHERTYPE_IPV4 = 0x0800
ETHERTYPE_IPV6 = 0x86DD
ETHERTYPE_ARP = 0x0806
VLAN_TYPES = {0x8100, 0x88A8, 0x9100}


@dataclass
class EthernetFrame:
    dst: str
    src: str
    ethertype: int
    payload: bytes
    vlans: tuple[int, ...] = ()


@dataclass
class IPPacket:
    version: int
    src: str
    dst: str
    protocol: int
    payload: bytes
    ttl: int | None
    total_length: int
    fragmented: bool = False


@dataclass
class TCPDatagram:
    sport: int
    dport: int
    seq: int
    ack: int
    flags: int
    window: int
    payload: bytes


@dataclass
class UDPDatagram:
    sport: int
    dport: int
    payload: bytes


def mac_str(raw: bytes) -> str:
    return ":".join(f"{b:02x}" for b in raw)


def ip_str(raw: bytes) -> str:
    try:
        if len(raw) == 4:
            return str(ipaddress.IPv4Address(raw))
        return str(ipaddress.IPv6Address(raw))
    except ValueError:
        return raw.hex()


def u16(raw: bytes) -> int:
    return struct.unpack("!H", raw)[0]


def decode_ethernet(data: bytes) -> EthernetFrame | None:
    if len(data) < 14:
        return None
    dst = mac_str(data[0:6])
    src = mac_str(data[6:12])
    ethertype = u16(data[12:14])
    offset = 14
    vlans: list[int] = []
    while ethertype in VLAN_TYPES:
        if len(data) < offset + 4:
            return None
        tci = u16(data[offset : offset + 2])
        ethertype = u16(data[offset + 2 : offset + 4])
        vlans.append(tci & 0x0FFF)
        offset += 4
    return EthernetFrame(dst, src, ethertype, data[offset:], tuple(vlans))


def decode_ipv4(data: bytes) -> IPPacket | None:
    if len(data) < 20 or (data[0] >> 4) != 4:
        return None
    ihl = (data[0] & 0x0F) * 4
    if ihl < 20 or ihl > len(data):
        return None
    total_length = u16(data[2:4])
    fragment_field = u16(data[6:8])
    fragment_offset = fragment_field & 0x1FFF
    if 20 <= total_length <= len(data):
        payload = data[ihl:total_length]
    else:
        payload = data[ihl:]
    return IPPacket(
        version=4,
        src=ip_str(data[12:16]),
        dst=ip_str(data[16:20]),
        protocol=data[9],
        payload=payload,
        ttl=data[8],
        total_length=total_length,
        fragmented=fragment_offset > 0,
    )


def decode_ipv6(data: bytes) -> IPPacket | None:
    if len(data) < 40 or (data[0] >> 4) != 6:
        return None
    payload_length = u16(data[4:6])
    next_header = data[6]
    end = min(len(data), 40 + payload_length) if payload_length else len(data)
    offset = 40
    fragmented = False

    while next_header in (0, 43, 60, 51):
        if next_header == 51:  # Authentication Header
            if offset + 2 > end:
                break
            header_length = (data[offset + 1] + 2) * 4
        else:
            if offset + 2 > end:
                break
            header_length = (data[offset + 1] + 1) * 8
        next_header = data[offset]
        if header_length <= 0 or offset + header_length > end:
            break
        offset += header_length

    if next_header == 44 and offset + 8 <= end:  # Fragment Header
        fragmented = True
        next_header = data[offset]
        offset += 8

    return IPPacket(
        version=6,
        src=ip_str(data[8:24]),
        dst=ip_str(data[24:40]),
        protocol=next_header,
        payload=data[offset:end],
        ttl=data[7],
        total_length=end,
        fragmented=fragmented,
    )


def decode_tcp(data: bytes) -> TCPDatagram | None:
    if len(data) < 20:
        return None
    sport, dport, seq, ack = struct.unpack("!HHII", data[0:12])
    data_offset = (data[12] >> 4) * 4
    if data_offset < 20 or data_offset > len(data):
        return None
    return TCPDatagram(
        sport=sport,
        dport=dport,
        seq=seq,
        ack=ack,
        flags=data[13],
        window=u16(data[14:16]),
        payload=data[data_offset:],
    )


def decode_udp(data: bytes) -> UDPDatagram | None:
    if len(data) < 8:
        return None
    sport, dport, length = struct.unpack("!HHH", data[0:6])
    payload = data[8:length] if 8 <= length <= len(data) else data[8:]
    return UDPDatagram(sport, dport, payload)


def tcp_flags(flags: int) -> str:
    names = [
        (0x01, "FIN"),
        (0x02, "SYN"),
        (0x04, "RST"),
        (0x08, "PSH"),
        (0x10, "ACK"),
        (0x20, "URG"),
        (0x40, "ECE"),
        (0x80, "CWR"),
    ]
    return ",".join(name for bit, name in names if flags & bit) or "-"


# --------------------------------------------------------------------------
# DNS
# --------------------------------------------------------------------------

DNS_TYPES = {
    1: "A",
    2: "NS",
    5: "CNAME",
    6: "SOA",
    12: "PTR",
    15: "MX",
    16: "TXT",
    28: "AAAA",
    33: "SRV",
    35: "NAPTR",
    41: "OPT",
    43: "DS",
    46: "RRSIG",
    47: "NSEC",
    48: "DNSKEY",
    65: "HTTPS",
}

DNS_RCODES = {
    0: "NOERROR",
    1: "FORMERR",
    2: "SERVFAIL",
    3: "NXDOMAIN",
    4: "NOTIMP",
    5: "REFUSED",
}


def _read_dns_name(message: bytes, offset: int, depth: int = 0) -> tuple[str, int]:
    if depth > 20:
        raise ValueError("DNS-Kompressionsschleife")
    labels: list[str] = []
    end: int | None = None
    jumped = False

    while True:
        if offset >= len(message):
            raise ValueError("DNS-Name außerhalb des Pakets")
        length = message[offset]
        if length == 0:
            offset += 1
            if end is None:
                end = offset
            break
        if length & 0xC0 == 0xC0:
            if offset + 1 >= len(message):
                raise ValueError("Unvollständiger DNS-Zeiger")
            pointer = ((length & 0x3F) << 8) | message[offset + 1]
            if end is None:
                end = offset + 2
            if pointer >= len(message):
                raise ValueError("DNS-Zeiger außerhalb des Pakets")
            sub, _ = _read_dns_name(message, pointer, depth + 1)
            if sub:
                labels.append(sub)
            jumped = True
            break
        if length & 0xC0:
            raise ValueError("Ungültige DNS-Label-Länge")
        if offset + 1 + length > len(message):
            raise ValueError("DNS-Label außerhalb des Pakets")
        labels.append(message[offset + 1 : offset + 1 + length].decode("ascii", "replace"))
        offset += 1 + length

    if end is None:
        end = offset
    name = ".".join(part for part in labels if part)
    return name, end


def _parse_dns_rdata(
    message: bytes, rtype: int, offset: int, rdlength: int
) -> tuple[str, list[str]]:
    """Liefert (Anzeigewert, zusätzlich extrahierte Hostnamen)."""
    end = offset + rdlength
    if end > len(message):
        return "<unvollständig>", []
    raw = message[offset:end]

    if rtype == 1 and rdlength == 4:
        return str(ipaddress.IPv4Address(raw)), []
    if rtype == 28 and rdlength == 16:
        return str(ipaddress.IPv6Address(raw)), []
    if rtype in (2, 5, 12):
        try:
            name, _ = _read_dns_name(message, offset)
            return name, [name]
        except ValueError:
            return raw.hex(), []
    if rtype == 15 and rdlength >= 3:
        preference = struct.unpack("!H", raw[:2])[0]
        try:
            name, _ = _read_dns_name(message, offset + 2)
            return f"{preference} {name}", [name]
        except ValueError:
            return raw.hex(), []
    if rtype == 16:
        parts: list[str] = []
        cursor = 0
        while cursor < len(raw):
            length = raw[cursor]
            cursor += 1
            parts.append(raw[cursor : cursor + length].decode("utf-8", "replace"))
            cursor += length
        return " ".join(parts), []
    return raw.hex(), []


def parse_dns(payload: bytes) -> dict | None:
    if len(payload) < 12:
        return None
    try:
        query_id, flags, qdcount, ancount, nscount, arcount = struct.unpack(
            "!HHHHHH", payload[:12]
        )
    except struct.error:
        return None

    offset = 12
    questions: list[dict] = []
    try:
        for _ in range(qdcount):
            name, offset = _read_dns_name(payload, offset)
            if offset + 4 > len(payload):
                return None
            qtype, qclass = struct.unpack("!HH", payload[offset : offset + 4])
            offset += 4
            questions.append(
                {
                    "name": name,
                    "type": qtype,
                    "type_name": DNS_TYPES.get(qtype, str(qtype)),
                    "class": qclass,
                }
            )

        answers: list[dict] = []
        for _ in range(ancount):
            name, offset = _read_dns_name(payload, offset)
            if offset + 10 > len(payload):
                return None
            rtype, rclass, ttl, rdlength = struct.unpack(
                "!HHIH", payload[offset : offset + 10]
            )
            offset += 10
            value, names = _parse_dns_rdata(payload, rtype, offset, rdlength)
            answers.append(
                {
                    "name": name,
                    "type": rtype,
                    "type_name": DNS_TYPES.get(rtype, str(rtype)),
                    "ttl": ttl,
                    "value": value,
                    "names": names,
                }
            )
            offset += rdlength
            if offset > len(payload):
                return None
    except (ValueError, struct.error):
        return None

    return {
        "id": query_id,
        "is_response": bool(flags & 0x8000),
        "rcode": flags & 0x000F,
        "rcode_name": DNS_RCODES.get(flags & 0x000F, str(flags & 0x000F)),
        "questions": questions,
        "answers": answers,
    }


# --------------------------------------------------------------------------
# DHCP
# --------------------------------------------------------------------------

DHCP_MESSAGE_TYPES = {
    1: "DISCOVER",
    2: "OFFER",
    3: "REQUEST",
    4: "DECLINE",
    5: "ACK",
    6: "NAK",
    7: "RELEASE",
    8: "INFORM",
}


def _parse_dhcp_options(data: bytes) -> dict[int, bytes]:
    options: dict[int, bytes] = {}
    offset = 0
    while offset < len(data):
        code = data[offset]
        if code == 0:
            offset += 1
            continue
        if code == 255:
            break
        if offset + 1 >= len(data):
            break
        length = data[offset + 1]
        value = data[offset + 2 : offset + 2 + length]
        if len(value) < length:
            break
        options.setdefault(code, value)
        offset += 2 + length
    return options


def _ipv4_or_zero(raw: bytes) -> str:
    try:
        return str(ipaddress.IPv4Address(raw))
    except ValueError:
        return "0.0.0.0"


def parse_dhcp(payload: bytes) -> dict | None:
    if len(payload) < 240:
        return None
    if payload[236:240] != b"\x63\x82\x53\x63":
        return None
    try:
        op, htype, hlen, hops, xid, secs, flags = struct.unpack(
            "!BBBBIHH", payload[0:12]
        )
        ciaddr = _ipv4_or_zero(payload[12:16])
        yiaddr = _ipv4_or_zero(payload[16:20])
        siaddr = _ipv4_or_zero(payload[20:24])
        giaddr = _ipv4_or_zero(payload[24:28])
    except struct.error:
        return None

    chaddr_raw = payload[28 : 28 + min(max(hlen, 0), 16)]
    client_mac = mac_str(chaddr_raw) if chaddr_raw else ""
    options = _parse_dhcp_options(payload[240:])
    message_type = DHCP_MESSAGE_TYPES.get(options.get(53, b"\x00")[0], "UNBEKANNT")

    def text_option(code: int) -> str | None:
        raw = options.get(code)
        if not raw:
            return None
        return raw.decode("utf-8", "replace").rstrip("\x00")

    requested_ip = None
    if 50 in options and len(options[50]) == 4:
        requested_ip = _ipv4_or_zero(options[50])
    server_id = None
    if 54 in options and len(options[54]) == 4:
        server_id = _ipv4_or_zero(options[54])
    subnet_mask = None
    if 1 in options and len(options[1]) == 4:
        subnet_mask = _ipv4_or_zero(options[1])
    router = None
    if 3 in options and len(options[3]) >= 4:
        router = _ipv4_or_zero(options[3][:4])
    dns_servers: list[str] = []
    if 6 in options:
        raw = options[6]
        for i in range(0, len(raw) - 3, 4):
            dns_servers.append(_ipv4_or_zero(raw[i : i + 4]))

    return {
        "op": op,
        "htype": htype,
        "hlen": hlen,
        "hops": hops,
        "xid": f"0x{xid:08x}",
        "secs": secs,
        "flags": flags,
        "ciaddr": ciaddr,
        "yiaddr": yiaddr,
        "siaddr": siaddr,
        "giaddr": giaddr,
        "client_mac": client_mac,
        "message_type": message_type,
        "hostname": text_option(12),
        "vendor_class": text_option(60),
        "requested_ip": requested_ip,
        "server_id": server_id,
        "subnet_mask": subnet_mask,
        "router": router,
        "dns_servers": dns_servers,
    }


# --------------------------------------------------------------------------
# HTTP
# --------------------------------------------------------------------------

_HTTP_REQUEST = __import__("re").compile(
    rb"^([A-Z]{3,7}) ([^ \r\n]+) HTTP/(\d\.\d)$"
)
_HTTP_RESPONSE = __import__("re").compile(
    rb"^HTTP/(\d\.\d) (\d{3})(?: ([^\r\n]*))?$"
)


def parse_http(payload: bytes) -> dict | None:
    if not payload:
        return None
    head = payload.split(b"\r\n\r\n", 1)[0]
    lines = head.split(b"\r\n")
    if not lines or not lines[0]:
        return None
    first = lines[0]
    headers: dict[str, str] = {}
    for line in lines[1:]:
        if b":" not in line:
            continue
        key, value = line.split(b":", 1)
        key_text = key.strip().decode("latin-1", "replace").lower()
        if key_text and key_text not in headers:
            headers[key_text] = value.strip().decode("latin-1", "replace")

    request = _HTTP_REQUEST.match(first)
    if request:
        return {
            "kind": "request",
            "method": request.group(1).decode("ascii", "replace"),
            "target": request.group(2).decode("latin-1", "replace"),
            "version": request.group(3).decode("ascii", "replace"),
            "headers": headers,
            "host": headers.get("host"),
            "user_agent": headers.get("user-agent"),
        }

    response = _HTTP_RESPONSE.match(first)
    if response:
        return {
            "kind": "response",
            "version": response.group(1).decode("ascii", "replace"),
            "status": int(response.group(2)),
            "reason": (response.group(3) or b"").decode("latin-1", "replace"),
            "headers": headers,
            "content_type": headers.get("content-type"),
            "server": headers.get("server"),
            "location": headers.get("location"),
            "content_length": headers.get("content-length"),
        }
    return None


# --------------------------------------------------------------------------
# TLS (nur Metadaten)
# --------------------------------------------------------------------------

TLS_CONTENT_TYPES = {
    20: "ChangeCipherSpec",
    21: "Alert",
    22: "Handshake",
    23: "ApplicationData",
}

TLS_ALERT_LEVELS = {1: "warning", 2: "fatal"}
TLS_ALERT_DESCRIPTIONS = {
    0: "close_notify",
    10: "unexpected_message",
    20: "bad_record_mac",
    21: "decryption_failed",
    22: "record_overflow",
    40: "handshake_failure",
    42: "bad_certificate",
    43: "unsupported_certificate",
    44: "certificate_revoked",
    45: "certificate_expired",
    46: "certificate_unknown",
    47: "illegal_parameter",
    48: "unknown_ca",
    49: "access_denied",
    50: "decode_error",
    51: "decrypt_error",
    70: "protocol_version",
    71: "insufficient_security",
    80: "internal_error",
    90: "user_canceled",
    109: "missing_extension",
    110: "unsupported_extension",
    112: "unrecognized_name",
    120: "no_application_protocol",
}

TLS_VERSIONS = {
    0x0300: "SSL 3.0",
    0x0301: "TLS 1.0",
    0x0302: "TLS 1.1",
    0x0303: "TLS 1.2",
    0x0304: "TLS 1.3",
}


def _tls_version(raw: bytes) -> str:
    if len(raw) != 2:
        return raw.hex()
    value = struct.unpack("!H", raw)[0]
    return TLS_VERSIONS.get(value, f"0x{value:04x}")


def _parse_client_hello(body: bytes) -> dict:
    info: dict = {}
    if len(body) < 34:
        return info
    info["version"] = _tls_version(body[0:2])
    offset = 34  # version + random
    if offset >= len(body):
        return info
    sid_len = body[offset]
    offset += 1 + sid_len
    if offset + 2 > len(body):
        return info
    cipher_len = struct.unpack("!H", body[offset : offset + 2])[0]
    offset += 2
    info["cipher_count"] = cipher_len // 2
    offset += cipher_len
    if offset >= len(body):
        return info
    comp_len = body[offset]
    offset += 1 + comp_len
    if offset + 2 > len(body):
        return info
    ext_len = struct.unpack("!H", body[offset : offset + 2])[0]
    offset += 2
    end = min(len(body), offset + ext_len)

    while offset + 4 <= end:
        ext_type, length = struct.unpack("!HH", body[offset : offset + 4])
        offset += 4
        data = body[offset : offset + length]
        offset += length
        if ext_type == 0 and len(data) >= 5:  # server_name
            list_len = struct.unpack("!H", data[0:2])[0]
            cursor = 2
            names = []
            while cursor + 3 <= min(len(data), 2 + list_len):
                name_type = data[cursor]
                name_len = struct.unpack("!H", data[cursor + 1 : cursor + 3])[0]
                cursor += 3
                name = data[cursor : cursor + name_len].decode("ascii", "replace")
                cursor += name_len
                if name_type == 0:
                    names.append(name)
            if names:
                info["sni"] = names[0]
                info["sni_names"] = names
        elif ext_type == 16 and len(data) >= 2:  # ALPN
            list_len = struct.unpack("!H", data[0:2])[0]
            cursor = 2
            protocols = []
            while cursor < min(len(data), 2 + list_len):
                plen = data[cursor]
                cursor += 1
                protocols.append(
                    data[cursor : cursor + plen].decode("ascii", "replace")
                )
                cursor += plen
            info["alpn"] = protocols
        elif ext_type == 43 and len(data) >= 1:  # supported_versions
            cursor = 1
            versions = []
            while cursor + 2 <= len(data):
                versions.append(_tls_version(data[cursor : cursor + 2]))
                cursor += 2
            info["supported_versions"] = versions
    return info


def _parse_server_hello(body: bytes) -> dict:
    info: dict = {}
    if len(body) < 38:
        return info
    info["version"] = _tls_version(body[0:2])
    offset = 34
    sid_len = body[offset]
    offset += 1 + sid_len
    if offset + 2 > len(body):
        return info
    info["cipher_suite"] = f"0x{struct.unpack('!H', body[offset:offset + 2])[0]:04x}"
    offset += 2
    if offset >= len(body):
        return info
    comp_len = body[offset]
    offset += 1 + comp_len
    if offset + 2 <= len(body):
        ext_len = struct.unpack("!H", body[offset : offset + 2])[0]
        offset += 2
        end = min(len(body), offset + ext_len)
        while offset + 4 <= end:
            ext_type, length = struct.unpack("!HH", body[offset : offset + 4])
            offset += 4
            data = body[offset : offset + length]
            offset += length
            if ext_type == 43 and len(data) == 2:
                info["selected_version"] = _tls_version(data)
    return info


def parse_tls(payload: bytes) -> dict | None:
    if len(payload) < 5:
        return None
    if payload[0] not in TLS_CONTENT_TYPES:
        return None
    if payload[1] != 0x03:
        return None

    result: dict = {
        "records": [],
        "client_hello": None,
        "server_hello": None,
        "alerts": [],
    }
    offset = 0
    parsed_any = False

    while offset + 5 <= len(payload):
        content_type = payload[offset]
        version = payload[offset + 1 : offset + 3]
        length = struct.unpack("!H", payload[offset + 3 : offset + 5])[0]
        partial = offset + 5 + length > len(payload)
        body = payload[offset + 5 : offset + 5 + length]
        result["records"].append(
            {
                "content_type": content_type,
                "content_type_name": TLS_CONTENT_TYPES.get(content_type, str(content_type)),
                "version": _tls_version(version),
                "length": length,
                "partial": partial,
            }
        )
        parsed_any = True

        if content_type == 22 and not partial:
            handshake_offset = 0
            while handshake_offset + 4 <= len(body):
                handshake_type = body[handshake_offset]
                handshake_length = int.from_bytes(
                    body[handshake_offset + 1 : handshake_offset + 4], "big"
                )
                handshake = body[
                    handshake_offset + 4 : handshake_offset + 4 + handshake_length
                ]
                if handshake_type == 1:
                    result["client_hello"] = _parse_client_hello(handshake)
                elif handshake_type == 2:
                    result["server_hello"] = _parse_server_hello(handshake)
                handshake_offset += 4 + handshake_length
        elif content_type == 21 and len(body) >= 2:
            result["alerts"].append(
                {
                    "level": TLS_ALERT_LEVELS.get(body[0], str(body[0])),
                    "description": TLS_ALERT_DESCRIPTIONS.get(
                        body[1], f"code {body[1]}"
                    ),
                }
            )

        if partial:
            break
        offset += 5 + length

    return result if parsed_any else None
