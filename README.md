# RogueShooter

Keep the [Fieldwork checkout](../Fieldwork/) next to this repository. Put Zig 0.16.0 and Python 3 on PATH. Run these commands from the RogueShooter root.

| Command | Result |
| --- | --- |
| `zig build -j4` | Build [Second Shift](second-shift/README.md) in `zig-out/bin/second-shift/` |
| `zig build run` | Launch Second Shift |
| `zig build -j4 all` | Build the games, weapon tools and checks |
| `zig build -j4 test` | Run the Second Shift checks offscreen |
| `zig build -j4 -Doptimize=ReleaseFast package` | Create the release archive in `zig-out/` |

Zig builds Fieldwork, SDL3 and the shader compiler from source. The first build downloads the engine's pinned dependencies. Python generates the weapon catalog. Rendering uses Vulkan on Linux and Windows and Metal on macOS.

Use `zig build -h` for individual projects and checks. The [startup comparison](tests/loading/README.md) covers both Second Shift and Foundry. Build standalone Foundry from the [Fieldwork root](../Fieldwork/docs/build.md).
