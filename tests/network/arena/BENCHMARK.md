# Relay network benchmark

## Join boost and distant updates

**With 1,024 continuously moving props, the slowest of 16 clients saw every
prop in 867 ms after its first usable snapshot, down from 2,317 ms.** The
p95 gap between distant updates dropped from 2,533 to 1,192 ms. Both
policies run on the server and keep the version 2 wire format.

One Linux Ryzen 5 3600X ran a release host plus eight local clients in
one process and eight more clients in a second process. Each row averages
two eight-second matches in opposite order. All cases used the same binary,
compact poses, a six-metre radius and up to 1,024 bytes of state per peer
per publication. The 24-prop match allows new balls and resting objects.
Larger cases keep every prop moving.

* **Baseline** uses the previous adaptive weights and 30 Hz publication.
* **Boost** adds a single pass over unsent slots on spare simulation ticks
  for the first second after join or resume. Player and roster go first.
* **Distant** uses a 1,100 ms soft freshness target. The weight for a
  waiting update increases quadratically. A missing first receipt gets
  faster retries. All updates share the regular packet budget.
* **Both** is Relay's default. All four variants simulate at 60 Hz.

### Coverage and update frequency

Sync measures server time from the first usable snapshot acknowledging
input until the client sees all props. Join measures wall time from starting
the connection through the same completion point. Each is the slowest
client in a match. Gap columns average the two processes' p95 intervals
between distinct updates after warmup. Near means within six metres of
the player. Rates count updates per known prop per second in each group.

| Props and policy | Sync ms | Join ms | Near gap ms | Far gap ms | Near updates/s | Far updates/s |
|---|---:|---:|---:|---:|---:|---:|
| 24 baseline | 33 | 79 | 33 | 33 | 7.71 | 11.08 |
| 24 both | 17 | 58 | 33 | 33 | 7.23 | 10.75 |
| 256 baseline | 500 | 546 | 33 | 233 | 29.71 | 6.55 |
| 256 both | 183 | 225 | 33 | 200 | 29.73 | 6.59 |
| 512 baseline | 1,100 | 1,144 | 33 | 817 | 29.79 | 2.36 |
| 512 both | 417 | 461 | 33 | 650 | 29.66 | 2.41 |
| 1024 baseline | 2,317 | 2,361 | 100 | 2,533 | 20.46 | 0.68 |
| 1024 boost | 883 | 925 | 67 | 2,483 | 23.18 | 0.71 |
| 1024 distant | 2,133 | 2,178 | 142 | 1,292 | 13.44 | 1.12 |
| 1024 both | 867 | 914 | 92 | 1,192 | 15.29 | 1.17 |

The trade-off is most visible at 1,024 props. Nearby objects still had
similar p95 gaps with both policies enabled, but their average update
rate fell from 20.46 to 15.29 per second. Distant objects received about
71% more updates. The target is a scheduling preference. Even with the
improvement, some poses exceed Relay's 150 ms shot history.

### Traffic and cost

Host QUIC bytes per second per player exclude UDP and IP framing. Startup
includes connection setup through the first second or until all 16 players
join, whichever is later. Counters refresh about every 100 ms. Subsequent
rates can include some startup traffic. Server timings cover simulation
and publication. Publish measures staging and scheduling all 16 clients
on publication ticks after warmup.

| Props and policy | Startup down B/s | Later down B/s | Later up B/s | Startup server p95 ms | Later server p95 ms | Publish p95 ms |
|---|---:|---:|---:|---:|---:|---:|
| 24 baseline | 19,797 | 16,918 | 8,721 | 0.32 | 0.26 | 0.13 |
| 24 both | 20,113 | 17,017 | 8,794 | 0.32 | 0.28 | 0.13 |
| 256 baseline | 38,975 | 35,814 | 9,155 | 0.88 | 1.04 | 0.40 |
| 256 both | 44,934 | 35,973 | 8,851 | 0.97 | 1.07 | 0.43 |
| 512 baseline | 38,918 | 35,989 | 8,832 | 1.79 | 2.17 | 0.61 |
| 512 both | 52,438 | 35,879 | 8,897 | 2.10 | 2.07 | 0.62 |
| 1024 baseline | 38,084 | 35,834 | 9,082 | 5.01 | 5.30 | 1.04 |
| 1024 boost | 66,303 | 35,857 | 8,744 | 5.17 | 5.38 | 1.04 |
| 1024 distant | 37,774 | 36,192 | 9,123 | 5.20 | 5.38 | 1.11 |
| 1024 both | 66,375 | 36,101 | 8,877 | 5.51 | 5.71 | 1.10 |

