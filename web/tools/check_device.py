"""Opt-in read-only test of the embedded assets on one specified ESP32."""
import argparse
from http.client import HTTPConnection
from ipaddress import IPv4Address
from build_web import ROOT, resources


def get(ip, path, status, encoding="gzip", tag=None):
    connection = HTTPConnection(str(ip), 9000, timeout=7)
    try:
        headers = {"Accept-Encoding": encoding, "Connection": "close"}
        if tag:
            headers["If-None-Match"] = tag
        connection.request("GET", path, headers=headers)
        response = connection.getresponse()
        if response.status != status:
            raise ValueError(f"{path}: HTTP {response.status}, expected {status}")
        data = response.read(25601)
        if response.read(1) or len(data)>25600:
            raise ValueError("Unexpectedly large response")
        return response.headers, data
    finally:
        connection.close()


def run(ip, stage="4r"):
    for path, mime, digest, data in resources(ROOT/"web/src"):
        route = "/" if path == "index.html" else "/" + path
        h, received = get(ip, route, 200)
        for key, value in {"Content-Type": mime, "Content-Length": str(len(data)),
                           "Content-Encoding": "gzip", "Cache-Control": "no-cache",
                           "ETag": f'"{digest}"'}.items():
            if h.get(key) != value:
                raise ValueError(f"{route}: bad {key}")
        if received != data or h.get("Transfer-Encoding"):
            raise ValueError(f"{route}: unexpected data or framing")
        if get(ip, route, 304, tag=h["ETag"])[1]:
            raise ValueError("304 with body")
        print(route, len(data), "bytes and cache OK")
    get(ip, "/", 406, encoding="gzip;q=0")
    if stage == "4r":
        get(ip, "/api/scpi", 404)
        get(ip, "/api/status", 404)
    else:
        get(ip, "/api/scpi", 405)
        headers, _ = get(ip, "/api/status", 401)
        if headers.get("Cache-Control") != "no-store":
            raise ValueError("Cache policy")
    print("Encoding refusal and API boundary OK", stage)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("ip", type=IPv4Address)
    cli.add_argument("--stage", choices=("4r", "4s"), default="4r")
    args = cli.parse_args()
    run(args.ip, args.stage)
