# Relay 149

A two-computer FPS for measuring input and shot latency on a trusted IPv4 LAN.
Relay links Fieldwork’s networking and core libraries. Fieldwork handles
QUIC, input history, reconnection and entity replication. Relay owns
movement, combat, the qu3e simulation and presentation. Second Shift
remains an offline game.

## Start both windows from Linux

Run one command from the RogueShooter root. Close a previous pair before
switching hosts.

```sh
python3 tests/network/arena/play.py --host linux
python3 tests/network/arena/play.py --host neo
```

The launcher defaults to `--mac charles@neo.local` and `--port 41490`. It uses
the SSH connection's IPv4 addresses, compiles locally and in a temporary folder
on the Mac, and runs unit checks on both. Keep the launcher running. Closing
either window ends the pair. The launcher removes its temporary Mac folder on
exit. Local builds and per-machine logs are under `build/network/arena/`.

Windowed tests need a graphical login and OpenGL 2.1. Builds need C11,
C++17, make, pkg-config and the same OpenSSL 3 dependency as Fieldwork
networking. Linux uses SDL2 for the test window and Fieldwork's SDL3
development files for the core build. The Mac uses Homebrew SDL3, Apple
Clang and `openssl@3`. SSH needs a trusted host key and noninteractive
login. The launcher creates a temporary self-signed certificate for
the host's address. Only the public certificate crosses SSH. Use a trusted
private LAN. Relay assigns seats from each client's first valid input and
has no player account authentication.

The Makefile looks for a sibling Fieldwork checkout with `network.mk`,
then the networking worktree. Set `ENGINE=/absolute/path/to/Fieldwork`
to override it. `make -s -C tests/network/arena engine-path` prints the
selected directory. The Mac gets a temporary source copy from this path.

## Play

Click the window to deploy. Your first spawns face one another down the long
middle lane. The other human wears cyan with a marker overhead. Bots wear red.
Gold armor means temporary spawn protection, which ends when the player fires.

| Action | Control |
|---|---|
| Move and strafe | W A S D |
| Aim | Mouse |
| Fire the automatic rifle | Hold left mouse |
| Standings | Hold Tab |
| Toggle sound | M |
| Leave the arena and release the pointer | Esc or switch focus |
| Close the pair | Q with pointer released, or close either window |

Body hits deal 34 damage, head hits 55 and bot shots 15. There are no ammo
limits. A gold X marks a confirmed hit. After a kill, respawn takes 2.5 seconds.
This is a continuous free-for-all. Unfocused and undeployed players stay out
of combat while their bot clients keep running.

A network interruption leaves your deployed player in the match. Movement
and firing stop on disconnect. The local view waits for a new authoritative
state after reconnect. During a silent stall the client stops predicting
after half a second. The server keeps the player's health, score and
respawn timer until the seat expires or the player leaves. A new occupant
starts with a fresh identity and score. Each rifle shot uses a fresh input
with its own aim and view tick, even when a release arrives in the same batch.
During resynchronization the client requests a fresh state using a neutral
command. The host preserves the existing seat's last deployment and aim
even if the client missed the update that changed them.

## Move the cargo

The arena starts with 12 orange crates and 12 blue balls. Shoot the floating
bullseye above the center lane to drop a green ball. Each hit releases one.
Shoot a prop off-center to spin it, or walk into it to push it. Players and
bots can move props without changing their own predicted movement. Props
collide with each other and the arena, and can block a shot.

Only the host simulates the bodies, using two substeps per tick. Shots use
authoritative history for the requested aim tick, capped at 150 ms. An
impulse applies to the same object at its current pose. The normal limit
is 256 props, including the
24 original objects. Once full, the next hit replaces the oldest green ball.
The original cargo stays in play.

## Replication

Build both processes with the same Fieldwork networking checkout. The
wire protocol uses `fieldwork/2` for grouped inputs and a new schema tag
for short replica headers. Version 1 binaries cannot join a version 2 host.
Join boost and distant scheduling are server settings within version 2.
Relay sends up to five unconfirmed commands. Five consecutive 22-byte
commands share a single header, so a full recovery packet takes 120 bytes
before QUIC. Acknowledgments usually make the window shorter on a LAN.