With 1,024 props, budget about 28 KB more downstream per player during
the first second. Subsequent download changed by less than 1%. After
warmup, publication cost rose by about 0.06 ms at p95. Short runs can also
reflect CPU scheduling and changes to bot behavior. Across the 26 matches,
no measured server step after warmup exceeded the 16.67 ms tick budget.

### Delay and loss from startup

For the two rows below, the second process's eight clients went through
a local proxy with 100 ms added round-trip time, ±4 ms independent jitter
per direction, and 2% random loss starting at connection setup. Each row
averages three seven-second matches with 1,024 moving props. The slowest
full join improved by 40%. Gaps include both processes.

| Policy | Sync ms | Join ms | Near gap ms | Far gap ms | Near updates/s | Far updates/s |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 2,711 | 3,450 | 111 | 2,572 | 18.68 | 0.65 |
| both | 1,167 | 2,069 | 106 | 1,289 | 14.38 | 1.08 |

Eight clients from the previous version 2 build joined the new host
alongside eight updated clients and received all 1,024 moving props.
The older client assumes exactly two ticks between snapshots, so its
`gaps` diagnostic went negative during the boost. The new client counts
only missed regular updates. In a separate 256-prop match, all eight
clients behind the proxy resumed with fresh state after a six-second outage.

Run from the repository root after building Relay. Each command writes a
CSV and the raw logs into a new comparison directory.

```sh
python3 tests/network/arena/compare.py build/network/arena/relay --variants baseline boost distant both --cases 1024 --repeat 2
python3 tests/network/arena/compare.py build/network/arena/relay --variants baseline both --cases 512 256 24 --repeat 2
python3 tests/network/arena/compare.py build/network/arena/relay --variants baseline both --cases join100 --seconds 7 --repeat 3
```

## Replication and input delivery, wire version 2

The original Relay used RogueShooter `930a573` and Fieldwork `e6551cd`.
The updated Relay in this revision uses Fieldwork `149d705`. Before and
after numbers below use matching host and client binaries. The old
binary includes equivalent timers for publication, decoding and reading.
Rebuild both ends and any room directory for the new wire format.

### Sixteen players over QUIC

A Linux Ryzen 5 3600X ran one server and two groups of eight clients.
Each case ran twice per build in alternating order, eight seconds per
match. The host simulated at 60 Hz and sent up to 30 updates/s per peer.
Each state packet had the same 1,024-byte limit. The normal arena started
with 24 props and allowed them to settle. The stress runs kept every prop
moving. Each cell shows the mean of the two original results followed by
the mean of the two updated results. Small timing differences can reflect
scheduling or the actions chosen by bots.

**Bandwidth and freshness.** Upload and download are per player from host
QUIC counters, excluding IP and UDP headers, after one second of warmup.
Updates/s is per prop averaged over the first client in each process.
Gap columns average the two processes' p95 intervals between updates,
each pooled across eight clients. Near means within six metres. Initial
sync is the slowest client to receive all initial props in a match.

| Props | Upload B/s | Download B/s | Updates/s | Near gap ms | Far gap ms | Initial sync ms |
|---:|---:|---:|---:|---:|---:|---:|
| 24–36 | 15,398 → 8,689 | 19,654 → 17,011 | 11.19 → 10.54 | 33 → 33 | 33 → 33 | 33 → 33 |
| 256 | 15,635 → 8,845 | 36,177 → 35,963 | 5.56 → 7.79 | 33 → 33 | 400 → 233 | 567 → 500 |
| 512 | 15,484 → 8,818 | 35,920 → 35,982 | 2.75 → 3.87 | 33 → 33 | 1,650 → 817 | 1,367 → 1,100 |
| 1,024 | 15,570 → 8,815 | 36,097 → 35,919 | 1.31 → 1.82 | 167 → 100 | 3,075 → 2,517 | 2,783 → 2,300 |

