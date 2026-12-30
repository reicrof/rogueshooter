"""Paired, headless Fieldwork runs. Run from the RogueShooter root via zig build bench-lua."""
import argparse
import csv
import math
import os
from pathlib import Path
import statistics
import struct
import subprocess
import tempfile
import time

# scenario, scale, warmup, measured ticks, separate per-tick comparisons
CASES = [
    ("duel", 2, 1800, 27000, 3600),
    ("hud", 2, 1800, 18000, 1800),
    ("squad", 16, 600, 9000, 1200),
    ("volley", 16, 600, 9000, 1200),
    ("queries", 1024, 150, 2400, 90),
    ("queries", 16384, 40, 480, 40),
    ("reuse", 1024, 150, 2400, 90),
    ("churn", 1024, 150, 1500, 90),
    ("reuse", 10000, 100, 900, 60),
    ("churn", 10000, 75, 600, 50),
    ("reuse", 50000, 35, 240, 20),
    ("churn", 50000, 30, 150, 15),
    ("batch", 50000, 100, 1200, 60),
]
SOAK = ("duel", 2, 1800, 216000, 0)
ENV = dict(os.environ, FW_TEST_OFFSCREEN="1", SDL_VIDEO_DRIVER="offscreen",
           SDL_AUDIO_DRIVER="dummy", DHOP="0")
SAMPLE = struct.Struct("=QQQQ")
METRICS = ["gameplay", "hud", "total", "gameplay_cpu"]


def run(binary, case, n, warm, count, path):
    args = [binary, case, str(n), str(warm), str(count), path]
    proc = subprocess.run(args, env=ENV, stdout=subprocess.PIPE, timeout=180, check=True)
    return proc.stdout.splitlines()


def verify(folder, case, n, count):
    native, script = (run(folder / lang, case, n, 0, count, "-") for lang in ("c", "lua"))
    if len(native) != count or len(script) != count:
        raise RuntimeError(f"{case} expected {count} snapshots, got {len(native)}, {len(script)}")
    for tick, (a, b) in enumerate(zip(native, script)):
        if a != b:
            raise RuntimeError(f"{case} {n} diverged at tick {tick}\nC {a}\nLua {b}")


def stats(times):
    times = sorted(times)
    result = dict(mean=sum(times) / len(times) / 1000, max=times[-1] / 1000,
                  late=sum(t * 60 > 1_000_000_000 for t in times))
    for label, quantile in (("p50", .5), ("p95", .95), ("p99", .99), ("p999", .999)):
        result[label] = times[math.ceil(quantile * len(times)) - 1] / 1000
    return result


def cpu_counters():
    if not Path("/proc/stat").exists():
        return None
    with open("/proc/stat") as f:
        parts = [int(v) for v in f.readline().split()[1:9]]
    return sum(parts), parts[3] + parts[4]


def busy_since(before):
    if not before:
        return None
    total, idle = cpu_counters()
    if total == before[0]:
        return None
    return round(100 * (1 - (idle - before[1]) / (total - before[0])), 1)


def pair(folder, spec, repeat, path, label):
    case, n, warm, count, checks = spec
    langs = ["c", "lua"] if repeat % 2 == 0 else ["lua", "c"]
    rows, states = [], []
    for lang in langs:
        before = cpu_counters()
        state, memory = run(folder / lang, case, n, warm, count, path)
        busy = busy_since(before)
        states.append(state)
        start, peak, end, cpu = map(int, memory.split())
        data = path.read_bytes()
        if len(data) != count * SAMPLE.size:
            raise RuntimeError("incomplete samples")
        samples = zip(*SAMPLE.iter_unpack(data))
        for metric, values in zip(METRICS, samples):
            if metric == "hud" and case != "hud":
                continue
            if metric == "gameplay_cpu" and case not in ("queries", "reuse", "churn", "batch"):
                continue
            if min(values) == 0:
                raise RuntimeError(f"invalid timer sample in {metric}")
            rows.append(dict(case=label, n=n, run=repeat+1, first=langs[0], lang=lang,
                             metric=metric, warmup=warm, count=count, verified=checks,
                             **stats(values), heap_start=start, heap_sampled_max=peak, heap_end=end,
                             process_us_per_tick=cpu/count/1000, machine_busy_pct=busy))
    if states[0] != states[1]:
        raise RuntimeError(f"{case} {n} final state mismatch\n{states}")
    return rows


def summarize(rows):
    def mid(records, field):
        return statistics.median(r[field] for r in records)

    print("Medians across paired runs in microseconds. Late counts intervals above 16.67 ms.")
    print("Case         N Metric           C p50    Lua p50      Delta      C p99    Lua p99  C late Lua late")
    for key in dict.fromkeys((r["case"], r["n"], r["metric"]) for r in rows):
        group = [r for r in rows if (r["case"], r["n"], r["metric"]) == key]
        c, lua = ([r for r in group if r["lang"] == l] for l in ("c", "lua"))
        delta = statistics.median(b["p50"] - a["p50"] for a, b in zip(c, lua))
        print(f"{key[0]:8} {key[1]:5} {key[2]:12} {mid(c,'p50'):9.3f} {mid(lua,'p50'):10.3f} "
              f"{delta:+10.3f} {mid(c,'p99'):10.3f} {mid(lua,'p99'):10.3f} "
              f"{sum(r['late'] for r in c):7d} {sum(r['late'] for r in lua):8d}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bin", type=Path, default=Path("build/bench"))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--rounds", type=int)
    parser.add_argument("--quick", action="store_true", help="short smoke test of every workload")
    parser.add_argument("--cpus", help="optional comma-separated CPU IDs for both builds on Linux")
    parser.add_argument("--wait-idle", action="store_true", help="allow up to 60s total waiting for CPU load below 50%%")
    args = parser.parse_args()
    if args.cpus:
        os.sched_setaffinity(0, {int(s) for s in args.cpus.split(",")})
    rounds = args.rounds if args.rounds is not None else (1 if args.quick else 6)
    if rounds < 1:
        parser.error("need at least one round")
    specs = CASES
    if args.quick:
        specs = [(case, n, min(5, warm), min(15, count), min(8, checks))
                 for case, n, warm, count, checks in specs]
    for case, n, _, _, checks in specs:
        verify(args.bin, case, n, checks)
    print(f"Matched {sum(s[-1] for s in specs):,} snapshots across {len(specs)} cases", flush=True)
    target = args.output or args.bin / ("quick.csv" if args.quick else "runs.csv")
    rows = []
    with tempfile.TemporaryDirectory(dir=args.bin) as tmp, target.open("w", newline="") as out:
        path = Path(tmp) / "times.bin"
        waits = 120 if args.wait_idle else 0

        def record(spec, repeat, label):
            nonlocal waits
            while waits:
                before = cpu_counters()
                time.sleep(.5)
                waits -= 1
                if (busy_since(before) or 0) < 50:
                    break
            result = pair(args.bin, spec, repeat, path, label)
            writer = csv.DictWriter(out, fieldnames=list(result[0]), lineterminator="\n")
            if not rows:
                writer.writeheader()
            rows.extend(result)
            writer.writerows(result)
            out.flush()
        for i in range(rounds):
            # Each consecutive pair of rounds reverses both orders.
            for spec in (specs if i % 2 == 0 else reversed(specs)):
                record(spec, i, spec[0])
            print(f"Completed paired round {i+1}/{rounds}", flush=True)
        if not args.quick:
            record(SOAK, 0, "soak")
            print("One simulated hour per implementation completed", flush=True)
    summarize(rows)
    print(f"Per-run samples summarized in {target}")


if __name__ == "__main__":
    main()
