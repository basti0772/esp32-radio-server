import unittest
from playback_report import report


def sample(sec, event="progress", value=0):
    return dict(local_time=f"2026-01-01T00:00:{sec:02}+01:00", event=event,
                metrics="state=PLAYING" if event == "playback" else f"elapsed={value}")


class PlaybackReport(unittest.TestCase):
    def test_disconnect_and_timer(self):
        result = report([sample(0, "playback"), sample(1), sample(6, value=5),
                         sample(7, "playback"), sample(11, value=5),
                         sample(12, "player_disconnected"), sample(13, value=9)])
        self.assertEqual(result["longest_progress_seconds"], 5)
        self.assertEqual(result["timer_stops_or_resets"], 1)
        self.assertEqual(result["player_disconnected"], 1)

    def test_gap_breaks_continuity(self):
        result = report([sample(0, "playback"), sample(1), sample(30, "playback"),
                         sample(31, value=30), sample(51, value=50)])
        self.assertEqual(result["longest_progress_seconds"], 0)
        self.assertEqual(result["status_breaks"], 1)
        self.assertEqual(result["progress_gaps"], 1)
