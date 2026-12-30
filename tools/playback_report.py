"""Evaluate the passive radio monitor across daily files without contacting devices."""
import argparse
import csv
from collections import Counter
from datetime import datetime
from pathlib import Path


def report(rows):
    counts = Counter()
    last_status = previous = start = None
    playing = False
    longest = 0
    worst_loop = 0
    first = last = None
    for row in rows:
        try:
            when = datetime.fromisoformat(row["local_time"])
            event = row["event"]
            metrics = dict(x.split("=", 1) for x in row["metrics"].split() if "=" in x)
        except (ValueError, KeyError, TypeError, AttributeError):
            continue  # possible unfinished final line
        first = first or when
        last = when
        counts[event] += 1
        if event == "loop_gap":
            worst_loop = max(worst_loop, int(metrics["ms"]))
        if event in {"monitor_started", "monitor_stopped", "usb_unavailable", "usb_silent",
                     "boot", "wifi_lost", "wifi_disconnected", "player_disconnected",
                     "stream_disconnected", "proxy_stall", "resume_attempt", "slim_rx_idle"}:
            playing = False
            previous = start = None
        if event == "playback":
            if last_status and not 0 <= (when - last_status).total_seconds() <= 8:
                counts["status_breaks"] += 1
                previous = start = None
            last_status = when
            playing = metrics.get("state") == "PLAYING"
            if not playing:
                previous = start = None
        if event != "progress" or not playing:
            continue
        elapsed = int(metrics["elapsed"])
        if previous:
            gap = (when - previous[0]).total_seconds()
            if not 0 < gap <= 15:
                counts["progress_gaps"] += 1
                start = None
            elif elapsed <= previous[1]:
                counts["timer_stops_or_resets"] += 1
                start = None
        start = start or when
        previous = (when, elapsed)
        longest = max(longest, (when - start).total_seconds())
    return dict(first=first, last=last, longest_progress_seconds=int(longest),
                max_logged_loop_ms=worst_loop or None,
                **{k: counts[k] for k in ("player_disconnected", "wifi_disconnected",
                   "slim_failed", "slim_rx_idle", "resume_attempt", "status_breaks",
                   "progress", "progress_gaps", "timer_stops_or_resets")})


def read_logs(paths):
    for path in sorted(paths):
        with path.open(encoding="utf-8-sig", newline="") as source:
            yield from csv.DictReader(source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("files", nargs="+", type=Path)
    for name, value in report(read_logs(parser.parse_args().files)).items():
        print(name, value)
