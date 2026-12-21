#!/usr/bin/env python3
"""Run two eight-client Relay processes on a trusted LAN or local loopback."""
import argparse
import io
import ipaddress
import os
from pathlib import Path
import re
import secrets
import shlex
import subprocess as sp
import tarfile
import tempfile
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "build/network/arena"


def stage(ssh, profile=False):
    extra = ["benchmarks"] if profile else []
    if "ENGINE" in os.environ:
        engine = Path(os.environ["ENGINE"]).resolve()
    else:
        engine = Path(sp.check_output(["make", "-s", "engine-path"], cwd=HERE, text=True).strip())
    sp.run(["make", "-j3", f"ENGINE={engine}", f"OUT={OUT}", "all", "test", *extra], cwd=HERE, check=True)
    if not ssh:
        return None
    files = io.BytesIO()
    with tarfile.open(fileobj=files, mode="w:gz") as archive:
        for file in ("world.h", "props.h", "props.cpp", "precision.h", "session.h", "motion.h", "motion_report.h", "render.h", "media.h",
                     "bridge.h", "bridge.c", "lz4_report.h", "lz4_report.c",
                     "main.cpp", "precision.cpp", "unit.cpp", "server_tests.cpp", "stress.cpp", "render_stress.cpp", "Makefile"):
            archive.add(HERE / file, arcname=file)
        for file in ("Makefile", "network.mk"):
            archive.add(engine / file, arcname="Fieldwork/" + file)
        for folder in ("src/fieldwork", "vendor/qu3e", "vendor/recastnavigation", "vendor/cgltf",
                       "vendor/dhop", "vendor/picoquic", "vendor/picotls"):
            for path in (engine / folder).rglob("*"):
                if path.suffix in (".h", ".hpp", ".inc", ".inl", ".c", ".cpp") and path.is_file():
                    archive.add(path, arcname="Fieldwork/" + str(path.relative_to(engine)))
    # Extract into a fresh private folder. No remote checkout is required.
    build = f"""set -eu
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
work=$(mktemp -d /tmp/relay149.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
tar -xzf -
make -j4 ENGINE=Fieldwork OUT=out all test {" ".join(extra)} >&2
trap - EXIT
echo "$work"
"""
    return sp.check_output(ssh + [build], input=files.getvalue()).decode().strip()


def certificate(ssh, remote, local, local_host, host_ip):
    # Create the key on the host. Only the public certificate travels over SSH.
    req = ["req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes",
           "-days", "1", "-subj", f"/CN={host_ip}", "-addext", f"subjectAltName=IP:{host_ip}",
           "-keyout", "key.pem", "-out", "cert.pem"]
    cert = local / "cert.pem"
    if local_host:
        sp.run(["openssl", *req], cwd=local, check=True)
        if ssh:
            sp.run(ssh + [f"cd {remote} && umask 077 && cat > cert.pem"], input=cert.read_bytes(), check=True)
    else:
        issue = f"""set -eu
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
cd {remote}
umask 077
"$(brew --prefix openssl@3)/bin/openssl" {shlex.join(req)}
cat cert.pem
"""
        cert.write_bytes(sp.check_output(ssh + [issue]))


