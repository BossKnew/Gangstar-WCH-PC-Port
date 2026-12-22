"""Compare fixed-step Test-Port runs against a 1x control on the same timeline."""
import argparse
import csv
from pathlib import Path
from statistics import mean


def read(tag, fps):
    path = Path("build") / tag
    log = Path(f"{path}.log").read_text(errors="replace")
    with Path(f"{path}.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    assert f"step Hz={fps}" in log and "simulated clock=1" in log, tag
    assert len(rows) >= 2720 * (fps // 30), tag
    assert f"complete frames={len(rows)} " in log and "unsupported=0" in log, tag
    assert all(int(r["frame"]) == i for i, r in enumerate(rows)), tag
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("control")
    parser.add_argument("extended", nargs="+")
    parser.add_argument("--fps", type=int, choices=(30, 60), default=30)
    args = parser.parse_args()
    start = 470 * (args.fps // 30)
    original = read(args.control, args.fps)
    keys = ("game_dt_ms", "world_ms", "physics_steps", "body_x", "body_y", "driving")
    driving = sum(int(r["driving"]) for r in original[start:])
    if args.fps == 30:
        assert driving, "The 30 Hz control did not enter a vehicle"
    baseline = mean(int(r["scene_triangles"]) for r in original[start:])
    print(f"{args.control}: {driving} driving frames, {baseline:.1f} triangles/frame")
    for tag in args.extended:
        trial = read(tag, args.fps)
        assert len(trial) == len(original), tag
        for i, (before, after) in enumerate(zip(original, trial)):
            for key in keys:
                assert before[key] == after[key], (tag, i, key, before[key], after[key])
        triangles = mean(int(r["scene_triangles"]) for r in trial[start:])
        assert triangles > baseline, (tag, triangles, baseline)
        print(f"{tag}: clocks, physics, position and vehicle state match, {triangles:.1f} triangles/frame")


if __name__ == "__main__":
    main()
