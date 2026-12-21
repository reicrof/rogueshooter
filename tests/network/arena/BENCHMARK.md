# Relay network benchmark

## Nearby priority

Relay uses compact poses and a six-metre priority radius by default.
To repeat the comparison from the project root, run both commands and
then repeat them in reverse order.

```sh
python3 tests/network/arena/play.py --mode bench --loopback --port 41710 --seconds 8 --props 48 256 512 1024 --round-robin
python3 tests/network/arena/play.py --mode bench --loopback --port 41711 --seconds 8 --props 48 256 512 1024
```

The two policies use the same binary, transport, player priority and
1,024-byte state packet limit. Each match uses one Linux host and 16
clients on loopback with all props kept in motion. See the test setup
below for the machine and CPU sampling method.

| Moving props | Scheduling | Near updates/s | Far updates/s | Near p95 gap ms | Far p95 gap ms | Down B/s | Up B/s | Server p95 ms | CPU |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 48 | Round-robin | 28.32 | 28.58 | 33 | 33 | 34,037 | 15,465 | 0.272 | 24.8% |
| 48 | Nearby | 28.43 | 28.56 | 33 | 33 | 33,770 | 15,376 | 0.288 | 24.6% |
| 256 | Round-robin | 5.57 | 5.57 | 367 | 367 | 36,156 | 15,476 | 0.800 | 29.1% |
| 256 | Nearby | 29.22 | 4.18 | 33 | 433 | 35,736 | 15,576 | 0.858 | 28.8% |
| 512 | Round-robin | 2.78 | 2.78 | 533 | 400 | 35,902 | 15,023 | 1.775 | 33.3% |
| 512 | Nearby | 27.75 | 1.20 | 50 | 1,350 | 36,156 | 15,091 | 1.775 | 32.9% |
| 1,024 | Round-robin | 1.34 | 1.34 | 1,142 | 1,125 | 35,769 | 15,105 | 4.558 | 47.3% |
| 1,024 | Nearby | 15.98 | 0.37 | 100 | 3,267 | 36,280 | 15,406 | 4.408 | 46.3% |

Values average two eight-second matches per case in opposite orders.
Each client process reports its own rates and percentiles across eight
clients. Those columns average four reports per row. Bandwidth is per
client from the host's QUIC counters. No measured simulation step exceeded
16.67 ms. Small timing differences varied between runs.

Rates are distinct updates per known prop per second of server time.
Near and far use each client's last decoded positions. The gap measures
server time between consecutive received updates. The age measures how
far the newest known pose trails the current publication, including
observations with no update. A ball can enter range with a stale pose,
so frequent updates inside the radius can coexist with high age.
Neither measure includes network transit or render delay.

At 256 moving props the nearby p95 age fell from 200 ms to zero ticks
behind the current publication. At 512 it fell from 342 to 33 ms.
At 1,024 the nearby p95 age still reached 283 ms, beyond the 150 ms shot
history, and distant p95 age reached 2.5 s. Priority helps close interactions
under load but does not guarantee accurate hits in a saturated scene.

## Original transport and pose comparison

These earlier results used round-robin delivery. With 256 moving props, the same packet
budget delivered 5.57 updates per prop per second versus 2.58 with full
floats. At this load, both modes filled their packets. In the normal
arena, where many objects settled, compact encoding reduced download by
29% relative to Fieldwork with full floats.

### Linux loopback

Two headless processes ran a total of 16 clients and one host on a
Ryzen 5 3600X. Each match lasted eight seconds, with a one-second
warm-up, 60 simulation steps and 30 publications per second. The normal
match started with 24 props and reached 36. The other matches started
full and kept nudging the props. Bots played real matches, so the inputs
and contacts varied between runs.

