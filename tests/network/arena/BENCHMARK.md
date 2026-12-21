# Relay network benchmark

**Use compact poses in Relay.** With 256 moving props, the same packet
budget delivered 5.57 updates per prop per second versus 2.58 with full
floats. At this load, both modes filled their packets. In the normal
arena, where many objects settled, compact encoding reduced download by
29% relative to Fieldwork with full floats.

## Linux loopback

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
on average, already longer than Relay's 150 ms hit history. For precise
shots under heavy load, prioritize nearby or targeted objects next.

Server time covers simulation and publishing. QUIC runs on workers.
CPU is the sum of user and system time for both processes across the
middle six seconds, from Linux `/proc` counters. 100% means one logical
core. Each process runs eight clients. A second run at 256 props measured
0.795 ms compact and 0.728 ms raw at p95. These short tests show no
consistent CPU advantage for quantization. The host player's local shot
confirmation moved from 0.64 ms median on direct UDP to 6.61 ms on QUIC.

## Optional DHOP LZ4 measurement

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

## Linux and MacBook Neo

Both machines passed as hosts. The offscreen Linux-hosted run with 256
props delivered 5.51 updates per prop per second to the Neo. Linux server
p95 was 0.716 ms. Frame p95 was 3.43 ms on Linux and 12.44 ms on the Neo.
Seven of 766 measured Neo frames exceeded 16.67 ms. The Neo player's
shot confirmation measured 11.2 ms median and 91.4 ms p95 across 22 shots.
The network path still has occasional delays.

See [scale tests](README.md#scale-tests) for commands. Use `--seconds 8`
to match these runs. The UDP baseline used a separate copy of the previous
harness with byte counters. Relay ships a single Fieldwork transport.
