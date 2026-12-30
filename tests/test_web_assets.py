"""Verify the generator without relying on a browser or Arduino installation."""
import contextlib
import gzip
import hashlib
import io
import json
from pathlib import Path
import re
import runpy
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
GEN = runpy.run_path(str(ROOT / "web/tools/build_web.py"))


class WebAssets(unittest.TestCase):
    def test_roundtrip(self):
        rows = list(GEN["resources"](ROOT / "web/src"))
        plan = json.loads((ROOT / "web/contract.json").read_text())
        self.assertLess(sum(len(row[3]) for row in rows), plan["budget"]["gzipBytes"])
        self.assertEqual({row[0] for row in rows}, {
            "index.html", "css/style.css", "js/app.js", "icons/cover.svg", "icons/radio.svg"})
        for path, mime, digest, data in rows:
            self.assertEqual(data[4:8], bytes(4))
            self.assertEqual(hashlib.sha256(data).hexdigest(), digest)
            self.assertEqual(gzip.decompress(data).decode(),
                             (ROOT / "web/src" / path).read_text(encoding="utf-8"))
            self.assertIn(mime.split(";")[0], ("text/html", "text/css", "text/javascript", "image/svg+xml"))

    def test_reproducible_arrays(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            a,b = Path(tmp)/"a", Path(tmp)/"b"
            for dest in a,b:
                GEN["build"](dest)
            for name in "WebAssets.cpp","WebAssets.h":
                self.assertEqual((a/name).read_bytes(), (b/name).read_bytes())
            source = (a/"WebAssets.cpp").read_text()
            arrays = re.findall(r"asset\d+\[\] PROGMEM = \{([^}]*)\}", source)
            rows = list(GEN["resources"](ROOT/"web/src"))
            self.assertEqual(len(arrays), len(rows))
            for array, (path, mime, digest, data) in zip(arrays, rows):
                self.assertEqual(bytes(map(int, re.findall(r"\d+", array))), data)
                self.assertIn(f'"/{path}", "{mime}"', source)
                self.assertIn(digest, source)

    def test_demo_boundary(self):
        for name in ("js/app.js","css/style.css","index.html"):
            source=(ROOT/"web/src"/name).read_text(encoding="utf-8")
            self.assertNotRegex(source, r"innerHTML|/api/|fetch\(|WebSocket|XMLHttpRequest|sendBeacon|localStorage|https://")
        server=(ROOT/"firmware/src/HttpServer.cpp").read_text(encoding="utf-8")
        self.assertNotIn("extractQueryParam",server)
        self.assertNotIn("respondWebPage",server)
        self.assertIn('pathOnly == "/cometd"',server)
        self.assertIn('pathOnly == "/jsonrpc.js"',server)
