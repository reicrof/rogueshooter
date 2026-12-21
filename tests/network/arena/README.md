# Relay 149

A two-computer FPS for measuring input and shot latency on a trusted IPv4 LAN.
This standalone test uses Fieldwork's fixed simulation clock and random streams.
Its renderer, hit detection and UDP protocol live here. It does not change the
engine or add multiplayer to Second Shift.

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

Both desktops need a graphical login, C++17, make, pkg-config, OpenGL 2.1 and
a compatible SDL development package. Linux uses system SDL2, GL and the
sibling Fieldwork checkout. The Mac uses SDL3 and Apple Clang. SSH must already
have a trusted host key and noninteractive access. The game uses direct UDP.
Each run gets a random session ID and accepts the two designated IPs only.
There is no encryption or protection against hostile peers. Use a private LAN.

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

## Read the telemetry

| HUD field | Meaning |
|---|---|
| RTT and P95 | Median and 95th percentile of the last 300 input echoes, about five seconds |
| PEER | The other human client's rolling median RTT to the server |
| SHOT | Latest time from sending the firing input to receiving server shot acceptance |
| HIT | Latest time from that input to receiving a snapshot confirming damage |
| GAPS | Skipped snapshot sequence positions, including late or reordered states |
| LIVE | Connected UDP clients, including spectators |

All times are milliseconds measured on the sending machine. The host player's
UDP traffic stays local. Look at the **client window** for the Wi-Fi cost.
The SHOT and HIT measurements exclude waiting for the next input tick, display
scanout and mouse hardware. During held fire, each shot uses the most recent
input accepted by the server. A missing shot acknowledgement can be recovered
from a snapshot. Missing packets can bias timing samples.

Each process owns one human and seven bot sockets. Each bot acts on received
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

Other players use a separate clock over six snapshots. Its target delay
ranges from 2.25 to 7.5 ticks (about 38–125 ms) according to the gaps between
arrivals. If the buffer runs dry, the last known pose holds. Shot input
reports the tick displayed when aiming. The host still caps hit rewind
at nine ticks (150 ms).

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
opens both windows. In automated matches the human slots first aim at each
other and then use the same controllers as the bots. Optional captures are
read from the game's own framebuffers. Per-client logs include snapshot counts,
timings, and server-side kills, deaths and respawns. A hit is timed only if
its triggering shot is still identified in the received state.

Use the [transport check](../README.md) to measure the link independently.