def pair(ssh, remote, local_ip, mac_ip, host, port, mode, seconds, capture, props=24, flags=()):
    local_host = host == "linux"
    tag = "precision" if mode == "precision" else "relay"
    token = secrets.token_hex(8)
    label = mode if props == 24 else f"{mode}-{props}"
    if "--round-robin" in flags:
        label += "-round-robin"
    if "--fixed-radius" in flags:
        label += "-fixed"
    if "--no-prediction" in flags:
        label += "-linear"
    names = ("linux", "neo") if ssh else ("local-host", "local-client")
    logs = [OUT / f"{label}-{host}-{name}.log" for name in names]
    private = tempfile.TemporaryDirectory(prefix="relay149.")

    def command(mac):
        role = "host" if mac != local_host else "join"
        ips = [mac_ip, local_ip] if mac else [local_ip, mac_ip]
        args = [role, *ips, str(port)]
        if mode != "precision":
            args.insert(1, str(int(mac)))
            folder = Path(".") if mac and ssh else Path(private.name)
            args.extend([token, "--cert", str(folder / "cert.pem"), "--props", str(props), *flags])
            if role == "host":
                args.extend(["--key", str(folder / "key.pem")])
            if mac and ssh:
                args.append("--watch-stdin")
            if mode != "play":
                args.extend(["--auto", "--seconds", str(seconds)])
                if mode == "bench":
                    args.append("--headless")
                if mode == "load":
                    args.append("--offscreen")
                if capture and mode == "smoke":
                    args.extend(["--capture", "neo.ppm" if mac else str(OUT / "linux.ppm")])
        if not mac or not ssh:
            return [str(OUT / tag), *args]
        # A remote CoreAudio device can stall an unattended window until
        # the host startup deadline. Interactive play keeps native audio.
        prefix = ["env", "SDL_AUDIO_DRIVER=dummy"] if mode == "smoke" else []
        return ssh + ["cd " + shlex.quote(remote) + " && exec " + shlex.join([*prefix, "./out/" + tag, *args])]

    print(f"{label} / {host} hosting on port {port}", flush=True)
    processes = {}
    try:
        if mode != "precision":
            certificate(ssh, remote, Path(private.name), local_host, local_ip if local_host else mac_ip)
        for mac in (not local_host, local_host):
            with logs[mac].open("w") as log:
                processes[mac] = sp.Popen(command(mac), stdin=sp.PIPE if mac else sp.DEVNULL, stdout=log, stderr=sp.STDOUT)
            if len(processes) == 1:
                deadline = time.monotonic() + 15
                ready = "READY" if mode == "precision" else "hosting "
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
            try:
                codes = [p.wait(timeout=seconds + 20) for p in processes.values()]
            except sp.TimeoutExpired:
                raise RuntimeError(f"match timed out, check logs in {OUT}") from None
            for file in logs:
                lines = file.read_text().strip().splitlines()
                for line in lines[:-1]:
                    if line.startswith(("traffic ", "freshness ", "motion ", "motion_cost ", "lz4 ", "server_ms ", "frame_ms ")):
                        print(file.name, line, flush=True)
                print(file.name, lines[-1] if lines else "no output", flush=True)
                if mode == "load" and not any(re.match(r"frame_ms count=[1-9]", line) for line in lines):
                    raise RuntimeError(f"missing render samples in {file}")
            if any(codes):
                raise RuntimeError(f"failed {codes}, check logs in {OUT}")
            if capture and mode == "smoke":
                with (OUT / "neo.ppm").open("wb") as dest:
                    sp.run(ssh + ["cat " + shlex.quote(remote + "/neo.ppm")], stdout=dest, check=True)
    finally:
        private.cleanup()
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
                try:
                    p.wait(timeout=8)
                except sp.TimeoutExpired:
                    p.kill()
                    p.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mac", default="charles@neo.local")
    parser.add_argument("--host", choices=("linux", "neo"), default="linux")
    parser.add_argument("--port", type=int, default=41490)
    parser.add_argument("--mode", choices=("play", "smoke", "bench", "load", "precision", "check", "profile"), default="play")
    parser.add_argument("--props", type=int, nargs="+", help="seed prop count(s), multiple for bench, load or profile")
    parser.add_argument("--seconds", type=int, default=45)
    parser.add_argument("--capture", action="store_true", help="save test frames from both graphics checks")
    parser.add_argument("--raw-poses", action="store_true", help="send uncompressed poses in network matches")
    policy = parser.add_mutually_exclusive_group()
    policy.add_argument("--round-robin", action="store_true", help="disable nearby prop priority on the host")
    policy.add_argument("--fixed-radius", action="store_true", help="use the original six-metre cutoff")
    parser.add_argument("--no-prediction", action="store_true", help="use the original snapshot interpolator")
    parser.add_argument("--motion-report", action="store_true", help="compare both samplers against host history")
    parser.add_argument("--lz4-report", action="store_true", help="report LZ4 compression measurements")
    parser.add_argument("--loopback", action="store_true", help="run both sides of a headless benchmark locally")
    args = parser.parse_args()
    flags = []
    if args.round_robin:
        flags.append("--round-robin")
    if args.fixed_radius:
        flags.append("--fixed-radius")
    if args.no_prediction:
        flags.append("--no-prediction")
    if args.motion_report:
        if args.mode not in ("bench", "load", "smoke"):
            parser.error("--motion-report requires bench, load or smoke")
        flags.append("--motion-report")
    if args.raw_poses:
        flags.append("--raw-poses")
    if args.lz4_report:
        flags.append("--lz4-report")
    if not 1024 <= args.port <= 65530 or not 4 <= args.seconds <= 3600:
        parser.error("invalid port or duration")
    if args.props and (any(n < 24 or n > 4096 for n in args.props) or
                       args.mode in ("precision", "check") or
                       (len(args.props) > 1 and args.mode not in ("bench", "load", "profile"))):
        parser.error("expected 24..4096 props for play, smoke, bench, load or profile")
    if args.loopback:
        if args.mode != "bench" or args.host != "linux":
            parser.error("--loopback requires --mode bench with the default host")
        stage(None)
        for props in args.props or [24]:
            pair(None, None, "127.0.0.1", "127.0.0.1", args.host, args.port,
                 args.mode, args.seconds, False, props, flags)
        return
    ssh = ["ssh", "-T", "-oBatchMode=yes", "-oStrictHostKeyChecking=yes", "-oConnectTimeout=8",
           "-oServerAliveInterval=5", "-oServerAliveCountMax=3", "--", args.mac]
    local, _, mac, _ = sp.check_output(ssh + ['echo "$SSH_CONNECTION"'], text=True).split()
    for ip in (local, mac):
        if not ipaddress.IPv4Address(ip).is_private:
            parser.error("use private LAN addresses")
    remote = stage(ssh, args.mode == "profile")
    if not re.fullmatch(r"/tmp/relay149\.[A-Za-z0-9]{8}", remote):
        raise RuntimeError(f"unexpected staging path {remote!r}")
    try:
        if args.mode == "profile":
            sizes = list(map(str, args.props or [48, 128, 256, 512, 768, 1024, 1536, 2048]))
            for program in ("stress", "render_stress"):
                command = shlex.join(["./out/" + program, *sizes])
                for name, run in (("linux", [str(OUT / program), *sizes]),
                                  ("neo", ssh + [f"cd {remote} && exec {command}"])):
                    print(name, program, flush=True)
                    result = sp.check_output(run, text=True)
                    (OUT / f"{program}-{name}.log").write_text(result)
                    print(result, end="", flush=True)
        elif args.mode == "check":
            for i, (host, mode) in enumerate([("neo", "precision"), ("neo", "bench"), ("linux", "bench")]):
                pair(ssh, remote, local, mac, host, args.port+i, mode, args.seconds, False, flags=flags)
        else:
            for props in args.props or [24]:
                pair(ssh, remote, local, mac, args.host, args.port, args.mode, args.seconds, args.capture, props, flags)
    finally:
        sp.run(ssh + ["rm -rf -- " + shlex.quote(remote)], check=True)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
