#!/usr/bin/env python3
"""Build Relay on both machines, then launch the pair from Linux on a trusted LAN."""
import argparse
import io
import ipaddress
from pathlib import Path
import re
import secrets
import shlex
import subprocess as sp
import tarfile
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "build/network/arena"


def stage(ssh):
    sp.run(["make", "-j2", "all", "test"], cwd=HERE, check=True)
    files = io.BytesIO()
    with tarfile.open(fileobj=files, mode="w:gz") as archive:
        for file in ("world.h", "wire.h", "session.h", "motion.h", "render.h", "media.h",
                     "main.cpp", "precision.cpp", "unit.cpp", "Makefile"):
            archive.add(HERE / file, arcname=file)
        for file in ("game_time.h", "random.h", "random.c"):
            archive.add(ROOT.parent / "Fieldwork/src/fieldwork" / file, arcname="fieldwork/" + file)
    # Extract into a fresh private folder. No remote checkout is required.
    build = """set -eu
export PATH=/opt/homebrew/bin:$PATH
work=$(mktemp -d /tmp/relay149.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
tar -xzf -
make -j2 FW=. OUT=out all test >&2
trap - EXIT
echo "$work"
"""
    return sp.check_output(ssh + [build], input=files.getvalue()).decode().strip()


def pair(ssh, remote, local_ip, mac_ip, host, port, mode, seconds, capture):
    local_host = host == "linux"
    tag = "precision" if mode == "precision" else "relay"
    token = secrets.token_hex(8)
    logs = [OUT / f"{mode}-{host}-{name}.log" for name in ("linux", "neo")]

    def command(mac):
        role = "host" if mac != local_host else "join"
        ips = [mac_ip, local_ip] if mac else [local_ip, mac_ip]
        args = [role, *ips, str(port)]
        if mode != "precision":
            args.insert(1, str(int(mac)))
            args.append(token)
            if mac:
                args.append("--watch-stdin")
            if mode != "play":
                args.extend(["--auto", "--seconds", str(seconds)])
                if mode == "bench":
                    args.append("--headless")
                if capture and mode == "smoke":
                    args.extend(["--capture", "neo.ppm" if mac else str(OUT / "linux.ppm")])
        if not mac:
            return [str(OUT / tag), *args]
        return ssh + ["cd " + shlex.quote(remote) + " && exec " + shlex.join(["./out/" + tag, *args])]

    print(f"{mode} / {host} hosting on port {port}", flush=True)
    processes = {}
    try:
        for mac in (not local_host, local_host):
            with logs[mac].open("w") as log:
                processes[mac] = sp.Popen(command(mac), stdin=sp.PIPE if mac else sp.DEVNULL, stdout=log, stderr=sp.STDOUT)
            if len(processes) == 1:
                deadline = time.monotonic() + 15
                ready = "READY" if mode == "precision" else "hosting UDP"
                while ready not in logs[mac].read_text():
                    if processes[mac].poll() is not None or time.monotonic() > deadline:
                        raise RuntimeError(f"host startup failed, see {logs[mac]}")
                    time.sleep(.05)
        if mode == "play":
            print("Close either game window to end the pair. Press Ctrl-C here to stop.", flush=True)
            while all(p.poll() is None for p in processes.values()):
                time.sleep(.3)
            if any(p.poll() not in (None, 0) for p in processes.values()):
                raise RuntimeError(f"check game logs in {OUT}")
        else:
            codes = [p.wait(timeout=seconds + 20) for p in processes.values()]
            for file in logs:
                print(file.name, file.read_text().strip().splitlines()[-1], flush=True)
            if any(codes):
                raise RuntimeError(f"failed {codes}, check logs in {OUT}")
            if capture and mode == "smoke":
                with (OUT / "neo.ppm").open("wb") as dest:
                    sp.run(ssh + ["cat " + shlex.quote(remote + "/neo.ppm")], stdout=dest, check=True)
    finally:
        for p in processes.values():
            if p.stdin:
                p.stdin.close()
            if p.poll() is None:
                if p.stdin:
                    try:
                        p.wait(timeout=3)
                        continue
                    except sp.TimeoutExpired:
                        pass
                p.terminate()
                p.wait(timeout=8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mac", default="charles@neo.local")
    parser.add_argument("--host", choices=("linux", "neo"), default="linux")
    parser.add_argument("--port", type=int, default=41490)
    parser.add_argument("--mode", choices=("play", "smoke", "bench", "precision", "check"), default="play")
    parser.add_argument("--seconds", type=int, default=45)
    parser.add_argument("--capture", action="store_true", help="save test frames from both graphics checks")
    args = parser.parse_args()
    if not 1024 <= args.port <= 65530 or not 4 <= args.seconds <= 3600:
        parser.error("invalid port or duration")
    ssh = ["ssh", "-T", "-oBatchMode=yes", "-oStrictHostKeyChecking=yes", "-oConnectTimeout=8",
           "-oServerAliveInterval=5", "-oServerAliveCountMax=3", "--", args.mac]
    local, _, mac, _ = sp.check_output(ssh + ['echo "$SSH_CONNECTION"'], text=True).split()
    for ip in (local, mac):
        if not ipaddress.IPv4Address(ip).is_private:
            parser.error("use private LAN addresses")
    remote = stage(ssh)
    if not re.fullmatch(r"/tmp/relay149\.[A-Za-z0-9]{8}", remote):
        raise RuntimeError(f"unexpected staging path {remote!r}")
    try:
        if args.mode == "check":
            for i, (host, mode) in enumerate([("neo", "precision"), ("neo", "bench"), ("linux", "bench")]):
                pair(ssh, remote, local, mac, host, args.port+i, mode, args.seconds, False)
        else:
            pair(ssh, remote, local, mac, args.host, args.port, args.mode, args.seconds, args.capture)
    finally:
        sp.run(ssh + ["rm -rf -- " + shlex.quote(remote)], check=True)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
