# Rogue Shooter

Rogue Shooter is a first-person shooter built with Fieldwork, featuring Ragwings, Burrlings and an evolving weapon arsenal. Second Shift is the original station map; the existing `second-shift` source and executable paths are retained.

Keep the [Fieldwork checkout](../Fieldwork/) next to this repository. Put Zig 0.16.0 and Python 3 on PATH. Run these commands from the Rogue Shooter repository root.

| Command | Result |
| --- | --- |
| `zig build -j4` | Build [Rogue Shooter](second-shift/README.md) in `zig-out/bin/second-shift/` |
| `zig build run` | Launch Rogue Shooter |
| `zig build -j4 all` | Build the games, weapon tools and checks |
| `zig build -j4 test` | Run the Rogue Shooter checks offscreen |
| `zig build -j4 test-effects` | Check spatial audio, decals and volumetric lighting offscreen |
| `zig build -j4 -Doptimize=ReleaseFast package` | Create the release archive in `zig-out/` |

Zig builds Fieldwork, SDL3 and the shader compiler from source. The first build downloads the engine's pinned dependencies. Python generates the weapon catalog. Rendering uses Vulkan on Linux and Windows and Metal on macOS.

**F11** cycles through the compact frame/network panel in the top-right corner, wireframe and normal view. Offline diagnostics encode a full authority snapshot: entity motion and components, inventory and weapon state, health and timers, rooms, wardens, minions, freight, active fragments and engine effects. The total includes fragmentation and Fieldwork message framing; it is an uncompressed baseline per peer, before transport overhead or future delta compression. Estimated outgoing KB/s per peer uses snapshot bytes × 20 updates/s ÷ 1000; the panel marks this offline send rate as assumed.

Use `zig build -h` for individual projects and checks. The [startup comparison](tests/loading/README.md) covers both Rogue Shooter and Foundry. Build standalone Foundry from the [Fieldwork root](../Fieldwork/docs/build.md).
