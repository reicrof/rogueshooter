# Fieldwork networking and Relay review

Reviewed Fieldwork `e6551cd` and RogueShooter `930a573` on 2026-12-21.
This review records the findings before implementation. File and line
references refer to the revisions above. Fieldwork paths are relative to
the networking checkout and Relay paths are relative to this directory.
See the [wire version 2 benchmarks](BENCHMARK.md#replication-and-input-delivery-wire-version-2)
for the results after the changes in Fieldwork `149d705` and Relay `32d0510`.

**Keep the existing architecture for 16 players.** The worker owns QUIC,
the main thread owns game state, and the server sends absolute field
changes against acknowledged state. That separation makes it possible to
improve scheduling and encoding independently. The immediate risks are
how Relay treats interruptions and how Fieldwork communicates delivery
and timing to games.

The limits to plan around are direct UDP reachability and continuity of
the running server and client. A room code introduces a client to a host.
The directory does not relay traffic. Losing the host process ends the
match. A client restart loses the in-memory resume credential. See
Fieldwork `docs/networking.md:54–59,218–223`.

## Fix these behaviors before optimizing

The following probes run Relay's actual game logic with simulated network
events and a stub transport. They isolate what happens **after** the
event arrives. They do not measure how often a real connection drops.

| Priority and owner | Reproduced behavior | Change and acceptance test |
|---|---|---|
| 1 · Relay server | A player with 37 HP and no shield went to 0 HP on loss, then 100 HP and 94 ticks of shield on the first active input after resume. A new peer taking the vacated seat inherited five kills and shot sequence 15. | Keep a reserved player in the world with neutral input. Separate connection state from life state. Clear actor, pending commands, timers and history on permanent departure. Give a replacement a fresh identity. Test a live and a dead player across reconnect, then a different player in the same slot. |
| 1 · Relay client | After a loss, one second holding forward advanced local prediction 6.9 m with every send rejected. | Stop predicting on loss, bound prediction during silence, discard stale pending input and interpolation on resume, and start from the first fresh owned replica. Keep sequence numbers monotonic. Check zero speculative travel after the loss event and no replay of pre-loss controls. |
| 1 · Relay input | A final fire input followed by 12 silent ticks produced two shots and two confirmations for sequence 15. A press at yaw 0 and release at yaw 1 delivered in one pump fired using the release sequence and aim. | Keep continuous movement separate from trigger edges. Retain each accepted shot's original sequence, aim and view tick. Define automatic fire explicitly and assign unique shot IDs. Test silence, batched input, retransmission and a deliberate held trigger. |

See [server input and lifecycle](session.h#L144), [held inputs](session.h#L200),
[client update](session.h#L408), [prediction and sending](session.h#L453),
[spawn and shooting](world.h#L303) and [world update](world.h#L388).
Fieldwork already distinguishes loss, resume and permanent departure in
`src/fieldwork/net/session.c:254–296,323–382`. Keep scoring, weapons and
respawn rules in Relay. Promote the probes to regression tests before
changing those paths.

On resume, allow a fresh neutral command to establish focus while local
movement is frozen, or establish focus explicitly at admission. Waiting
for a snapshot before ever sending can deadlock. The server assigns
the seat on input and [Client::read](session.h#L299) currently requires a
nonzero processed sequence.

## Engine boundaries worth tightening

**Observe backpressure before changing transport.** The engine can accept
a publication even if a peer's packet never enters the queue. The worker
can replace an unsent datagram with a newer one. A local enqueue, an
actual transmission and a received replica are three different events.
Add per-peer counters for each stage, including rejected and superseded
packets, expired receipts and oldest unconfirmed change. Test a stalled
sender while a healthy peer keeps receiving fresh state. Keep delivery
failures local to the affected peer.

The 64-entry receipt ring covers roughly 2.13 seconds at 30 publications/s.
In a controlled stationary scene of 273 records, a receipt arriving just
before publication N+64 let all 273 slots settle to **690 payload B/s**.
At N+65 every receipt missed the ring and the same peer consumed
**30,092 B/s** with zero acknowledged slots. This is sustained delay in an
isolated publisher, not a typical network result. Receipts share ordered
stream 0 with events. Reproduce the boundary under delayed reliable
traffic, and check recovery once the backlog drains. If it matters on real
links, test a dedicated receipt stream or redundant exact receipt sets.
Never treat a newer packet as proof that earlier slots arrived.

See `src/fieldwork/net/replication_internal.h:13`,
`replication_tx.c:411–475`, `replication_rx.c:232–238` and
`io.c:78–98,333–366` in that directory.

**Use one presentation clock.** Fieldwork inserts corrections at its
estimated display tick. Relay samples them at a second clock with a
different delay policy. Relay targets 37.5–125 ms at 60 Hz, while the
engine targets 50–200 ms after startup. Under jitter, a correction can
start before or after the time being displayed. Expose one configurable
clock for both actors and props, including the tick recorded for aiming.
Measure the difference between correction tick and displayed tick,
the fraction of shots outside the nine-tick hit window and p95 movement
error at 30, 60 and 144 FPS. The current motion benchmark compares poses
at fixed server ticks. It cannot establish on-screen smoothness by itself.

See [Relay clock](motion.h#L89), [prop sampling](motion.h#L158),
[shot history](world.h#L337), [motion report](motion_report.h#L65),
Fieldwork `src/fieldwork/net/payload.c:105–130` and
`replication_rx.c:112–129,227–231`.

## Optimization order

1. **Skip processed input history.** One Relay input is 22 bytes.
   With five commands, each carrying an eight-byte sequence and one-byte
   length, a packet is 156 bytes before QUIC. That is 9,360 B/s at 60 Hz.
   Keep the last five unconfirmed inputs and skip any sequence at or below
   the validated processed-input acknowledgement. No wire change is needed.
   Apply it to both state channels, reset on resume, and retain the full
   window when acknowledgements stall. Test intermittent and missing ACKs
   and sequence gaps. This is the lowest-risk bandwidth change.
2. **Expose changed replica slots.** At 1,024 moving props, a temporary
   bitset reduced Relay's median time to read replicas across all 16
   clients from 358 to 130 µs per publication. A separate run measured
   300 to 130 µs, for a 57–64% reduction in the read stage. Both retained
   telemetry and the same packets. Provide a bounded list or bitset accumulated
   across the entire pump. Mark removals and replacements, invalidate
   caches on resume, and test two packets for one slot in a single pump.
   Keep random access available for initial sync. Compare against a full
   scan for identical state and aim for under 160 µs on this workload.
3. **Use shorter headers for common field masks.** Slots are limited to
   8,192, leaving three bits available in the 16-bit slot. Use them for
   seven common masks and keep tag zero for the full 32-bit mask. A
   compact prop changing position and orientation then takes 12 bytes
   instead of 16. Keep full spawns, removals and uncommon masks on the
   original path. Negotiate a new replication version before shipping,
   retain two-pass validation, and protect the receipt capacity. It
   assumes records are at least six bytes, so only shorten records with
   at least four payload bytes or change the bound. Test mixed versions,
   tiny fields, loss, reordering and a malformed final record.
4. **Group input headers when the recovery window stays full.** If all
   five commands are consecutive and the same size, send one type, the
   newest sequence, one length and all five payloads. A full Relay input
   packet falls from 156 to 120 bytes. Keep the current format for gaps,
   shorter histories or variable sizes. Version this separately from
   replica encoding because manual snapshots use the same input protocol.
5. **Skip unused work in sparse sessions.** Limiting ordinary traversal
   to the highest slot ever used took median publication CPU from 61 to
   37 µs for the normal arena in the offline fixture. Preserve pending
   removals and cursor fairness. Only 24 µs is at stake in this example.
   Disabling unused prediction on Relay's 14 headless bots also reduced
   16-client decode time from 214 to 175 µs at 1,024 props. That second
   change helps the load generator specifically.

See [command encoding](session.h#L93), [replica read loop](session.h#L299),
[replicated fields](bridge.c#L7) and Fieldwork
`src/fieldwork/net/payload.c:8–34,82–104`,
`replication_tx.c:145–233`, `replication_rx.c:131–238` and
`replication_internal.h:7–16`.

## Measurements

### Real QUIC on Linux loopback

Ryzen 5 3600X, release builds from the reviewed commits, two headless
processes hosting 16 clients total and one server, 60 Hz simulation,
30 Hz publication and a 1,024-byte state budget. Each entry averages
two eight-second matches per build with one second of warm-up. These
are means of run-level measurements and percentiles. Short runs and
variable bot actions make small timing differences inconclusive.

**Stock → prototype** compares the reviewed build with processed-input
pruning plus the seven compact mask tags `10, 20, 30, 70, 01, 03, 0f`
(hex). Both sides used the same experimental protocol. Download and upload
are per player from the host's QUIC counters, excluding UDP and IP headers.
The normal scene starts with 24 objects and grows to 36. Stress runs
keep every prop moving. Rates average the first client in each process.
Near and far use six metres and all eight clients per process.

| Props | Down B/s | Up B/s | Updates/s per prop | Near p95 gap ms | Far p95 gap ms | Publish p95 ms | Whole server step p95 ms |
|---:|---:|---:|---:|---:|---:|---:|---:|
| Normal | 19,674 → 17,121 | 15,453 → 8,808 | 10.54 → 10.88 | — | — | 0.153 → 0.148 | 0.282 → 0.273 |
| 256 | 35,854 → 35,966 | 15,349 → 8,796 | 5.56 → 7.79 | 33 → 33 | 400 → 233 | 0.356 → 0.365 | 0.958 → 0.982 |
| 512 | 35,917 → 36,240 | 15,313 → 8,857 | 2.75 → 3.87 | 33 → 33 | 1,658 → 825 | 0.576 → 0.571 | 2.061 → 1.970 |
| 1,024 | 35,950 → 35,857 | 15,327 → 8,782 | 1.31 → 1.81 | 167 → 100 | 3,033 → 2,525 | 0.990 → 1.013 | 5.068 → 5.023 |

At capacity the sender spends freed bytes on more updates. Normal-scene
download fell 13%. Under load the gain was 38–41% more prop updates
with download within 1% of stock. No measured server step exceeded
16.67 ms. Publication includes Relay's staging and engine scheduling.
The whole step includes physics and publication whenever due. It excludes
the separate QUIC worker and the harness's pre-step stress impulses.

In one separate accuracy run per build and count, nearby p95 position
error fell from 26.5 to 16.3 mm at 512 and from 138 to 97.7 mm at 1,024.
The latter still had a 2.5-second distant p95 delivery gap in the timed
runs. Require a specific freshness target for objects the player can
interact with. Rewind cannot correct a pose the player never received.
The DHOP LZ4 observer estimated only 0.51% and 3.33% further payload
savings at those two sizes with the short headers. No compressed data
was sent. Defer general compression.

### Upload under delay and loss

With 512 moving props on loopback, pruning alone reduced upload from
15,313 to 8,737 B/s (43%) with the same 2.75 prop updates/s. For the
delayed runs, eight of the 16 clients went through a local UDP proxy
with ±4 ms independent jitter per direction and 2% random packet loss
after the first second. These rates count only those eight clients'
UDP payloads as they entered the proxy during seconds 2–9 of ten-second
matches at 256 props. One trial per case at 30 ms, two for stock and
grouped at 100 ms, one for pruning at 100 ms. Compare within rows.

| RTT | Input change | Stock upload B/s | Prototype B/s | Observed reduction |
|---:|---|---:|---:|---:|
| 30 ms | Skip acknowledged commands | 14,461 | 11,768 | 18.6% |
| 100 ms | Skip acknowledged commands | 14,374 | 14,169 | 1.4%, inconclusive |
| 100 ms | Group five headers, retain all commands | 14,324 | 12,044 | 15.9% |

At 100 ms the oldest input generally ages out before confirmation.
Grouping still helps. In the separate deterministic 24,000-command
test, pruning and stock delivered identical sequences and payloads
through loss, reordering and missed acknowledgements. Both lost 55
commands in the impaired schedule. Some bursts exceed the five-command
window. Critical actions need confirmation or reconstruction.

### Where CPU and bytes go

An independent in-memory fixture used real Relay physics, bot commands,
Fieldwork encode/decode and immediate receipts. Each case covered 3,360
plaintext publications across 16 peers. At 256 props, the mean packet
held 17 bytes of envelope, 237 of actor records and 763 of prop records
(rounded independently). Record headers accounted for **382 of 1,016
bytes**, included in those records. A mean 46.94 props changed both
position and rotation. Short headers raised prop records per packet from
47.91 to 67.12. The measured actor mask `0x70` occurred 8.08 times per
packet, while `0xf0` never appeared. Verify mask frequencies with a second
game before making all seven assignments permanent.

At 1,024 props, median CPU per publication across 16 peers increased
from 471 to 479 µs for server publication and 214 to 267 µs for client
decoding when adding short headers and pruning. More records require
more work. The changed-slot result above was measured separately using
stock packets. Do not sum the savings from separate prototypes.

## Gates for the next implementation

1. Reproduce the three Relay cases in automated tests. Require correct
   seat identity, zero duplicate tap confirmations and no speculative
   travel while disconnected. Include one real reconnect over QUIC.
2. Repeat stock and candidate in alternating order for three 60-second
   runs each at 256, 512 and 1,024 props. Include a clean link, delayed
   and burst-loss links, and one slow client alongside healthy peers.
   Report worst-client p95/p99, excluded samples, convergence after loss,
   initial sync, queue drops, shot disagreement and server overruns.
3. Proposed gates at 1,024 moving props on this Linux host are at least
   30% more updates per prop, nearby p95 gap ≤100 ms, server p95 below
   6 ms and no increase in state budget. Verify on the Mac separately.
4. Test reuse beyond the shooter with a two-player inventory transfer
   and a late spectator. Only show related records when their revision
   agrees. Require zero partial transfers through reconnect. Use that
   result to decide whether Fieldwork needs grouped updates or a focus
   independent of the player entity.

The local evidence bundle under `build/network/review-e6551cd/` contains
the two independent reviews, the probe sources, the loopback scripts
and the recorded measurements. The bundled builds are experimental and
do not negotiate new message formats.