Upload fell 43–44% in all four cases. Normal-scene download fell 13%.
Resting props stop sending deltas, so a lower update count in that scene
can also reflect how long the props kept moving. In the stress runs, the
same state budget carried 39–41% more updates per prop with less than 1%
change in download. At 1,024 props, distant updates still had a 2.5 s p95
gap. A game that needs immediate interaction with distant objects should
treat this as a delivery limit.

**Processing time.** Read measures Relay extracting data from the client
mirror, including freshness reporting. Decode times the whole Fieldwork
pump on those same successful reads. Both are per client, averaged over
the two processes' medians. Publish includes staging and scheduling all
16 peers. Server step includes simulation and any publication due that
tick. Process CPU combines both processes during seconds 2–7. One full
logical core is 100%.

| Props | Read p50 µs | Decode p50 µs | Publish p95 ms | Server p95 ms | Server p99 ms | CPU % |
|---:|---:|---:|---:|---:|---:|---:|
| 24–36 | 2.0 → 1.7 | 9.3 → 8.5 | 0.174 → 0.126 | 0.324 → 0.254 | 0.371 → 0.290 | 27.6 → 27.5 |
| 256 | 9.5 → 6.0 | 22.8 → 25.2 | 0.352 → 0.393 | 0.990 → 1.038 | 1.069 → 1.175 | 31.6 → 32.5 |
| 512 | 19.0 → 9.1 | 24.4 → 26.0 | 0.602 → 0.612 | 2.124 → 2.059 | 2.381 → 2.265 | 37.3 → 35.1 |
| 1,024 | 41.1 → 14.7 | 27.8 → 28.9 | 1.054 → 1.018 | 5.229 → 4.917 | 5.556 → 5.224 | 56.8 → 50.9 |

At 1,024 props the median read cost fell 64% and the whole server
step improved 6% at p95. More deltas per packet also meant more work in
the decoder. Server p95 rose 5% at 256 props. No measured server step
exceeded the 16.67 ms budget in any of the 32 matches.

### Delay and packet loss

Eight clients used the local link. Eight went through a UDP proxy with
the stated extra round trip, ±4 ms independent jitter in each direction,
and 2% random loss after the first second. The arena had 256 moving props.
Proxy byte rates cover only those eight delayed clients, measured before
dropping packets during seconds 2–7. Prop and server metrics cover the
same population as above.

| RTT ms | Upload B/s | Download B/s | Updates/s | Far gap ms | Server p95 ms |
|---:|---:|---:|---:|---:|---:|
| 30 | 14,464 → 11,682 | 35,590 → 35,579 | 5.46 → 7.63 | 408 → 225 | 1.001 → 0.999 |
| 100 | 14,397 → 12,157 | 34,591 → 34,603 | 5.33 → 7.48 | 433 → 242 | 1.020 → 1.025 |

Confirmed commands leave the input history early. With a long round
trip, five consecutive unconfirmed 22-byte commands share a header,
reducing a full recovery packet from 156 to 120 bytes before QUIC.
A burst that loses every copy can still lose an input. Separate
blackout tests blocked both directions for six seconds. All eight
affected clients resumed and received fresh state.

Delayed clients uploaded 19% less at 30 ms and 16% less at 100 ms.
Across all four updated proxy matches the host accepted 15,053 state
packets. At shutdown 14,829 had matching receipts, 115 had expired
and 109 remained open. The worker replaced 16 queued packets. No local
queue rejected a publication. Two of 703 automated shots used the
current frame because the requested history was unavailable. The 12
clean-link matches with the new build reported zero fallbacks in 2,495
shots. These counts measure history availability. Human hit perception
was outside the test.

### Motion accuracy

Separate `--motion-report` runs compare predicted poses against the host
at matching simulation ticks. These are position errors and the cost to
sample all props. Missing slots, recycled occupants and discontinuous
snapshot pairs are excluded. These numbers don't measure display latency.

