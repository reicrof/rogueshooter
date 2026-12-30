#!/usr/bin/env python3
"""Open fresh TCP and UDP sockets with each host acting as the server in turn."""
import argparse
import contextlib
import io
import json
import math
import os
import platform
from pathlib import Path
import select
import shutil
import socket
import struct
import subprocess
import sys
import tarfile
import tempfile
import time

HERE = Path(__file__).resolve().parent
RECORD = struct.Struct("!4sIQQIHBBfffI")
SNAPSHOT = 25 * RECORD.size
HZ = 60
TICKS = 10 * HZ
TOTAL = TICKS + len(range(0, TICKS, 3))


def stage(folder):
    # Only the fixture, its source dependencies and generated recipe data travel.
    root = HERE.parents[1]
    engine = root.parent / "Fieldwork/src"
    kit = root / "weapon-kit"
    subprocess.run([sys.executable, "compile_catalog.py", "recipes", folder / "catalog.inc",
                    "--assets", "assets"], check=True, cwd=kit)
    for src in (HERE / "frames.c", HERE / "lan.py", kit / "weapon.c", kit / "weapon.h"):
        shutil.copy(src, folder)
    (folder / "fieldwork").mkdir()
    shutil.copy(engine / "fieldwork/random.c", folder / "fieldwork")
    deps = subprocess.check_output(["cc", "-I.", "-I", engine, "-MM", "frames.c", "weapon.c"],
                                   text=True, cwd=folder)
    for header in set(deps.split()):
        if Path(header).parent == engine / "fieldwork":
            shutil.copy(header, folder / "fieldwork")