The C adapter in [bridge.c](bridge.c) registers match information, 16
players and one record per active prop in a Fieldwork entity registry.
A publication gives the player's own record first priority. The roster
gets up to half of the 1,024-byte budget including that player. Relay
enables Fieldwork's `.adaptive_priority` with a six-metre distance scale.
Faster objects and objects moving toward a player get a boost. Waiting
time and an initial delivery bonus help other objects catch up. The
ordinary rotation gets first use of an eighth of the remaining space.
Each packet can be applied independently. The last acknowledged values are the baseline for
the next delta. Recycled balls carry a generation with their pose, so
the renderer can distinguish a replacement even when the match-wide drop
count arrives earlier. A prop can arrive before lower-numbered slots.
Rendering and aiming skip missing slots until their first update.

The host asks Fieldwork when to prepare a publication. At 60 Hz the
normal interval is two simulation ticks. For up to one second after join
or resume, the host can use the intervening ticks to send the joining
player more of the initial world. The pass keeps the player and roster
first and stops after one sweep. It pauses when acknowledgements fall
behind. Established players continue at their usual rate. The viewer
keeps the full interpolation history at either cadence.

Relay sets the adaptive freshness target to 1,100 ms. A change that has
waited longer gets a progressively larger priority bonus, trading some
nearby updates for more frequent distant updates. Actual gaps depend on
load and packet loss. Use `--no-join-boost` or `--no-distant` on the host
to switch off either policy for comparison.

Relay reads the full prop range on the first accepted snapshot after
joining or resuming. It then drains `fw_replica_poll_changed` to update
cached poses and clear removed slots. Growth also triggers a read of
each new slot because its pose may have arrived before the count.
Benchmark age and distance measurements still include unchanged props.

Relay enables `.compact_poses = true` on both endpoints. This is the only
setting for ordinary Fieldwork physics bodies. Relay owns its transforms
in a standalone qu3e scene, so its schema identifies the position and
rotation fields once. The engine encodes them at millimetre resolution
within ±32.767 m (6 bytes) and uses 4 bytes for a unit quaternion. A
position outside that range escapes to full precision. A compact prop
delta changing both position and rotation uses 12 bytes including its
slot and mask. `--raw-poses`
preserves all seven floats. Actor movement and aim here stay full precision.

For prop rendering the two viewer clients set `.prediction_ms = 100` and call
`fw_replica_pose_at` with the same fractional tick used for players.
Fieldwork estimates motion from successive position fields, interpolates
rotation and blends corrections. The forecast is bounded and settles back
to the last known position during long gaps. A new drop generation resets
the prediction. Display poses never change host physics or hit decisions.

Use `--fixed-radius` to select the earlier six-metre cutoff or
`--round-robin` to give all props equal priority. Use
`--no-prediction` to display the original snapshot interpolation. The
combination `--fixed-radius --no-prediction` reproduces the earlier policy.

A 30 Hz publication rate does not guarantee a 30 Hz update per prop.
Resting props cost nothing once acknowledged. During large all-moving
stress tests, a prop may be older than the server's shot history. A shot
can miss a moving object that still appears under the crosshair. The
`freshness` line measures newly received prop records per second per prop,
including idle props in the denominator. It counts samples observed by
the human client. The `group=near` and `group=far` lines pool all eight
clients in each process. They use the latest decoded distance to the
player, in 3D, with the same six-metre cutoff in both modes. Age measures
how far the prop's update tick trails the focus tick. Gap measures the
time between consecutive distinct updates. Both use server time, exclude
initial discovery and cap at ten seconds. A resting prop can be current
even when its last update is old. Use moving props for this comparison.
`initial_sync_max_ms` reports the slowest client in each process from
the first usable player snapshot acknowledging input to seeing all prop
slots, measured in server ticks. `join_max_ms` includes connection setup
and measures wall time through that same completion point. Both are -1
if any client still lacks a slot. The two maxima can be different players.

For a paired accuracy comparison, add `--motion-report` to a benchmark.
The host samples both display paths on its first client against actual
positions at the matching server ticks. The paired comparison enables
pose history even when displaying the old interpolator. It excludes
missing slots, occupant changes and gaps in the snapshot pair. The near
group here uses true server distance. `p95_step_error_mm` measures the
error in movement over one tick, including corrections when data arrives.
`motion_cost` times sampling alone. Run without the report for CPU tests.