| Props | Nearby p95 mm | Distant p95 mm | Sampling µs |
|---:|---:|---:|---:|
| 512 | 25.7 → 16.1 | 2,482.5 → 1,288.5 | 41.9 → 38.7 |
| 1,024 | 139.0 → 110.0 | 2,336.5 → 2,021.5 | 69.3 → 62.2 |

### Isolating the CPU changes

An additional in-memory test delivered every publication immediately.
Each pair ran in alternating order three times. The table uses the median
of three run medians in microseconds of thread CPU per publication for
all 16 seats. Each run measured 210 publications after 30 warmup
publications. The paired checks compared packet bytes, poses, generations,
per-slot ticks and final freshness histograms. All matched.

| Change | Props | Measurement | Before µs | After µs |
|---|---:|---|---:|---:|
| Cache changed slots | 24–36 | Relay read | 12.60 | 13.60 |
| Cache changed slots | 256 | Relay read | 49.75 | 41.44 |
| Cache changed slots | 1,024 | Relay read | 301.27 | 110.78 |
| Cache changed slots | 1,024 | Read with freshness disabled | 271.51 | 35.57 |
| Sparse traversal and viewer-only prediction | 24–36 | Publish | 60.36 | 39.30 |
| Sparse traversal and viewer-only prediction | 1,024 | Decode | 233.66 | 191.59 |
| Sparse traversal and viewer-only prediction | 1,024 | Apply receipts | 5.00 | 7.82 |

The cache comparison used Relay `9e4a046` / Fieldwork `14dfcc7` and
Relay `cb3cb0a` / Fieldwork `216bde1`. The last three rows compare the
compact wire build with the final milestone during development, including
clock and delivery accounting changes. Relay's normal scene traversed
53 of 273 reserved slots. It retains the highest slot ever published so
a late removal still gets retried. The 14 bots skip prediction while the
two viewer sessions retain it. Tracking pending changes adds receipt work.

### Repeating the live comparisons

Preserve the old and new release executables under separate names.
From the RogueShooter root, run the following on Linux.

```sh
python3 tests/network/arena/compare.py old/relay new/relay --repeat 2 --seconds 8
make -C tests/network/arena test test-network test-reconnect
```

The driver writes per-process logs and `summary.csv` to a fresh directory.
An uninstrumented older binary leaves the three stage timing fields empty.
Automated aim uses received state. The separate presentation tests cover
the shared render and aim tick at 30, 60 and 144 FPS, including a burst,
hold and reset. A physical Mac and Wi-Fi were outside this comparison.

## Adaptive priority and movement prediction

Relay now uses a six-metre distance scale, speed, approach direction and
time waiting for an update. The client predicts prop motion for up to
100 ms. These settings are independent. The old configuration uses a
fixed six-metre radius and interpolates between received snapshots.

### Cost and delivery

One eight-second headless match per row on a Linux Ryzen 5 3600X, alternating
which policy ran first at each size. The local host and two groups of eight
clients shared the machine. The simulation ran at 60 Hz with 30 publications
per second, compact poses, a 1,024-byte state packet limit and all props
in motion. Download and upload are QUIC bytes per second per client. Server
time includes simulation and publishing. CPU combines both processes over
the middle six seconds, with 100% equal to one logical core.

| Props | Configuration | Down B/s | Up B/s | Server p95 ms | CPU | Slowest initial sync ms | Near updates/s | Near p95 gap ms | Far p95 gap ms |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 48 | Old | 33,965 | 15,677 | 0.278 | 23.8% | 67 | 28.32 | 33 | 33 |
| 48 | New | 34,267 | 15,446 | 0.350 | 25.5% | 67 | 28.25 | 33 | 33 |
| 256 | Old | 36,429 | 15,334 | 0.855 | 28.0% | 500 | 29.16 | 33 | 433 |
| 256 | New | 35,902 | 15,088 | 0.920 | 26.5% | 567 | 29.68 | 33 | 400 |
| 512 | Old | 35,895 | 15,095 | 1.632 | 32.2% | 1,733 | 27.76 | 50 | 1,350 |
| 512 | New | 35,922 | 15,359 | 2.208 | 31.2% | 1,367 | 28.45 | 33 | 1,650 |
| 1,024 | Old | 35,781 | 15,305 | 4.640 | 43.3% | 3,467 | 15.81 | 100 | 3,283 |
| 1,024 | New | 35,803 | 15,119 | 4.761 | 47.0% | 2,767 | 13.85 | 167 | 3,150 |

