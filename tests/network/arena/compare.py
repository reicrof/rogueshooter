#!/usr/bin/env python3
"""Compare prebuilt Relay releases on Linux loopback. Run from the repo root.

    python3 tests/network/arena/compare.py old/relay new/relay --repeat 2
    python3 tests/network/arena/compare.py new/relay --cases 1024 delay100
    python3 tests/network/arena/compare.py new/relay --variants baseline boost distant both --cases 512 1024

Each match runs a server and eight clients in one process, eight more in
another. Delay cases route only the second process through a UDP proxy.
Each direction adds half the target RTT with independent ±4 ms jitter,
dropping 2% of datagrams at random after the first second. The optional
join100 case applies 100 ms RTT and 2% loss from startup with 1,024 props.
join_max_ms includes connection setup through complete prop coverage.
sync_max_ms starts at the first usable focus snapshot. The optional
outage case instead blocks both directions from 2 to 8 seconds of a
16-second match and checks that all eight clients recover fresh state.
Host QUIC rates are per player across all 16. Initial rates cover setup
through the first second or until all players join, whichever is later.
The remaining rates start there. QUIC counters refresh every 100 ms, so
initial rates are approximate averages. Proxy rates are UDP payload
bytes entering the proxy per delayed player, before drops. Both proxy and
process CPU measurements exclude the first two and last one seconds.
100% CPU means one core. updates_s averages each process's first client.
Gap columns average two p95 values, each pooled across eight clients.
Read and decode timings average the per-process percentiles for individual
received snapshots. The CSV also includes per-process freshness metrics.
Motion cases run separately to keep the observer out of ordinary timings.
"""
import argparse
from contextlib import ExitStack
import csv
import heapq
import itertools
import os
from pathlib import Path
import random
import secrets
import select
import socket
from statistics import mean
import subprocess
import tempfile
import time

import play


IP = "127.0.0.1"
CASES = ("24", "256", "512", "1024", "delay30", "delay100", "motion512", "motion1024")
VARIANTS = {
    "baseline": ("--no-join-boost", "--no-distant"),
    "boost": ("--no-distant",),
    "distant": ("--no-join-boost",),
    "both": (),
}
COLUMNS = ("initial_down_Bps", "initial_up_Bps", "down_Bps", "up_Bps", "sync_max_ms",
           "updates_s", "near_gap_ms", "far_gap_ms", "server_p95_ms", "host_cpu_pct", "join_cpu_pct",
           "proxy_down_Bps", "proxy_up_Bps", "predicted_us", "predicted_near_p95_mm", "resumed", "ready")


class Proxy:
    """Give each joining client a distinct upstream source port."""

    def __init__(self, stack, port, rtt, seed, loss_start=1):
        self.stack = stack
        self.server = (IP, port)
        self.front = self.bind(port + 1)
        self.rtt = rtt
        self.loss_start = loss_start
        self.rng = random.Random(seed)
        self.upstream = {}
        self.clients = {}
        self.pending = []
        self.order = itertools.count()
        self.stats = {f"proxy_{d}_{k}": 0 for d in ("down", "up") for k in ("bytes", "packets", "drops")}

    def bind(self, port):
        sock = self.stack.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
        sock.bind((IP, port))
        return sock

    def pump(self, start, seconds):
        now = time.monotonic()
        while self.pending and self.pending[0][0] <= now:
            _, _, sock, address, data = heapq.heappop(self.pending)
            sock.sendto(data, address)
        timeout = min(.005, self.pending[0][0] - now) if self.pending else .005
        ready, _, _ = select.select([self.front, *self.clients], [], [], timeout)
        for sock in ready:
            data, address = sock.recvfrom(65535)
            now = time.monotonic()
            if sock is self.front:
                if address not in self.upstream:
                    upstream = self.bind(0)
                    self.upstream[address] = upstream
                    self.clients[upstream] = address
                dest, target, direction = self.upstream[address], self.server, "up"
            else:
                dest, target, direction = self.front, self.clients[sock], "down"
            elapsed = now - start
            if self.rtt:
                drop = elapsed > self.loss_start and self.rng.random() < .02
            else:
                drop = 2 <= elapsed < 8
            if 2 <= elapsed < seconds - 1:
                self.stats[f"proxy_{direction}_bytes"] += len(data)
                self.stats[f"proxy_{direction}_packets"] += 1
                self.stats[f"proxy_{direction}_drops"] += int(drop)
            if drop:
                continue
            if self.rtt:
                delay = (self.rtt / 2 + self.rng.uniform(-4, 4)) / 1000
                heapq.heappush(self.pending, (now + delay, next(self.order), dest, target, data))
            else:
                dest.sendto(data, target)

    def report(self, seconds):
        if len(self.clients) != 8:
            raise RuntimeError(f"Expected eight delayed clients, saw {len(self.clients)}")
        for d in ("down", "up"):
            self.stats[f"proxy_{d}_Bps"] = self.stats.pop(f"proxy_{d}_bytes") / (8 * (seconds - 3))
        return self.stats