## Scale tests

To compare the host policies on Linux, run from the repository root

```sh
make -C tests/network/arena all
python3 tests/network/arena/compare.py build/network/arena/relay \
    --variants baseline boost distant both --cases 24 256 512 1024 --repeat 2
```

Use `--cases join100` to add 100 ms round-trip delay, jitter and 2% loss
from connection start on the eight remote clients with 1,024 moving props.
The CSV splits host traffic into startup and subsequent per-player rates.
Startup covers the first second or until all 16 players have joined,
whichever is later. QUIC counters refresh every 100 ms, so these are
approximate averages. Late boosts and reconnects may extend into the
second window. See [measured results](BENCHMARK.md).

Run `make -C tests/network/arena test-reconnect` for a 16-second local
match. The proxy drops traffic in both directions for eight clients
for six seconds. Each returning client must get a fresh acknowledged
state. This complements the scripted loss, seat reuse and rifle tests
in `make -C tests/network/arena test`.

On Linux, compare two prebuilt releases from the repository root with
`python3 tests/network/arena/compare.py old/relay new/relay --repeat 2`.
The driver alternates binary order, logs both sides, and writes
`summary.csv`. Use `--cases 512 delay100` for a shorter run. Proxy rates
count bytes entering the proxy per delayed peer. QUIC rates include all
16 clients. Publication measures the full server pass. Decode and read
measure the engine update and Relay extraction per client on successful
snapshot reads. Timers run in automated matches only.

The host's `delivery` line totals the current links at shutdown. Check
`rejected` for local queue pressure and `superseded` for waiting states
replaced before handoff. The QUIC worker samples handoffs and replacements
every 100 ms. `accepted` equals `confirmed + expired + outstanding`.
`unmatched` counts late or duplicate acknowledgments. `oldest_ticks` is
the largest wait for progress on a changed slot across these clients.
It includes changes deferred to fit the packet budget. A reconnect
resets that peer's counters. `shots` and `fallback` span the whole match.
The latter counts shots evaluated against the current frame because
their requested tick was missing or outside the server's history window.

See the [16-client measurements](BENCHMARK.md) for the original UDP
baseline, the two Fieldwork modes and the per-packet LZ4 comparison.

Use `--props N` to start a full arena with N props (25 to 4,096). This
also sets the recycling limit to N. Omit the option to start with the
original 24 props and let players spawn more. High counts are for testing.

```sh
make -C tests/network/arena test-network
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 48 256 512
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 48 256 512 --fixed-radius --no-prediction
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 256 512 1024 --motion-report
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 48 256 512 --round-robin
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 48 256 512 --raw-poses
python3 tests/network/arena/play.py --mode bench --loopback --seconds 10 --props 48 256 512 --lz4-report
make -C tests/network/arena benchmarks
build/network/arena/stress --steps 360 48 256 512 1024 2048 3072
build/network/arena/render_stress 48 256 512 1024
python3 tests/network/arena/play.py --mode profile --props 48 256 512 1024
python3 tests/network/arena/play.py --mode bench --seconds 10 --props 48 256 512 1024
python3 tests/network/arena/play.py --mode load --seconds 10 --props 48 256 512 1024
```

* `profile` runs the two standalone benchmarks on both machines. The
  simulation measures a full world step with 16 players after a one-second
  warm-up. The renderer repeats the same view at 1152 × 648 in a hidden
  window. It times 100 draws including GPU completion after 12 warm-ups.
* `bench` runs real headless network matches. `load` also draws both moving
  views offscreen. Rendered trials start their duration on the first full
  roster so different window startup times cannot end the host early.
  If the room never fills, the original launch deadline still applies.
  With seeded counts, both keep bodies moving with staggered
  impulses. `--loopback` runs both sets of eight clients locally without SSH.
  Server timing covers physics and queuing the 16 peers' updates. QUIC
  workers, polling and client processing are outside that interval. Frame
  timing includes the pump performed during drawing, interpolation,
  rendering and GPU completion. Measurements skip the first second.
* `traffic` uses Fieldwork's QUIC counters including acknowledgements and
  framing, excluding IP and UDP headers, averaged over all 16 clients.
  Measurement starts after warm-up with all clients present.
