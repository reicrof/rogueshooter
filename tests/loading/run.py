"""Alternate fresh, offscreen processes. Keep readback out of timed samples."""
import argparse
import csv
import math
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
GAMES = ("second-shift", "foundry")
FIELDS = ("device_ms", "join_ms", "display_ms", "init_ms", "submitted_ms", "complete_ms")
# Rows balance position and the preceding condition across sets of four rounds.
ORDER = ((0, 1, 3, 2), (1, 2, 0, 3), (2, 3, 1, 0), (3, 0, 2, 1))


def launch(binary, mode, *args):
    p = subprocess.run([binary, mode, *args], cwd=binary.parent, capture_output=True, text=True, timeout=60)
    if p.returncode:
        raise SystemExit(f"{binary} {mode} returned {p.returncode}\n{p.stderr}\n{p.stdout}")
    gpu = next(line for line in p.stderr.splitlines() if line.startswith("GPU "))
    times = next(line for line in p.stdout.splitlines() if line.startswith("TIMES "))
    instances = int(next(line for line in p.stdout.splitlines() if line.startswith("INSTANCES ")).split()[1])
    expected = {"startup-bench-stock": 2, "startup-bench-single": 1}.get(binary.name)
    if expected and instances != expected:
        raise SystemExit(f"{binary} created {instances} Vulkan instances, expected {expected}")
    return gpu, dict(zip(FIELDS, map(float, times.split()[1:]), strict=True), instances=instances)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--prefix", type=Path, default=ROOT / "zig-out")
    parser.add_argument("--stock-prefix", type=Path, default=ROOT / "zig-out/stock")
    parser.add_argument("--pairs", type=int, default=24)
    parser.add_argument("--compare-sdl", action="store_true", help="compare stock and single-pass binaries")
    args = parser.parse_args()
    if args.pairs < 1:
        parser.error("expected at least one pair")
    for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XAUTHORITY", "DBUS_SESSION_BUS_ADDRESS"):
        os.environ.pop(key, None)
    os.environ.update(FW_TEST_OFFSCREEN="1", SDL_VIDEO_DRIVER="offscreen", SDL_AUDIO_DRIVER="dummy", DHOP="0")
    with tempfile.TemporaryDirectory() as tmp, args.output.open("w") as out:
        for var in ("XDG_RUNTIME_DIR", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"):
            folder = Path(tmp) / var
            folder.mkdir(mode=0o700)
            os.environ[var] = str(folder)
        writer = csv.DictWriter(out, ("game", "pair", "mode", *FIELDS, "instances"), lineterminator="\n")
        writer.writeheader()
        for game in GAMES:
            variants = ("stock", "single") if args.compare_sdl else ("",)
            cases = {}
            for variant in variants:
                prefix = args.stock_prefix if variant == "stock" else args.prefix
                program = prefix.resolve() / "bin" / game / ("startup-bench-" + (variant or "single"))
                for mode in ("serial", "parallel"):
                    name = f"{variant}-{mode}" if variant else mode
                    cases[name] = (program, mode)
            gpu = first = None
            for name, args_for_test in cases.items():
                dest = Path(tmp) / f"{game}-{name}.rgba"
                adapter, _ = launch(*args_for_test, dest)
                if gpu and adapter != gpu:
                    raise SystemExit(f"adapter changed to {adapter}")
                gpu = adapter
                pixels = dest.read_bytes()
                if not pixels or (first is not None and pixels != first):
                    raise SystemExit(f"{game} frame mismatch for {name}")
                first = pixels
            print(game, gpu, "identical first frame", flush=True)
            for command in cases.values():
                launch(*command)
            samples = {name: [] for name in cases}
            names = list(cases)
            for i in range(args.pairs):
                order = ORDER[i % 4] if args.compare_sdl else ((0, 1) if i % 2 == 0 else (1, 0))
                for index in order:
                    name = names[index]
                    adapter, times = launch(*cases[name])
                    if adapter != gpu:
                        raise SystemExit(f"adapter changed to {adapter}")
                    writer.writerow(dict(game=game, pair=i + 1, mode=name, **times))
                    out.flush()
                    samples[name].append(times)
            for mode, trials in samples.items():
                print(game, mode, "median / p95 (ms)")
                for key in FIELDS:
                    values = sorted(row[key] for row in trials)
                    print(f"{key:<14} {statistics.median(values):8.3f} / {values[math.ceil(.95*len(values))-1]:8.3f}")
            print(flush=True)


if __name__ == "__main__":
    main()
