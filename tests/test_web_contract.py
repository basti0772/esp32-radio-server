"""Offline checks of the proposed contract, not device/API tests."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
PLAN = json.loads((WEB / "contract.json").read_text(encoding="utf-8"))


class WebPlan(unittest.TestCase):
    def test_targets(self):
        local, pages = (PLAN["targets"][name] for name in ("local", "pages"))
        self.assertEqual(local, {"sources": ["src"], "apiBase": "/api"})
        self.assertEqual(pages["sources"], ["src", "github"])
        self.assertEqual(pages["origin"], "https://basti0772.github.io")
        for path in ["src/js", "src/css", "src/icons", "github", "tools"]:
            self.assertTrue((WEB / path).is_dir())

    def test_api_boundary(self):
        routes = PLAN["routes"]
        keys = {(r["method"], r["path"]) for r in routes}
        self.assertEqual(len(keys), len(routes))
        self.assertEqual({path for method, path in keys if method == "POST"},
                         {"/api/scpi", "/api/radiobrowser"})
        self.assertIn(("GET", "/api/status"), keys)
        self.assertNotIn(("GET", "/api/scpi"), keys)
        for route in routes:
            self.assertIn(route["method"], ("GET", "POST"))
            self.assertRegex(route["path"], r"^/api/[a-z]+$")
            self.assertEqual(route["auth"], "bearer")

    def test_commands_match_existing_parser(self):
        parser = (ROOT / "firmware/src/ScpiCommands.cpp").read_text(encoding="utf-8")
        allowed = PLAN["commands"]
        self.assertEqual(set(allowed), {
            "PLAY:START", "PLAY:STOP", "PLAY:VOL", "PLAY:VOL?", "PLAY:STAT?",
            "PLAY:CONN?", "NET:IP?", "STAT:SEL", "STAT:FAV:ADD", "STAT:FAV:DEL"})
        for key, arg in allowed.items():
            self.assertIn('"' + key + '"', parser)
            expected = "stationId" if key.startswith("STAT:") else (
                "volume" if key == "PLAY:VOL" else "none")
            self.assertEqual(arg, expected)

    def test_limits_match_device(self):
        cfg = (ROOT / "firmware/include/Config.h").read_text(encoding="utf-8")
        http = (ROOT / "firmware/src/HttpServer.h").read_text(encoding="utf-8")
        def constant(source, key):
            return int(re.search(rf"\b{key}\s*=\s*(\d+)", source).group(1))
        self.assertEqual(PLAN["port"], constant(cfg, "kHttpPort"))
        limits = PLAN["limits"]
        self.assertLess(limits["commandBytes"], constant(cfg, "kScpiLineCap"))
        self.assertLessEqual(limits["requestBytes"], constant(http, "kRequestCap"))
        self.assertEqual(limits["clientInFlight"], 1)
        self.assertLessEqual(limits["pageSize"], 10)

    def test_roadmap(self):
        roadmap = (ROOT / "ROADMAP.md").read_text(encoding="utf-8")
        stages = re.findall(r"^### 4([q-z]) – ", roadmap, re.MULTILINE)
        self.assertEqual(stages, list("qrstuvwxy"))
        self.assertIn("### 4t – Firmware verschlanken und Speicher optimieren", roadmap)
        self.assertIn("### 4v – Dynamische Ringpuffer und PSRAM-Unterstützung", roadmap)
        self.assertEqual(PLAN["pollMs"]["status"], 3000)
        self.assertEqual(PLAN["pollMs"]["info"], 15000)