def cpu_seconds(process):
    # Linux /proc fields 14 and 15, after the parenthesized command name.
    fields = Path(f"/proc/{process.pid}/stat").read_text().rsplit(")", 1)[1].split()
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")


def measure(processes, proxy, seconds):
    start = time.monotonic()
    samples = []
    while True:
        codes = [p.poll() for p in processes]
        if any(codes) or None not in codes:
            break
        elapsed = time.monotonic() - start
        if elapsed > seconds + 5:
            raise RuntimeError("Match timed out")
        if len(samples) < 2 and elapsed >= (2, seconds - 1)[len(samples)]:
            if 0 in codes:
                raise RuntimeError("Match ended before the CPU measurement completed")
            samples.append((elapsed, *(cpu_seconds(p) for p in processes)))
        if proxy:
            proxy.pump(start, seconds)
        else:
            time.sleep(.005)
    if any(codes) or len(samples) != 2:
        raise RuntimeError(f"Match failed, exit codes {codes}")
    (t0, h0, j0), (t1, h1, j1) = samples
    return {"host_cpu_pct": 100 * (h1 - h0) / (t1 - t0), "join_cpu_pct": 100 * (j1 - j0) / (t1 - t0)}


def parse(logs, case):
    def values(lines, prefix):
        for line in lines:
            if line.startswith(prefix):
                return dict(part.split("=", 1) for part in line.split() if "=" in part)
        raise RuntimeError(f"Missing {prefix.strip()} report")

    host, join = logs
    traffic = values(host, "traffic ")
    server = values(host, "server_ms ")
    coverage = [values(log, "freshness initial_") for log in logs]
    durations = [float(c["initial_sync_max_ms"]) for c in coverage]
    if min(durations) < 0:
        raise RuntimeError("At least one client never received the initial world")
    row = {
        "down_Bps": float(traffic["down_Bps_per_peer"]),
        "up_Bps": float(traffic["up_Bps_per_peer"]),
        "server_p95_ms": float(server["p95"]),
        "server_p99_ms": float(server["p99"]),
        "overruns": int(server["over"]),
        "sync_max_ms": max(durations),
    }
    # Older builds discard the warmup window.
    joins = [float(c["join_max_ms"]) for c in coverage if "join_max_ms" in c]
    row["join_max_ms"] = max(joins) if len(joins) == len(coverage) else None
    row["startup_server_p95_ms"] = (float(values(host, "startup_server_ms ")["p95"])
                                    if any(line.startswith("startup_server_ms ") for line in host) else None)
    for field in ("initial_seconds", "initial_down_Bps_per_peer", "initial_up_Bps_per_peer"):
        row[field.removesuffix("_per_peer")] = float(traffic[field]) if field in traffic else None
    delivery = values(host, "delivery ") if any(line.startswith("delivery ") for line in host) else {}
    for field in ("peers", "accepted", "rejected", "superseded", "handed_off", "confirmed",
                  "expired", "unmatched", "outstanding", "oldest_ticks", "shots", "fallback"):
        row[field] = int(delivery[field]) if delivery else None
    if delivery and row["accepted"] != row["confirmed"] + row["expired"] + row["outstanding"]:
        raise RuntimeError("Inconsistent delivery counters")
    for label, log in zip(("host", "join"), logs):
        row[f"{label}_updates_s"] = float(values(log, "freshness prop_")["prop_updates_per_second"])
        for group in ("near", "far"):
            group_stats = values(log, f"freshness group={group} ")
            row[f"{label}_{group}_gap_ms"] = float(group_stats["p95_gap_ms"])
            row[f"{label}_{group}_updates_s"] = float(group_stats["updates_per_prop_s"])
    for field in ("updates_s", "near_gap_ms", "far_gap_ms", "near_updates_s", "far_updates_s"):
        row[field] = mean(row[f"{side}_{field}"] for side in ("host", "join"))
    # Older builds only print server_ms. Leave absent per-stage timings blank.
    for stage, sides in (("publish", [host]), ("read", logs), ("decode", logs)):
        reports = []
        if any(line.startswith(f"{stage}_ms ") for line in host):
            reports = [values(log, f"{stage}_ms ") for log in sides]
            if any(int(r["count"]) == 0 for r in reports):
                raise RuntimeError(f"No {stage} timing samples")
        for percentile in ("p50", "p95"):
            row[f"{stage}_{percentile}_ms"] = mean(float(r[percentile]) for r in reports) if reports else None
    motion = case.startswith("motion")
    for mode in ("linear", "predicted"):
        row[f"{mode}_us"] = float(values(host, "motion_cost ")[f"{mode}_us"]) if motion else None
        for group in ("near", "far"):
            prefix = f"motion mode={mode} group={group} "
            row[f"{mode}_{group}_p95_mm"] = float(values(host, prefix)["p95_mm"]) if motion else None
    if case == "outage":
        recovery = values(join, "recovery ")
        row.update(resumed=int(recovery["resumed"]), ready=int(recovery["ready"]))
        if row["resumed"] != 8 or row["ready"] != 8:
            raise RuntimeError(f"Expected eight clients to resume with fresh state, got {recovery}")
    return row


