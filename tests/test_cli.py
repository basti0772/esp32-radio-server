from __future__ import annotations

import json
import subprocess
import sys
import unittest

from _helpers import GENERATED, PCAPNG, ROOT


class CliTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        GENERATED.mkdir(parents=True, exist_ok=True)

    def _run(self, *args: str) -> subprocess.CompletedProcess:
        return subprocess.run(
            [sys.executable, *args],
            cwd=ROOT,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=120,
        )

    def test_analyze_cli_writes_reports(self) -> None:
        md = GENERATED / "cli_report.md"
        js = GENERATED / "cli_report.json"
        result = self._run(
            "tools/analyze_pcap.py",
            str(PCAPNG),
            "--md",
            str(md),
            "--json-out",
            str(js),
            "--redact",
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(md.exists())
        self.assertTrue(js.exists())
        text = md.read_text(encoding="utf-8")
        self.assertIn("SYNTHETISCHE TESTDATEN", text)
        self.assertNotIn("192.0.2.", text)
        data = json.loads(js.read_text(encoding="utf-8"))
        self.assertTrue(data["synthetic"])
        self.assertEqual(data["summary"]["tcp_flows"], 6)

    def test_make_testdata_cli(self) -> None:
        outdir = GENERATED / "cli_fixtures"
        result = self._run(
            "tools/make_testdata.py",
            "--outdir",
            str(outdir),
            "--force",
            "--json",
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        paths = json.loads(result.stdout)
        self.assertTrue((outdir / "synthetic_radio_session.pcap").exists())
        self.assertTrue((outdir / "synthetic_radio_session.pcapng").exists())
        self.assertEqual(paths["pcapng"], str(outdir / "synthetic_radio_session.pcapng"))

    def test_env_check_cli(self) -> None:
        result = self._run("tools/env_check.py", "--json", "--no-adapters")
        self.assertEqual(result.returncode, 0, result.stderr)
        data = json.loads(result.stdout)
        self.assertIn("checks", data)
        names = {check["name"] for check in data["checks"]}
        self.assertIn("Python", names)
        self.assertIn("Npcap", names)


if __name__ == "__main__":
    unittest.main()
