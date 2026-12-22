"""Quantify pacing for a benchmark tag or a game CSV. All stalls count."""
import csv
import json
import math
from pathlib import Path
import statistics
import sys


def load(path):
    with path.open() as f:
        data = list(csv.DictReader(f))
    if len(data) < 2 or any(int(r["frame"]) != i for i, r in enumerate(data)):
        raise ValueError(f"Incomplete or out-of-order data in {path}")
    return data


def percentile(values, q):
    return round(sorted(values)[int((len(values) - 1) * q + .5)], 4)


def measure(rows, gpu, start, end):
    if not 1 <= start < end <= len(rows):
        raise ValueError(f"Choose 1 <= start < end <= {len(rows)}")
    data = rows[start:end]
    times = [float(r["interval_ms"]) for r in data]
    present = [float(r.get("present_interval_ms") or r["interval_ms"]) for r in data]
    work = [float(r["work_ms"]) for r in data]
    rt = [float(r["gpu_ms"]) for r in gpu[start:end]]
    n = math.ceil(len(times) * .01)
    tail = statistics.mean(sorted(times, reverse=True)[:n])
    return dict(
        present_fps=round(1000 / statistics.mean(present), 4),
        present_low1_fps=round(1000 / statistics.mean(sorted(present, reverse=True)[:n]), 4),
        present_p99_ms=percentile(present, .99),
        present_max_ms=max(present),
        driving_frames=sum(int(r.get("driving", 0)) for r in data),
        low1_fps=round(1000 / tail, 4),
        slowest_frames=n,
        slowest_mean_ms=round(tail, 4),
        first=start, last=end - 1, count=len(data), seconds=round(sum(times) / 1000, 4),
        fps=round(1000 / statistics.mean(times), 4),
        p50_ms=percentile(times, .5), p95_ms=percentile(times, .95),
        p99_ms=percentile(times, .99), max_ms=max(times),
        over35=sum(t > 35 for t in times), over40=sum(t > 40 for t in times),
        over50=sum(t > 50 for t in times),
        work_p99_ms=percentile(work, .99), work_max_ms=max(work),
        gpu_median_ms=percentile(rt, .5) if rt else None,
        gpu_p99_ms=percentile(rt, .99) if rt else None,
        gpu_max_ms=max(rt, default=None),
        captures=sum(int(r["capture"]) for r in data),
        distinct_scene_triangles=len({r["scene_triangles"] for r in data}),
        empty=sum(int(r["scene_draws"]) == 0 for r in data))


def main():
    if len(sys.argv) < 2:
        sys.exit("Usage: measure.py <build tag | path.csv> [start:end ...]")
    tag = sys.argv[1]
    read_only = tag.lower().endswith(".csv")
    path = Path(tag) if read_only else Path("build") / f"{tag}.csv"
    rows = load(path)
    gpu_path = path.with_name(path.stem + "-gpu.csv")
    gpu = []
    if gpu_path.exists() or not read_only:
        gpu = load(gpu_path)
        if len(gpu) != len(rows):
            raise ValueError("GPU timestamps do not match frame data")
    result = {}
    for interval in sys.argv[2:] or ("1:",):
        start, end = interval.split(":")
        result[interval] = measure(rows, gpu, int(start), int(end or len(rows)))
    out = json.dumps(result, indent=2)
    if not read_only:
        path.with_name(path.stem + "-metrics.json").write_text(out + "\n")
    print(out)


if __name__ == "__main__":
    try:
        main()
    except (KeyError, OSError, ValueError, ZeroDivisionError) as e:
        sys.exit(f"Frame analysis failed: {e}")
