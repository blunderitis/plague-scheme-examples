"""Replay two Linux Release builds and compare matching framebuffer samples."""
import argparse
import collections
import csv
import math
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

NAMES = ("bridge", "poster", "island", "track")
SAMPLES = 120


def run(exe, replay, work, label):
    work.mkdir()
    env = dict(os.environ, LD_PRELOAD=str(replay), SDL_VIDEODRIVER="offscreen",
               LIBGL_ALWAYS_SOFTWARE="1", OPENBLAS_NUM_THREADS="1", OMP_NUM_THREADS="1")
    result = subprocess.run([exe], cwd=work, env=env, text=True, capture_output=True,
                            timeout=180)
    if result.returncode:
        raise RuntimeError(f"{exe.name}: {result.stderr}")
    rows = collections.defaultdict(list)
    for line in result.stdout.splitlines():
        scene, i, update, frame = line.split(",")
        if int(i) != len(rows[scene]) or not 0 < int(update) <= int(frame):
            raise ValueError(f"invalid sample {line}")
        rows[scene].append((int(update)/1e6, int(frame)/1e6))
    if set(rows) != set(NAMES) or any(len(v) != SAMPLES for v in rows.values()):
        raise ValueError(f"incomplete replay from {exe}")
    print(f"{label} ({exe.name})", result.stderr.strip(), flush=True)
    return rows


def check_frames(a, b):
    worst = 0
    for scene in NAMES:
        previous_x = previous_y = None
        for i in (24, 143):
            name = f"{scene}-{i}.rgb"
            x, y = (root.joinpath(name).read_bytes() for root in (a, b))
            if len(x) != 880*540*3 or len(y) != len(x) or x == previous_x or y == previous_y:
                raise ValueError(f"incomplete or stationary replay in {name}")
            previous_x, previous_y = x, y
            if x == y:
                continue
            different = sum(x[j:j+3] != y[j:j+3] for j in range(0,len(x),3))
            if different > 0.001 * 880 * 540:
                raise ValueError(f"{name}: {different} pixels differ")
            worst = max(worst, different)
    return worst


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("first", "second", "replay"):
        parser.add_argument(key, type=lambda s: Path(s).resolve(strict=True))
    parser.add_argument("--labels", nargs=2, default=("Scheme", "Rust"),
                        metavar=("FIRST", "SECOND"), help="implementation names for the timing table")
    parser.add_argument("--rounds", type=int, default=3)
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("rounds must be positive")
    data = collections.defaultdict(list)
    with tempfile.TemporaryDirectory() as tmp:
        for i in range(args.rounds):
            pair = [(0, args.first), (1, args.second)]
            if i % 2:
                pair.reverse()
            base = Path(tmp)/str(i)
            base.mkdir()
            for index, exe in pair:
                for scene, values in run(exe, args.replay, base/str(index), args.labels[index]).items():
                    data[index, scene].extend(values)
            print("largest pixel mismatch in this pair:",
                  check_frames(base/"0", base/"1"), flush=True)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("scene", "implementation", "frames", "update_p50_ms", "update_p95_ms",
                     "frame_p50_ms", "frame_p95_ms"))
    for scene in NAMES:
        for index, lang in enumerate(args.labels):
            values = data[index, scene]
            stats = []
            for series in zip(*values):
                stats.extend([statistics.median(series), sorted(series)[math.ceil(.95*len(series))-1]])
            writer.writerow((scene, lang, len(values), *(f"{n:.4f}" for n in stats)))


if __name__ == "__main__":
    main()