Near and far delivery metrics average the two client process reports.
Initial sync ends when the last client has seen all prop slots. No
measured tick exceeded 16.67 ms. Short runs make small timing differences
noisy. The new policy adds server work without adding fields to the wire.

### Accuracy on the same packets

In a separate eight-second match per policy and size, the host ran both
samplers on its first client's decoded packets. Each row compares nearby
props within six metres of the authoritative player at the same server
tick. Each pair of consecutive publications gives two samples, one at
the previous publication and one halfway to the next. Missing or recycled
props and gaps in publication history are excluded. Step error measures
the difference between displayed and true displacement over one tick.
Sampling time is the mean for **all** props per sample. Each arrow goes
from ordinary interpolation to prediction on the same input.

| Props | Policy | Mean error mm | p95 error mm | p95 step error mm | Sampling µs |
|---:|---|---:|---:|---:|---:|
| 48 | Fixed | 2.06 → 2.77 | 3.9 → 11.5 | 12.9 → 14.7 | 1.4 → 3.6 |
| 48 | Adaptive | 2.06 → 2.78 | 3.9 → 11.5 | 12.9 → 14.7 | 1.4 → 3.3 |
| 256 | Fixed | 2.88 → 2.69 | 13.6 → 13.3 | 23.1 → 23.1 | 4.1 → 16.5 |
| 256 | Adaptive | 2.79 → 2.76 | 13.7 → 14.3 | 23.1 → 23.1 | 3.7 → 16.2 |
| 512 | Fixed | 14.03 → 6.64 | 59.0 → 23.0 | 51.6 → 23.6 | 7.5 → 26.0 |
| 512 | Adaptive | 11.27 → 6.14 | 57.6 → 25.9 | 43.9 → 25.2 | 7.2 → 28.2 |
| 1,024 | Fixed | 41.93 → 20.54 | 127 → 60.4 | 87.3 → 45.4 | 12.5 → 46.1 |
| 1,024 | Adaptive | 49.53 → 30.11 | 189 → 136 | 80.0 → 54.1 | 13.1 → 49.3 |

At 512 props the new defaults cut nearby p95 position error by 56%.
The tradeoff was a higher distant p95 error, from 1.80 m to 2.48 m.
At 1,024 props the new defaults lowered mean nearby error and step error,
but nearby p95 position error rose from 127 to 136 mm. Adaptive delivery
reached every client sooner and reduced nearby p95 update age from 333
to 133 ms while allowing longer gaps for some objects. Choose
`--fixed-radius` with prediction when accuracy inside the radius is the
priority. At 48 props ordinary interpolation was already more accurate.
These are loopback results. Prediction cannot cover multi-second delivery
gaps or anticipate impacts.

To reproduce from the project root, run the following commands separately.
The last two enable the accuracy report. Keep it off for CPU measurements.

```sh
python3 tests/network/arena/play.py --mode bench --loopback --port 41710 --seconds 8 --props 48 256 512 1024 --fixed-radius --no-prediction
python3 tests/network/arena/play.py --mode bench --loopback --port 41720 --seconds 8 --props 48 256 512 1024
python3 tests/network/arena/play.py --mode bench --loopback --port 41730 --seconds 8 --props 48 256 512 1024 --fixed-radius --motion-report
python3 tests/network/arena/play.py --mode bench --loopback --port 41740 --seconds 8 --props 48 256 512 1024 --motion-report
```

## Original fixed-radius priority

These earlier measurements used compact poses and a six-metre cutoff.
To repeat the comparison from the project root, run both commands and
then repeat them in reverse order.

```sh
python3 tests/network/arena/play.py --mode bench --loopback --port 41710 --seconds 8 --props 48 256 512 1024 --round-robin --no-prediction
python3 tests/network/arena/play.py --mode bench --loopback --port 41711 --seconds 8 --props 48 256 512 1024 --fixed-radius --no-prediction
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