* `--lz4-report` separately times DHOP's LZ4 encoder on each queued
  replication packet before encryption. The estimate charges one byte per
  packet and keeps the raw bytes if compression expands them. Every block
  is decoded and checked. This option never changes actual traffic.
  Measure CPU and frame costs in a separate run without the observer.
* Logs under `build/network/arena/` include percentiles, counts over 16.67 ms,
  received snapshots and gaps. Each machine runs eight clients. Multiply
  the per-client payload by eight for traffic over the LAN. Use `--port`
  to run a separate match. Other traffic and GPU activity can affect timings.

## Read the telemetry

| HUD field | Meaning |
|---|---|
| RTT and P95 | Median and 95th percentile of the last 300 samples of QUIC RTT |
| PEER | The other human client's QUIC RTT as measured by the server |
| SHOT | Latest time from sending the firing input to receiving server shot acceptance |
| HIT | Latest time from that input to receiving a snapshot confirming damage |
| GAPS | Skipped snapshot sequence positions, including late or reordered states |
| LIVE | Connected Fieldwork clients, including spectators |

All times are milliseconds measured on the sending machine. The host player's
QUIC traffic stays local. Look at the **client window** for the Wi-Fi cost.
The SHOT and HIT measurements exclude waiting for the next input tick, display
scanout and mouse hardware. Each shot uses the first fresh fire request
accepted for that step. A missing shot acknowledgement can be recovered
from a snapshot. Missing packets can bias timing samples.

Each process owns one human and seven bot sessions. Each bot acts on received
snapshots. The host advances a 60 Hz authoritative simulation, receives input
at 60 Hz per client and distributes state at 30 Hz. Cosmetic recoil is local.
Damage and kills are authoritative.

## Movement under jitter

The host holds the last movement input for up to 200 ms. During that time
simulation ticks advance even if the input acknowledgement stays unchanged.
Each repeated step covers up to 11.5 cm. Replaying those steps again on the
client would cause a jump when delayed snapshots arrive together.

The client compares recent server ticks with their acknowledged command
numbers. For example, if the host advances four ticks but acknowledges only
one more command, three movement steps are already represented in its pose.
The client skips those steps when replaying pending movement. This estimate
expires after 200 ms and never changes the actual packet or shot acknowledgements.
The predicted body takes corrections immediately. The camera interpolates
between local steps and eases small corrections while mouse aim stays immediate.
Death, respawn and large corrections reset smoothing.

Each viewer reads Fieldwork's presentation clock once per frame for
remote players, prop sampling and aim. The six-frame actor buffer uses
the same clock as prediction corrections. Relay configures
`fw_net_config_t.playout` for 37.5–125 ms of target delay. An empty
buffer holds the newest pose. A server gap over 150 ms resets the clock
and the actor buffer. Shots report the displayed tick rounded to the
nearest simulation step. The host caps hit rewind at nine ticks (150 ms).
The 14 additional bot clients act on authoritative replicas and skip
the unused prediction work.

## Recheck both architectures

```sh
make -C tests/network/arena test
python3 tests/network/arena/play.py --mode check --seconds 60
python3 tests/network/arena/play.py --mode smoke --host neo --seconds 15 --capture
```

The check exchanges 65,536 float and 65,536 double encodings in each direction
over TCP, then runs a headless match with each host. It uses the same float
codec as the game. The bit test includes signed zeros, subnormals, infinities
and NaN payloads. The command decoder rejects out-of-range and nonfinite
gameplay values. The separate math check compares 36,000 steps of turning,
normalization, movement and collisions using the native builds. Floating-point
contraction is disabled. Different arithmetic results do not fail the bit test.

Use `--mode precision` or `--mode bench` for individual checks. Smoke mode
opens both windows and uses SDL's dummy audio driver on the remote Mac,
where CoreAudio may block at startup over SSH. Interactive play keeps native
audio. In automated matches the human slots shoot the floating
target, duel and then use the same controllers as the bots. Each process checks
that its clients see valid poses, receive updates and reach the requested
prop count or see drops during normal play. Two clients can receive
different deltas on the same tick. Optional captures are
read from the game's own framebuffers. Per-client logs include snapshot counts,
timings, and server-side kills, deaths and respawns. A hit is timed only if
its triggering shot is still identified in the received state.

Use the [transport check](../README.md) to measure the link independently.
