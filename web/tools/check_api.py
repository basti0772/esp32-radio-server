"""Opt-in 4s checks on a single paired ESP32. No player mutations."""
import argparse
import getpass
import json
import re
import time
import warnings
from http.client import HTTPConnection
from ipaddress import IPv4Address
from pathlib import Path


def run(ip, token):
    if not re.fullmatch("[0-9a-f]{64}", token):
        raise ValueError("Expected USB pairing value")
    origin = f"http://{ip}:9000"
    fields = json.loads((Path(__file__).resolve().parents[1] / "contract.json")
                        .read_text(encoding="utf-8"))["statusFields"]

    def check(method, path, status, body=None, source=origin, auth=True):
        time.sleep(1.05)
        headers = {"Connection": "close"}
        if source:
            headers["Origin"] = source
        if auth:
            headers["Authorization"] = "Bearer " + token
        if body is not None:
            headers["Content-Type"] = "text/plain; charset=utf-8"
        conn = HTTPConnection(str(ip), 9000, timeout=6)
        try:
            conn.request(method, path, body=body, headers=headers)
            response = conn.getresponse()
            data = response.read(4097)
            if response.status != status:
                raise ValueError(f"{path}: HTTP {response.status}, expected {status}")
            if response.getheader("Cache-Control") != "no-store" or len(data) > 4096:
                raise ValueError("Invalid cache policy or reply length")
            return data
        finally:
            conn.close()

    def status():
        obj = json.loads(check("GET", "/api/status", 200, source=None))
        if set(obj) != set(fields) or obj["album"] is not None:
            raise ValueError("Status contract")
        return obj

    before = status()
    check("GET", "/api/status", 401, auth=False)
    check("GET", "/api/status", 403, source="null")
    check("GET", "/api/scpi", 405)
    check("POST", "/api/scpi", 403, "PLAY:STAT?", source=None)
    check("POST", "/api/scpi", 403, "PLAY:STAT?", source="https://example.invalid")
    check("POST", "/api/scpi", 403, "SYST:HEAP?")
    check("POST", "/api/scpi", 400, "PLAY:STAT?\nPLAY:STAT?")
    check("POST", "/api/scpi", 413, "A" * 256)
    for route in ["/cometd", "/jsonrpc.js"]:
        check("POST", route, 403, "{}", auth=False)
    state = check("POST", "/api/scpi", 200, "PLAY:STAT?").decode("ascii")
    after = status()
    if state != after["state"]:
        raise ValueError("State changed during check")
    print("Contract, origin, authorization, legacy routes and SCPI query OK")
    print("Connected", before["connected"], after["connected"],
          "state", before["state"], after["state"],
          "volume unchanged", before["volume"] == after["volume"])


if __name__ == "__main__":
    warnings.simplefilter("error", getpass.GetPassWarning)
    cli = argparse.ArgumentParser()
    cli.add_argument("ip", type=IPv4Address)
    run(cli.parse_args().ip, getpass.getpass("USB pairing value: "))
