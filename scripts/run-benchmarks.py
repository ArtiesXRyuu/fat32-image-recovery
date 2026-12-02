"""Run synthetic Release benchmarks with one warm-up plus three samples."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys
import tempfile
import time

for folder in ("fat32", "directory", "recovery", "carving", "support"):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests" / folder))

from recovery_fixtures import ids, outfile, recover
from sparse_fat32 import fixture

MIB = 1024 * 1024


def summary(samples, total_bytes):
    elapsed = sorted(samples)
    median = statistics.median(elapsed)
    return {"processed_bytes": total_bytes, "min_ms": elapsed[0] / 1e6,
            "median_ms": median / 1e6, "max_ms": elapsed[-1] / 1e6,
            "median_mib_per_second": total_bytes / MIB * 1e9 / median if total_bytes and median else None}


def measure(args, root, name, clusters, payload):
    folder = root / name
    folder.mkdir()
    image = folder / "benchmark.img"
    data, scan = fixture(image, clusters, payload)
    run = subprocess.run([str(args.runner)], cwd=folder, capture_output=True, text=True, check=True, timeout=200)
    raw = {}
    peak_bytes = None
    for line in run.stdout.splitlines():
        metric, size, nanos = line.split(",")
        if metric == "peak-working-set":
            peak_bytes = int(size) or None
            continue
        count, times = raw.setdefault(metric, (int(size), []))
        assert int(size) == count
        times.append(int(nanos))
    assert len(raw) == 8 and all(len(times) == 3 for _, times in raw.values())
    result = {metric: summary(times, size) for metric, (size, times) in raw.items()}
    assert result["signature-scan"]["processed_bytes"] == scan
    candidates = ids(args.program, image)
    assert len(candidates) == 1
    timings = []
    expected = hashlib.sha256(payload).digest()
    for attempt in range(4):
        output = folder / f"export-{attempt}"
        output.mkdir()
        begin = time.perf_counter_ns()
        response = recover(args.program, image, candidates[0], output)
        elapsed = time.perf_counter_ns() - begin
        assert response.returncode == 0 and not response.stderr, response.stderr
        actual = outfile(output, candidates[0]).read_bytes()
        assert actual == payload and hashlib.sha256(actual).digest() == expected
        if attempt:
            timings.append(elapsed)
    result["cli-recovery"] = summary(timings, len(payload))
    return {"file_bytes": image.stat().st_size, "scan_region_bytes": scan, "data_offset": data,
            "runner_peak_working_set_bytes": peak_bytes, "measurements": result}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner", type=Path, required=True)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    args.runner = args.runner.resolve()
    args.program = args.program.resolve()
    a_mib = bytes(range(256)) * (MIB // 256)
    environments = {"os": platform.platform(), "cpu": os.environ.get("PROCESSOR_IDENTIFIER", platform.processor()),
                    "repetitions": 3, "warmups": 1, "input": "synthetic sparse regular file"}
    results = {}
    with tempfile.TemporaryDirectory(prefix="part09-bench-", dir=args.work) as parent:
        for name, clusters, payload in (("small", 65525, b"Small fixture"),
                                        ("32MiB", 65536, a_mib),
                                        ("128MiB", 262144, a_mib), ("256MiB", 524288, a_mib)):
            results[name] = measure(args, Path(parent), name, clusters, payload)
    print(json.dumps({"environment": environments, "fixtures": results}, indent=2))


if __name__ == "__main__":
    main()
