from __future__ import annotations

import unittest

from _helpers import GENERATED, META, PCAP, PCAPNG, ROOT

from radio_tools import synthetic
from radio_tools.pcap import CaptureError, capture_format, read_capture


class PcapReaderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        GENERATED.mkdir(parents=True, exist_ok=True)

    def test_pcap_and_pcapng_have_same_packets(self) -> None:
        pcap_packets = read_capture(PCAP)
        pcapng_packets = read_capture(PCAPNG)
        self.assertGreater(len(pcap_packets), 10)
        self.assertEqual(len(pcap_packets), len(pcapng_packets))
        self.assertEqual([p.index for p in pcap_packets], list(range(len(pcap_packets))))
        self.assertEqual([p.index for p in pcapng_packets], list(range(len(pcapng_packets))))

    def test_formats_and_linktype(self) -> None:
        self.assertEqual(capture_format(PCAP), "pcap")
        self.assertEqual(capture_format(PCAPNG), "pcapng")
        for packet in read_capture(PCAPNG):
            self.assertEqual(packet.linktype, 1)

    def test_timestamps_are_absolute(self) -> None:
        packets = read_capture(PCAPNG)
        self.assertAlmostEqual(packets[0].timestamp, synthetic.BASE_TS, places=3)
        self.assertAlmostEqual(
            packets[-1].timestamp, synthetic.BASE_TS + 4.650, places=3
        )
        timestamps = [packet.timestamp for packet in packets]
        self.assertEqual(timestamps, sorted(timestamps))

    def test_pcapng_has_synthetic_comments(self) -> None:
        packets = read_capture(PCAPNG)
        self.assertTrue(
            any(
                packet.comment and "SYNTHETIC" in packet.comment
                for packet in packets
            )
        )

    def test_big_endian_pcap(self) -> None:
        packets, _ = synthetic.build_scenario()
        path = GENERATED / "big_endian.pcap"
        synthetic.write_pcap(path, packets[:5], endian=">")
        read_back = read_capture(path)
        self.assertEqual(len(read_back), 5)
        self.assertEqual(capture_format(path), "pcap")
        self.assertAlmostEqual(
            read_back[0].timestamp, packets[0][0], places=5
        )

    def test_invalid_file_raises(self) -> None:
        path = GENERATED / "invalid.bin"
        path.write_bytes(b"XXXXXXXXXXXX")
        with self.assertRaises(CaptureError):
            read_capture(path)

    def test_sidecar_marks_synthetic(self) -> None:
        import json

        meta = json.loads(META.read_text(encoding="utf-8"))
        self.assertTrue(meta["synthetic"])
        self.assertIn("SYNTHETISCHE", meta["warning"])


if __name__ == "__main__":
    unittest.main()