def trial(binary, case, port, seconds, seed, private, folder, host_flags=()):
    rtt = int(case[5:]) if case.startswith("delay") else 0
    motion = case.startswith("motion")
    if case == "join100":
        rtt = 100
        props = "1024"
    elif rtt or case == "outage":
        props = "256"
    else:
        props = case.removeprefix("motion")
    proxied = rtt > 0 or case == "outage"
    token = secrets.token_hex(8)
    logs = [folder / "host.log", folder / "join.log"]

    def launch(lane):
        endpoint = port + 1 if lane and proxied else port
        args = [binary, "join" if lane else "host", str(lane), IP, IP, str(endpoint),
                token, "--cert", private / "cert.pem", "--headless", "--auto", "--seconds", str(seconds),
                "--props", props]
        if not lane:
            args.extend(["--key", private / "key.pem", *host_flags])
        if motion:
            args.append("--motion-report")
        with logs[lane].open("w") as log:
            proc = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT)
        # ExitStack runs callbacks in reverse order, including on Ctrl-C.
        stack.callback(proc.wait)
        stack.callback(proc.kill)
        return proc

    with ExitStack() as stack:
        proxy = Proxy(stack, port, rtt, seed, 0 if case == "join100" else 1) if proxied else None
        host = launch(0)
        deadline = time.monotonic() + 5
        while "hosting " not in logs[0].read_text():
            if host.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError("Host startup failed")
            time.sleep(.01)
        join = launch(1)
        row = measure((host, join), proxy, seconds)
        row.update(parse([log.read_text().splitlines() for log in logs], case))
        row.update({f"proxy_{d}_{k}": None for d in ("down", "up") for k in ("Bps", "packets", "drops")})
        if proxy:
            row.update(proxy.report(seconds))
        return row


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("binaries", nargs="+", type=Path)
    parser.add_argument("--out", type=Path, help="fresh output directory for summary.csv and raw logs")
    parser.add_argument("--seconds", type=int, default=8)
    parser.add_argument("--repeat", type=int, default=1, help="reverse binary and variant order on alternate runs")
    parser.add_argument("--variants", nargs="+", choices=VARIANTS,
                        help="compare host settings for join boost and distant scheduling (omit for older builds)")
    parser.add_argument("--cases", nargs="+", choices=(*CASES, "outage", "join100"), default=CASES,
                        help="default: all except outage and join100")
    parser.add_argument("--port", type=int, default=24510, help="first UDP port, reserving two per match")
    args = parser.parse_args()
    builds = list(itertools.product(args.binaries, args.variants or [None]))
    count = args.repeat * len(args.cases) * len(builds)
    if args.seconds < 5 or args.repeat < 1 or args.port < 1 or args.port + 2 * count > 65536:
        parser.error("need at least 5 seconds, one repeat and a valid UDP port range")
    if not Path("/proc/self/stat").is_file():
        parser.error("Linux /proc is required for process CPU measurements")
    for binary in args.binaries:
        if not binary.is_file() or not os.access(binary, os.X_OK):
            parser.error(f"missing executable: {binary}")
    if args.out:
        args.out.mkdir(parents=True, exist_ok=True)
    else:
        play.OUT.mkdir(parents=True, exist_ok=True)
        args.out = Path(tempfile.mkdtemp(prefix="compare-", dir=play.OUT))
    print(f"Logging to {args.out}", flush=True)
    port = args.port
    with (args.out / "summary.csv").open("x", newline="") as stream, tempfile.TemporaryDirectory() as tmp:
        play.certificate(None, None, Path(tmp), True, IP)
        writer = None
        print("match", *COLUMNS)
        for rep in range(args.repeat):
            order = builds[::-1] if rep % 2 else builds
            for case in args.cases:
                seconds = 16 if case == "outage" else args.seconds
                for binary, variant in order:
                    suffix = f"-{variant}" if variant else ""
                    folder = args.out / f"{port}-{binary.name}{suffix}-{case}"
                    folder.mkdir()
                    row = dict(binary=str(binary), variant=variant, case=case, repeat=rep + 1, port=port,
                               seconds=seconds, resumed=None, ready=None)
                    try:
                        row.update(trial(binary.resolve(), case, port, seconds, 513 + rep, Path(tmp), folder,
                                         VARIANTS[variant] if variant else ()))
                    except (RuntimeError, KeyError, OSError) as exc:
                        raise SystemExit(f"{exc}, see {folder}") from exc
                    if writer is None:
                        writer = csv.DictWriter(stream, list(row))
                        writer.writeheader()
                    writer.writerow(row)
                    stream.flush()
                    print(folder.name, *(f"{row[c]:.3f}" if row[c] is not None else "-" for c in COLUMNS),
                          flush=True)
                    port += 2


if __name__ == "__main__":
    main()
