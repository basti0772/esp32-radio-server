"""Leser für klassische pcap- und pcapng-Dateien – nur Standardbibliothek.

Unterstützt:
- pcap (Mikrosekunden und Nanosekunden, little/big endian)
- pcapng (mehrere Sections, mehrere Interfaces, little/big endian)
- Linktypen werden nur durchgereicht; die Auswertung versteht Ethernet (1)
  und Raw IP (101).

Bewusste Grenzen:
- Die Datei wird vollständig in den Speicher gelesen. Für die hier erwarteten
  Größen (wenige Minuten Radio-Verkehr) ist das unkritisch.
- Keine TCP-Reassemblierung, keine Entschlüsselung.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Iterator

PCAPNG_MAGIC = b"\x0a\x0d\x0d\x0a"

# Rohbytes der ersten vier Bytes -> (Endianness, Teiler für Sekundenbruchteile)
PCAP_MAGIC = {
    b"\xd4\xc3\xb2\xa1": ("<", 1_000_000),
    b"\xa1\xb2\xc3\xd4": (">", 1_000_000),
    b"\x4d\x3c\xb2\xa1": ("<", 1_000_000_000),
    b"\xa1\xb2\x3c\x4d": (">", 1_000_000_000),
}


class CaptureError(Exception):
    """Die Datei ist kein unterstützter oder ein beschädigter Mitschnitt."""


@dataclass(frozen=True)
class Packet:
    index: int
    timestamp: float
    linktype: int
    data: bytes
    interface_id: int = 0
    comment: str | None = None


def capture_format(path: str | Path) -> str:
    """Liefert ``pcap`` oder ``pcapng`` anhand der Magic Bytes."""
    raw = Path(path).read_bytes()
    if len(raw) < 4:
        raise CaptureError("Datei ist leer oder zu kurz.")
    if raw[:4] == PCAPNG_MAGIC:
        return "pcapng"
    if raw[:4] in PCAP_MAGIC:
        return "pcap"
    raise CaptureError(
        "Unbekanntes Format. Erwartet wird pcap oder pcapng "
        f"(erste Bytes: {raw[:4].hex()})."
    )


def iter_capture(path: str | Path) -> Iterator[Packet]:
    """Liest einen Mitschnitt und liefert Pakete in Dateireihenfolge."""
    raw = Path(path).read_bytes()
    if len(raw) < 4:
        raise CaptureError("Datei ist leer oder zu kurz.")
    head = raw[:4]
    if head == PCAPNG_MAGIC:
        yield from _iter_pcapng(raw)
        return
    if head in PCAP_MAGIC:
        yield from _iter_pcap(raw)
        return
    raise CaptureError(
        "Unbekanntes Format. Erwartet wird pcap oder pcapng "
        f"(erste Bytes: {head.hex()})."
    )


def read_capture(path: str | Path) -> list[Packet]:
    """Bequemlichkeitsfunktion für kleine Dateien und Tests."""
    return list(iter_capture(path))


def _iter_pcap(raw: bytes) -> Iterator[Packet]:
    endian, divisor = PCAP_MAGIC[raw[:4]]
    if len(raw) < 24:
        raise CaptureError("pcap-Kopf ist unvollständig.")
    version_major, version_minor, _tz, _sig, _snaplen, linktype = struct.unpack(
        endian + "HHIIII", raw[4:24]
    )
    if (version_major, version_minor) != (2, 4):
        raise CaptureError(
            f"Unerwartete pcap-Version {version_major}.{version_minor}."
        )

    offset = 24
    index = 0
    while offset < len(raw):
        if len(raw) - offset < 16:
            if any(raw[offset:]):
                raise CaptureError(f"Abgeschnittener Paketkopf bei Offset {offset}.")
            break
        ts_sec, ts_frac, incl_len, _orig_len = struct.unpack(
            endian + "IIII", raw[offset : offset + 16]
        )
        offset += 16
        if incl_len > len(raw) - offset:
            raise CaptureError(
                f"Paket {index} ist abgeschnitten (benötigt {incl_len} Bytes)."
            )
        data = raw[offset : offset + incl_len]
        offset += incl_len
        yield Packet(
            index=index,
            timestamp=ts_sec + ts_frac / divisor,
            linktype=linktype,
            data=data,
        )
        index += 1


def _parse_options(blob: bytes, endian: str) -> dict[int, list[bytes]]:
    options: dict[int, list[bytes]] = {}
    offset = 0
    while offset + 4 <= len(blob):
        code, length = struct.unpack(endian + "HH", blob[offset : offset + 4])
        offset += 4
        if code == 0:
            break
        value = blob[offset : offset + length]
        offset += (length + 3) & ~3
        if offset > len(blob):
            break
        options.setdefault(code, []).append(value)
    return options


def _iter_pcapng(raw: bytes) -> Iterator[Packet]:
    offset = 0
    endian: str | None = None
    interfaces: list[tuple[int, float]] = []
    index = 0

    while offset < len(raw):
        if len(raw) - offset < 12:
            if any(raw[offset:]):
                raise CaptureError(f"Abgeschnittener Block bei Offset {offset}.")
            break

        is_shb = raw[offset : offset + 4] == PCAPNG_MAGIC
        if is_shb:
            bom = raw[offset + 8 : offset + 12]
            if bom == b"\x4d\x3c\x2b\x1a":
                endian = "<"
            elif bom == b"\x1a\x2b\x3c\x4d":
                endian = ">"
            else:
                raise CaptureError(
                    f"Ungültige pcapng-Byte-Order bei Offset {offset}: {bom.hex()}"
                )
            interfaces = []

        if endian is None:
            raise CaptureError("pcapng-Datei beginnt nicht mit einem Section Header.")

        total_length = struct.unpack_from(endian + "I", raw, offset + 4)[0]
        if total_length < 12 or total_length % 4 != 0:
            raise CaptureError(
                f"Ungültige Blocklänge {total_length} bei Offset {offset}."
            )
        if offset + total_length > len(raw):
            raise CaptureError(
                f"Block bei Offset {offset} ist abgeschnitten "
                f"({total_length} Bytes angekündigt)."
            )
        trailer = struct.unpack_from(endian + "I", raw, offset + total_length - 4)[0]
        if trailer != total_length:
            raise CaptureError(
                f"Blocklänge und Abschlusslänge stimmen bei Offset {offset} nicht überein."
            )

        block_type = struct.unpack_from(endian + "I", raw, offset)[0]
        body = raw[offset + 8 : offset + total_length - 4]

        if is_shb:
            # BOM (4) + Major (2) + Minor (2) + Section Length (8)
            if len(body) < 16:
                raise CaptureError(f"Section Header bei Offset {offset} ist zu kurz.")
            major, minor = struct.unpack_from(endian + "HH", body, 4)
            if (major, minor) != (1, 0):
                raise CaptureError(f"Unerwartete pcapng-Version {major}.{minor}.")
            # Section-Optionen werden derzeit nicht benötigt.
        elif block_type == 1:  # Interface Description Block
            if len(body) < 8:
                raise CaptureError(f"IDB bei Offset {offset} ist zu kurz.")
            linktype, _reserved, _snaplen = struct.unpack_from(
                endian + "HHI", body, 0
            )
            tsresol = 6
            opts = _parse_options(body[8:], endian)
            if 9 in opts and opts[9]:
                tsresol = opts[9][0][0]
            if tsresol & 0x80:
                resolution = 2.0 ** -(tsresol & 0x7F)
            else:
                resolution = 10.0 ** (-tsresol)
            interfaces.append((linktype, resolution))
        elif block_type == 6:  # Enhanced Packet Block
            if len(body) < 20:
                raise CaptureError(f"EPB bei Offset {offset} ist zu kurz.")
            iface_id, ts_high, ts_low, cap_len, orig_len = struct.unpack_from(
                endian + "IIIII", body, 0
            )
            if iface_id >= len(interfaces):
                raise CaptureError(
                    f"EPB verweist auf unbekanntes Interface {iface_id}."
                )
            packet_end = 20 + cap_len
            if packet_end > len(body):
                raise CaptureError(f"EPB-Paketdaten bei Offset {offset} sind zu kurz.")
            data = body[20:packet_end]
            option_start = 20 + ((cap_len + 3) & ~3)
            opts = _parse_options(body[option_start:], endian)
            comment = None
            if 1 in opts and opts[1]:
                comment = opts[1][0].decode("utf-8", "replace")
            linktype, resolution = interfaces[iface_id]
            ticks = (ts_high << 32) | ts_low
            yield Packet(
                index=index,
                timestamp=ticks * resolution,
                linktype=linktype,
                data=data,
                interface_id=iface_id,
                comment=comment,
            )
            index += 1
        elif block_type == 3:  # Simple Packet Block
            if len(body) < 4:
                raise CaptureError(f"SPB bei Offset {offset} ist zu kurz.")
            orig_len = struct.unpack_from(endian + "I", body, 0)[0]
            data = body[4:]
            if interfaces:
                linktype = interfaces[0][0]
            else:
                linktype = 1
            yield Packet(
                index=index,
                timestamp=0.0,
                linktype=linktype,
                data=data[:orig_len] if orig_len else data,
            )
            index += 1
        elif block_type == 2:  # veralteter Packet Block
            if len(body) < 20:
                raise CaptureError(f"Packet Block bei Offset {offset} ist zu kurz.")
            iface_id, _drops, ts_high, ts_low, cap_len, orig_len = struct.unpack_from(
                endian + "HHIIII", body, 0
            )
            if iface_id >= len(interfaces):
                raise CaptureError(
                    f"Packet Block verweist auf unbekanntes Interface {iface_id}."
                )
            packet_end = 20 + cap_len
            data = body[20:packet_end]
            linktype, resolution = interfaces[iface_id]
            ticks = (ts_high << 32) | ts_low
            yield Packet(
                index=index,
                timestamp=ticks * resolution,
                linktype=linktype,
                data=data,
                interface_id=iface_id,
            )
            index += 1
        # Andere Blocktypen werden übersprungen.

        offset += total_length