def generate(folder, compiler):
    strip = "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"
    subprocess.run([compiler, "-std=c11", "-O2", "-ffunction-sections", "-fdata-sections",
                    "-I.", "frames.c", "weapon.c", "fieldwork/random.c", strip, "-lm",
                    "-o", "frames"], check=True, cwd=folder)
    data = subprocess.check_output([folder / "frames", str(TICKS // HZ)])
    if len(data) != TICKS * SNAPSHOT:
        raise ValueError("wrong fixture length")
    # Decode independently of the C writer, including the tick crossing 2^32.
    for index, fields in enumerate(RECORD.iter_unpack(data)):
        frame, actor = divmod(index, 25)
        magic, seq, tick, entity, recipe, duration, form, fired, x, y, z, _ = fields
        if not (magic == b"FWN1" and seq == frame and tick == 2**32 - 30 + frame
                and entity == 0x89abcdef00000001 + actor and recipe and duration
                and form < 4 and fired <= 1 and -64 <= x < 64 and -16 <= y < 16 and -64 <= z < 64):
            raise ValueError(f"bad field encoding in record {index}")
    print(platform.system(), platform.machine(), compiler, len(data), "fixture bytes", file=sys.stderr)
    return data


def read_exact(stream, size):
    result = bytearray()
    while len(result) < size:
        block = stream.recv(size - len(result))
        if not block:
            raise EOFError("TCP peer closed early")
        result.extend(block)
    return result


def compare(stream, data):
    received = read_exact(stream, len(data))
    if received != data:
        pos = next(i for i, pair in enumerate(zip(received, data)) if pair[0] != pair[1])
        raise ValueError(f"native fixtures differ at tick {pos // SNAPSHOT}, byte {pos % SNAPSHOT}")


def udp_test(sock, data):
    # Both peers send small tick messages at 60 Hz and 1200-byte snapshots at 20 Hz.
    # Time ACKs locally. No clock synchronization or wall-clock timestamps needed.
    sent, received, rtts = {}, set(), {}
    last = {0: -1, 1: -1}
    invalid = reordered = duplicates = 0
    start = time.monotonic()
    end = start + TICKS / HZ + 1
    frame, worst_late = 0, 0
    while time.monotonic() < end:
        now = time.monotonic()
        if frame < TICKS and now >= start + frame / HZ:
            worst_late = max(worst_late, now - (start + frame / HZ))
            for kind, size in enumerate((RECORD.size, SNAPSHOT)):
                if kind and frame % 3:
                    continue
                sent[frame * 2 + kind] = time.monotonic()
                sock.send(data[frame * SNAPSHOT:frame * SNAPSHOT + size])
            frame += 1
        due = start + frame / HZ if frame < TICKS else end
        if not select.select([sock], [], [], max(0, due - time.monotonic()))[0]:
            continue
        msg = sock.recv(65535)
        now = time.monotonic()
        if len(msg) == 8 and msg[:4] == b"ACK1":
            key = int.from_bytes(msg[4:], "big")
            if key not in sent:
                invalid += 1
            elif key in rtts:
                duplicates += 1
            else:
                rtts[key] = (now - sent[key]) * 1000
            continue
        seq = int.from_bytes(msg[4:8], "big")
        kind = int(len(msg) == SNAPSHOT)
        if (len(msg) not in (RECORD.size, SNAPSHOT) or seq >= TICKS or (kind and seq % 3)
                or msg != data[seq * SNAPSHOT:seq * SNAPSHOT + len(msg)]):
            invalid += 1
            continue
        key = seq * 2 + kind
        sock.send(struct.pack("!4sI", b"ACK1", key))
        if key in received:
            duplicates += 1
        else:
            received.add(key)
            reordered += seq < last[kind]
            last[kind] = max(last[kind], seq)
    times = sorted(rtts.values())
    stats = {name: round(times[math.ceil(p * len(times)) - 1], 3)
             for name, p in (("p50", .5), ("p95", .95), ("p99", .99), ("max", 1))} if times else {}
    # Collapse delayed ACKs in a burst to the time of the first late send.
    slow = sorted(sent[k] - start for k, rtt in rtts.items() if rtt > 50)
    bursts = [round(t, 3) for i, t in enumerate(slow) if not i or t - slow[i-1] > .1]
    return dict(over_50ms_bursts_s=bursts, system=platform.system(), arch=platform.machine(), sent=len(sent),
                small_received=sum(k % 2 == 0 for k in received), snapshots_received=sum(k % 2 for k in received),
                acked=len(times), invalid=invalid, duplicates=duplicates, reordered=reordered,
                max_send_late_ms=round(worst_late * 1000, 3), over_16ms=sum(t > 16 for t in times),
                over_50ms=sum(t > 50 for t in times), rtt_ms=stats)


def exchange(tcp, data, listening):
    tcp.settimeout(8)
    local, other = tcp.getsockname()[0], tcp.getpeername()[0]
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
        udp.bind((local, 0))
        tcp.sendall(struct.pack("!H", udp.getsockname()[1]))
        udp.connect((other, struct.unpack("!H", read_exact(tcp, 2))[0]))
        if listening:
            compare(tcp, data)
            tcp.sendall(data)
        else:
            tcp.sendall(data)
            compare(tcp, data)
        # The client sends the first UDP datagram. The server hasn't sent any
        # traffic from this port yet, so this also checks inbound UDP routing.
        udp.settimeout(5)
        if listening:
            if udp.recv(64) != b"JOIN":
                raise ValueError("unexpected UDP handshake")
            udp.send(b"READY")
        else:
            udp.send(b"JOIN")
            if udp.recv(64) != b"READY":
                raise ValueError("UDP server did not respond")
        udp.settimeout(None)
        tcp.sendall(b"GO")
        if read_exact(tcp, 2) != b"GO":
            raise ValueError("missing start signal")
        return udp_test(udp, data)


@contextlib.contextmanager
def listener(local):
    with socket.socket() as server:
        server.bind((local, 0))
        server.listen(1)
        server.settimeout(12)
        yield server


def host(server, other, data):
    tcp, address = server.accept()
    with tcp:
        if address[0] != other:
            raise ValueError("unexpected TCP peer")
        return dict(role="server", **exchange(tcp, data, True))


def join(local, other, port, data):
    start = time.monotonic()
    with socket.create_connection((other, port), 6, source_address=(local, 0)) as tcp:
        elapsed = round((time.monotonic() - start) * 1000, 3)
        return dict(role="client", tcp_connect_ms=elapsed, **exchange(tcp, data, False))


def peer(local_port, loopback):
    local = other = "127.0.0.1"
    if not loopback:
        other, _, local, _ = os.environ["SSH_CONNECTION"].split()
    data = generate(HERE, "clang")
    with listener(local) as server:
        print(server.getsockname()[1], flush=True)
        print(json.dumps(host(server, other, data)), flush=True)
    print(json.dumps(join(local, other, local_port, data)), flush=True)


def report(proc, result, size):
    line = proc.stdout.readline()
    if not line:
        raise RuntimeError("missing peer results")
    print("TCP matched in both directions,", size, "bytes each way")
    remote = json.loads(line)
    for row in (result, remote):
        print(json.dumps(row), flush=True)
    return any(r["sent"] != TOTAL or r["acked"] != TOTAL or r["small_received"] != TICKS
               or r["snapshots_received"] != TOTAL - TICKS or r["invalid"] or r["duplicates"] or r["reordered"]
               for r in (result, remote))


def run(args, folder, server, ssh, other, data):
    local, port = server.getsockname()
    if args.host:
        archive = io.BytesIO()
        with tarfile.open(fileobj=archive, mode="w:gz") as tar:
            for path in folder.iterdir():
                if path.name != "frames":
                    tar.add(path, arcname=path.name)
        cmd = ssh + ["""set -eu
work=$(mktemp -d /tmp/rogueshooter-lan.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
tar -xzf -
python3 -u lan.py --peer """ + str(port) + " --seconds " + str(args.seconds)]
        payload = archive.getvalue()
    else:
        cmd = [sys.executable, "-u", "lan.py", "--peer", str(port), "--loopback", "--seconds", str(args.seconds)]
        payload = b""
    with subprocess.Popen(cmd, cwd=folder, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        proc.stdin.write(payload)
        proc.stdin.close()
        ready = proc.stdout.readline()
        if not ready:
            raise RuntimeError(f"peer failed to start (exit {proc.wait()})")
        print(f"Direct TCP and UDP: {local} joins {other}:{int(ready)}", flush=True)
        failed = report(proc, join(local, other, int(ready), data), len(data))
        print(f"Direct TCP and UDP: {other} joins {local}:{port}", flush=True)
        failed |= report(proc, host(server, other, data), len(data))
        if proc.wait(timeout=10):
            raise RuntimeError("peer failed")
        return int(failed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", nargs="?", help="SSH destination, omit for a local GCC/Clang check")
    parser.add_argument("--control", help="SSH control socket for this test")
    parser.add_argument("--peer", type=int, help=argparse.SUPPRESS)
    parser.add_argument("--loopback", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--seconds", type=int, default=10, help="seconds per host (1-600)")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 600:
        parser.error("--seconds must be between 1 and 600")
    TICKS = args.seconds * HZ
    TOTAL = TICKS + len(range(0, TICKS, 3))
    if args.peer:
        peer(args.peer, args.loopback)
    else:
        local = other = "127.0.0.1"
        ssh = ["ssh", "-T", "-oBatchMode=yes", "-oStrictHostKeyChecking=yes", "-oConnectTimeout=6"]
        if args.host:
            if args.control:
                ssh += ["-S", args.control]
            ssh += ["--", args.host]
            local, _, other, _ = subprocess.check_output(ssh + ['echo "$SSH_CONNECTION"'], text=True).split()
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            stage(folder)
            data = generate(folder, "cc")
            with listener(local) as server:
                sys.exit(run(args, folder, server, ssh, other, data))