| Props | Transport and poses | Down B/s | Up B/s | Updates/prop/s | Server p95 ms | CPU |
|---|---|---:|---:|---:|---:|---:|
| Normal | Previous UDP | 32,417 | 2,637 | 30 | 0.233 | 2.0% |
| Normal | Fieldwork raw | 27,350 | 15,303 | 11.88 | 0.306 | 25.0% |
| Normal | Fieldwork compact | 19,395 | 15,820 | 10.36 | 0.250 | 22.2% |
| 48 | Previous UDP | 36,021 | 2,637 | 30 | 0.317 | 2.7% |
| 48 | Fieldwork raw | 35,632 | 15,568 | 13.81 | 0.289 | 24.8% |
| 48 | Fieldwork compact | 34,099 | 15,239 | 28.55 | 0.275 | 23.5% |
| 256 | Previous UDP | 100,221 | 2,637 | 30 | 0.924 | 5.7% |
| 256 | Fieldwork raw | 35,672 | 15,305 | 2.58 | 0.862 | 29.3% |
| 256 | Fieldwork compact | 35,900 | 15,107 | 5.57 | 0.708 | 27.3% |
| 512 | Previous UDP | 178,833 | 2,637 | 30 | 1.918 | 9.8% |
| 512 | Fieldwork raw | 35,618 | 15,162 | 1.29 | 1.651 | 33.8% |
| 512 | Fieldwork compact | 35,894 | 15,000 | 2.78 | 1.575 | 32.5% |

Rates are per client, measured from the host. The previous executable
counted UDP payload bytes on send and receive. Fieldwork used QUIC path
counters, including framing, transport acknowledgements and encryption
overhead. Both exclude IP and UDP headers. The old protocol already used
10-byte poses, sent every prop including idle ones and split large snapshots.
Fieldwork prioritizes the controlled player and roster, tracks receipts
and fits whole records in one 1,024-byte datagram per peer per publication.
One changed position and rotation together take 34 bytes with raw floats
or 16 with compact poses, including the slot and mask.

At 256 props, compact Fieldwork cut downstream traffic by 64% and combined
traffic by 50% versus previous Relay. The decrease comes mainly from
sending fewer props per publication. At 48 props the combined rate went
**up** by 28%. Fieldwork also sends a five-input history, receipts and
QUIC traffic. At 256 props, a fresh pose arrived roughly every 180 ms
on average, already longer than Relay's 150 ms hit history. This motivated
the nearby scheduling comparison above.

Server time covers simulation and publishing. QUIC runs on workers.
CPU is the sum of user and system time for both processes across the
middle six seconds, from Linux `/proc` counters. 100% means one logical
core. Each process runs eight clients. A second run at 256 props measured
0.795 ms compact and 0.728 ms raw at p95. These short tests show no
consistent CPU advantage for quantization. The host player's local shot
confirmation moved from 0.64 ms median on direct UDP to 6.61 ms on QUIC.

### Optional DHOP LZ4 measurement

Each row used 3,360 separate pre-encryption replication datagrams over
seven seconds across all peers. The observer encoded and checked each
block independently. The packed size includes one mode byte even when
falling back to raw bytes. These are estimates for the replication payload
only. No LZ4 data went on the wire.

| Props | Poses | Original bytes | Packed bytes | Saved bytes | Saved | Encode µs/packet |
|---|---|---:|---:|---:|---:|---:|
| Normal | Compact | 1,555,268 | 1,464,090 | 91,178 | 5.86% | 1.41 |
| 48 | Compact | 3,229,812 | 3,038,451 | 191,361 | 5.92% | 2.07 |
| 256 | Compact | 3,414,516 | 3,209,098 | 205,418 | 6.02% | 2.19 |
| 256 | Raw | 3,388,394 | 3,303,291 | 85,103 | 2.51% | 2.17 |
| 512 | Compact | 3,415,032 | 3,207,648 | 207,384 | 6.07% | 2.67 |

At 256 props that saves about 61 bytes per packet, or 1,834 B/s per
client. LZ4 is available with `--lz4-report` for future comparisons.

### Linux and MacBook Neo

Both machines passed as hosts. The offscreen Linux-hosted run with 256
props delivered 5.51 updates per prop per second to the Neo. Linux server
p95 was 0.716 ms. Frame p95 was 3.43 ms on Linux and 12.44 ms on the Neo.
Seven of 766 measured Neo frames exceeded 16.67 ms. The Neo player's
shot confirmation measured 11.2 ms median and 91.4 ms p95 across 22 shots.
The network path still has occasional delays.

See [scale tests](README.md#scale-tests) for commands. Use `--seconds 8`
to match these runs. The UDP baseline used a separate copy of the previous
harness with byte counters. Relay ships a single Fieldwork transport.
