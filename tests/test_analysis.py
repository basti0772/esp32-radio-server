from __future__ import annotations

import unittest

from _helpers import PCAP, PCAPNG

from radio_tools.analyze import analysis_json, analyze_file, render_markdown
from radio_tools.pcap import read_capture


class AnalysisTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.analysis = analyze_file(PCAPNG)

    def test_synthetic_marker(self) -> None:
        self.assertTrue(self.analysis["synthetic"])

    def test_summary_counts(self) -> None:
        summary = self.analysis["summary"]
        self.assertEqual(summary["dhcp_messages"], 4)
        self.assertEqual(summary["dns_events"], 6)
        self.assertEqual(summary["tcp_flows"], 6)
        self.assertEqual(summary["tcp_established"], 4)
        self.assertEqual(summary["tcp_refused"], 1)
        self.assertEqual(summary["tcp_timeout"], 1)
        self.assertEqual(summary["http_events"], 4)
        self.assertEqual(summary["tls_events"], 4)
        self.assertEqual(summary["findings"], 5)

    def test_tcp_states_and_orientation(self) -> None:
        states = {flow["state"] for flow in self.analysis["tcp"]}
        self.assertIn("aufgebaut / beendet", states)
        self.assertIn("abgelehnt (RST)", states)
        self.assertIn("keine Antwort (Timeout?)", states)
        http_flow = next(
            flow
            for flow in self.analysis["tcp"]
            if flow["server"]["port"] == 80
        )
        self.assertEqual(http_flow["client"]["ip"], "192.0.2.100")
        self.assertEqual(http_flow["server"]["ip"], "198.51.100.10")

    def test_dns_result_attached(self) -> None:
        nxdomain = next(
            event
            for event in self.analysis["dns"]
            if event["questions"][0]["name"] == "missing.example.test"
        )
        self.assertEqual(nxdomain["response"]["rcode"], 3)
        self.assertEqual(
            nxdomain["response"]["rcode_name"], "NXDOMAIN"
        )

    def test_servers_and_hostnames(self) -> None:
        servers = {
            (server["ip"], server["port"], server["protocol"]): server
            for server in self.analysis["servers"]
        }
        self.assertIn(("198.51.100.10", 80, "TCP"), servers)
        self.assertIn(("198.51.100.20", 443, "TCP"), servers)
        self.assertIn(("203.0.113.50", 9000, "TCP"), servers)
        self.assertNotIn(("192.0.2.100", 50000, "UDP"), servers)
        self.assertIn(
            "radio.example.test", servers[("198.51.100.10", 80, "TCP")]["hostnames"]
        )
        self.assertIn(
            "stream.example.test", servers[("198.51.100.20", 443, "TCP")]["hostnames"]
        )

    def test_findings(self) -> None:
        text = "\n".join(self.analysis["findings"])
        self.assertIn("NXDOMAIN", text)
        self.assertIn("abgelehnt (RST)", text)
        self.assertIn("Timeout", text)
        self.assertIn("HTTP 404", text)
        self.assertIn("TLS-Alert", text)

    def test_pcap_and_pcapng_equivalent(self) -> None:
        from_pcap = analyze_file(PCAP)
        self.assertEqual(
            from_pcap["summary"]["tcp_flows"],
            self.analysis["summary"]["tcp_flows"],
        )
        self.assertEqual(
            from_pcap["summary"]["dns_events"],
            self.analysis["summary"]["dns_events"],
        )

    def test_markdown_structure(self) -> None:
        report = render_markdown(self.analysis)
        for heading in [
            "## 2. DHCP",
            "## 3. DNS",
            "## 4. TCP-Verbindungen",
            "## 5. UDP-Flows",
            "## 6. HTTP",
            "## 7. TLS-Metadaten",
            "## 8. Angesprochene Server",
            "## 9. Auffälligkeiten",
            "SYNTHETISCHE TESTDATEN",
        ]:
            self.assertIn(heading, report)

    def test_redaction_removes_addresses(self) -> None:
        report = render_markdown(self.analysis, redact=True)
        self.assertNotIn("192.0.2.", report)
        self.assertNotIn("198.51.100.", report)
        self.assertIn("ip-001", report)
        json_text = analysis_json(self.analysis, redact=True)
        self.assertNotIn("192.0.2.", json_text)
        self.assertNotIn("02:00:00:00:00:01", json_text)

    def test_all_addresses_are_reserved(self) -> None:
        import ipaddress

        allowed = [
            ipaddress.ip_network("192.0.2.0/24"),
            ipaddress.ip_network("198.51.100.0/24"),
            ipaddress.ip_network("203.0.113.0/24"),
        ]
        for packet in read_capture(PCAPNG):
            from radio_tools import decode

            frame = decode.decode_ethernet(packet.data)
            if not frame:
                continue
            if frame.ethertype == decode.ETHERTYPE_IPV4:
                ip = decode.decode_ipv4(frame.payload)
            else:
                continue
            if not ip or ip.src == "0.0.0.0":
                continue
            if ip.dst == "255.255.255.255":
                continue
            for address in (ip.src, ip.dst):
                parsed = ipaddress.ip_address(address)
                self.assertTrue(
                    any(parsed in network for network in allowed),
                    f"{address} liegt nicht in einem Dokumentationsnetz",
                )


if __name__ == "__main__":
    unittest.main()
