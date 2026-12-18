from __future__ import annotations

import unittest

from _helpers import PCAPNG

from radio_tools import decode
from radio_tools.pcap import read_capture


def _l3_packets():
    for packet in read_capture(PCAPNG):
        frame = decode.decode_ethernet(packet.data)
        if not frame:
            continue
        if frame.ethertype == decode.ETHERTYPE_IPV4:
            ip = decode.decode_ipv4(frame.payload)
        elif frame.ethertype == decode.ETHERTYPE_IPV6:
            ip = decode.decode_ipv6(frame.payload)
        else:
            continue
        if ip:
            yield packet, frame, ip


class DecodeTests(unittest.TestCase):
    def test_dhcp_sequence(self) -> None:
        messages = []
        for _packet, _frame, ip in _l3_packets():
            if ip.protocol != 17:
                continue
            udp = decode.decode_udp(ip.payload)
            if not udp or 67 not in (udp.sport, udp.dport):
                continue
            dhcp = decode.parse_dhcp(udp.payload)
            if dhcp:
                messages.append(dhcp)
        self.assertEqual(
            [message["message_type"] for message in messages],
            ["DISCOVER", "OFFER", "REQUEST", "ACK"],
        )
        self.assertEqual(messages[0]["client_mac"], "02:00:00:00:00:01")
        self.assertEqual(messages[0]["hostname"], "squeezebox-radio-synthetic")
        self.assertEqual(messages[3]["yiaddr"], "192.0.2.100")
        self.assertEqual(messages[1]["subnet_mask"], "255.255.255.0")
        self.assertEqual(messages[1]["dns_servers"], ["192.0.2.1"])

    def test_dns_queries_and_answers(self) -> None:
        queries = []
        responses = []
        for _packet, _frame, ip in _l3_packets():
            if ip.protocol != 17:
                continue
            udp = decode.decode_udp(ip.payload)
            if not udp or 53 not in (udp.sport, udp.dport):
                continue
            dns = decode.parse_dns(udp.payload)
            if dns:
                (responses if dns["is_response"] else queries).append(dns)
        names = {query["questions"][0]["name"] for query in queries}
        self.assertEqual(
            names,
            {
                "radio.example.test",
                "stream.example.test",
                "missing.example.test",
                "time.example.test",
                "timeout.example.test",
                "tlsfail.example.test",
            },
        )
        nxdomain = [
            response
            for response in responses
            if response["questions"][0]["name"] == "missing.example.test"
        ]
        self.assertEqual(nxdomain[0]["rcode"], 3)
        radio = [
            response
            for response in responses
            if response["questions"][0]["name"] == "radio.example.test"
        ]
        self.assertEqual(radio[0]["answers"][0]["value"], "198.51.100.10")

    def test_http_requests_and_responses(self) -> None:
        requests = []
        responses = []
        for _packet, _frame, ip in _l3_packets():
            if ip.protocol != 6:
                continue
            tcp = decode.decode_tcp(ip.payload)
            if not tcp or not tcp.payload:
                continue
            http = decode.parse_http(tcp.payload)
            if not http:
                continue
            if http["kind"] == "request":
                requests.append(http)
            else:
                responses.append(http)
        self.assertEqual([request["method"] for request in requests], ["GET", "GET"])
        self.assertEqual(
            [request["host"] for request in requests],
            ["radio.example.test", "radio.example.test"],
        )
        self.assertEqual([request["target"] for request in requests], ["/nowplaying", "/missing"])
        self.assertEqual([response["status"] for response in responses], [200, 404])

    def test_tls_metadata(self) -> None:
        client_hellos = []
        server_hellos = []
        alerts = []
        for _packet, _frame, ip in _l3_packets():
            if ip.protocol != 6:
                continue
            tcp = decode.decode_tcp(ip.payload)
            if not tcp or not tcp.payload:
                continue
            tls = decode.parse_tls(tcp.payload)
            if not tls:
                continue
            if tls["client_hello"]:
                client_hellos.append(tls["client_hello"])
            if tls["server_hello"]:
                server_hellos.append(tls["server_hello"])
            alerts.extend(tls["alerts"])
        self.assertEqual(len(client_hellos), 2)
        self.assertEqual(
            {hello.get("sni") for hello in client_hellos},
            {"stream.example.test", "tlsfail.example.test"},
        )
        self.assertTrue(all("h2" in hello.get("alpn", []) for hello in client_hellos))
        self.assertEqual(len(server_hellos), 1)
        self.assertEqual(server_hellos[0]["cipher_suite"], "0x002f")
        self.assertEqual(alerts[0]["description"], "handshake_failure")

    def test_tcp_flags_helper(self) -> None:
        self.assertEqual(decode.tcp_flags(0x02), "SYN")
        self.assertEqual(decode.tcp_flags(0x12), "SYN,ACK")
        self.assertEqual(decode.tcp_flags(0x00), "-")


if __name__ == "__main__":
    unittest.main()
