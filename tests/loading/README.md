# Vulkan and asset loading in Second Shift and Foundry

Preparing assets on one worker and skipping SDL’s temporary Vulkan device probe reduced time to the first completed frame by **244 ms in Second Shift** and **159 ms in Foundry**. All timings are offscreen on Linux.

| Median first completed frame | Stock | Asset worker only | SDL fix only | Both | Reduction |
|---|---:|---:|---:|---:|---:|
| Second Shift title | 576.8 ms | 467.2 ms | 448.4 ms | 332.7 ms | 42.3% |
| Foundry room in Concourse | 601.6 ms | 574.1 ms | 474.3 ms | 442.2 ms | 26.5% |

With the asset worker already enabled, the SDL fix saved a further **134.4 ms** in Second Shift and **131.9 ms** in Foundry. Both games were faster in all 20 paired comparisons. The maximum wait to join the worker with both changes enabled was 0.002 ms.

| Game and configuration | Vulkan instances | Device median | Game init median | First frame p95 |
|---|---:|---:|---:|---:|
| Second Shift, stock | 2 | 346.3 ms | 213.9 ms | 594.0 ms |
| Second Shift, worker | 2 | 356.5 ms | 81.9 ms | 478.3 ms |
| Second Shift, SDL fix | 1 | 213.4 ms | 217.2 ms | 461.8 ms |
| Second Shift, both | 1 | 224.3 ms | 80.7 ms | 348.3 ms |
| Foundry, stock | 2 | 341.1 ms | 210.9 ms | 611.5 ms |
| Foundry, worker | 2 | 347.2 ms | 178.1 ms | 593.5 ms |
| Foundry, SDL fix | 1 | 212.3 ms | 209.9 ms | 492.5 ms |
| Foundry, both | 1 | 212.4 ms | 177.7 ms | 450.4 ms |

The [SDL change](../../../Fieldwork/tools/sdl/README.md) applies when creating an explicitly selected Vulkan device. Support queries and automatic backend selection retain full probing. Fieldwork selects Metal on macOS.

## What runs in parallel

Fieldwork reads and imports the selected map, rigid parts, baked animated models and PNGs on one worker. The main thread creates the renderer and then runs the usual game initialization, including GPU uploads, map placement, physics setup and game callbacks. The public API is documented in [Loading at startup](../../../Fieldwork/docs/assets.md#loading-at-startup).

A separate instrumented launch counted prepared files, consumed surfaces and temporary storage at the end of the worker. Second Shift used its map, 15 rigid libraries and four animated models. Shotgun parts were requested twice and decoded once. Foundry used the Concourse map, both atlases and the fox model.

| Game | Files prepared | PNG surfaces used | Import arena plus RGBA pixels | Map arena |
|---|---:|---:|---:|---:|
| Second Shift | 20/20 | 15 | 79.0 MiB | 10.6 MiB |
| Foundry | 4/4 | 3 | 8.1 MiB | 1.9 MiB |

These are used bytes from the arenas and surface pitches. They exclude driver allocations, allocator overhead and transient decoder storage. The map passes to the game through the normal activation path. The temporary batch is released at the end of initialization.

## Method

The [raw data](combined.csv) covers 160 launches on Linux with a Ryzen 5 3600X, GeForce RTX 3060 Ti and driver 620.73.04. Fieldwork and RogueShooter worktrees started at `4a77b05` and `3a20f7e`. Both static SDL 3.4.16 libraries used matching CMake Release options and sources based on `fa2c02bb6`. Both games used release Fieldwork, worker physics, fixed frames, offscreen Vulkan and dummy audio. Foundry starts in the playable Foundry room with the Concourse lighting preset and no saved preferences.

The [harness](benchmark.c) clears only `config.preload` for serial loading. Two executables per game link the same objects against the different SDL libraries. The harness counts calls to `vkCreateInstance` via the Vulkan resolver. The [driver](run.py) checks every count and compares complete RGBA first-frame captures before timing. All four configurations matched byte for byte in each game.

Each configuration received an additional untimed warm-up. Twenty rounds per game rotate all four conditions through a balanced ordering. Each sample runs in a fresh process with a warm shared cache. The timer starts immediately before `fw_game_with_display` and stops after the first submission reaches GPU idle. Process creation, shutdown, presentation, earlier room selection menus and input latency are outside this interval. Medians are independent and p95 uses nearest rank.

The [earlier asset-only experiment](timings.csv) had 24 pairs and a different stock SDL build. The comparisons above use only the matched four-way run.

## Reproduce

Use Linux, GNU ld, Python 3.10+, Vulkan headers and the matching SDL releases. Run from Fieldwork with RogueShooter beside it. Set `STOCK_SDL` and `FIXED_SDL` to two absolute static library paths. In these worktrees the following paths are ready.

```sh
set -eu
STOCK_SDL="$PWD/build/sdl/stock-sdk/lib/libSDL3.a"
FIXED_SDL="$PWD/build/sdl/patched-sdk/lib/libSDL3.a"
make -j6 MODE=release fieldwork
for variant in stock single; do
  lib="$STOCK_SDL"
  if [ "$variant" = single ]; then lib="$FIXED_SDL"; fi
  make -j6 -f Makefile -f ../RogueShooter/tests/loading/benchmark.mk MODE=release \
    -W build/release/startup-bench.o SDL_LIBS="$lib" BENCH_SUFFIX="-$variant" \
    "build/release/startup-bench-$variant"
  make -C ../RogueShooter/second-shift -j6 -f Makefile -f ../tests/loading/benchmark.mk \
    SDK="$PWD/build/release" OUT=build/parallel -W build/parallel/startup-bench.o \
    SDL_LIBS="$lib" BENCH_SUFFIX="-$variant" "build/parallel/startup-bench-$variant"
done
FW_TEST_OFFSCREEN=1 python3 ../RogueShooter/tests/loading/run.py build/combined.csv --compare-sdl --pairs 20
```

## Platform checks

- Linux x64 passed the Make and Zig offscreen startup and Foundry smoke checks, including failure handling, reopening the device, support queries, automatic selection and loader ownership. Second Shift passed the menu, weapons and Kiln Row checks.
- Both Windows x64 games and the SDL check cross-linked with Zig 0.16.0. Under Wine 10 on the RTX 3060 Ti, the SDL startup checks, Foundry animated smoke test and Second Shift menu check passed. Native Windows presentation remains untested.
- Apple Silicon cross-compilation covered the two SDL C files, the changed engine and Foundry C sources, the startup check and Second Shift game objects. The renderer selected Metal. All 40 Second Shift shader stages translated to MSL with `main0` using the Fieldwork SPIRV-Cross binding mapping. The Linux host has no Apple SDK or Metal runtime, so native linking, shader compilation by Metal and rendering remain unverified.

## Earlier asset loader checks

Fieldwork passed the focused prefetch, API, module, assets, reload, asset reload, parts, PBR, HDR, rooms, checkpoint, editor and replay groups. The prefetch fixture passed AddressSanitizer with leak detection, UBSan and a separate ThreadSanitizer run. Second Shift passed the offscreen menu, weapons and Kiln Row checks.

GPU tests reported leaks at process exit. With the same NVIDIA driver selection and isolated system bus on both revisions, LeakSanitizer reported identical counts on the unmodified Fieldwork revision and the implementation. The assets and PBR groups each reported 496 bytes in four allocations. The module group reported 2,976 bytes in 24 allocations. All three passed ASan and UBSan with leak detection disabled. The timed runs used the normal Vulkan driver selection.

Rebuild the SDK and clients together. Adding the startup configuration advances the game plugin ABI to 49. This worktree also uses a designated initializer in the weapon kit to compile against the current Fieldwork part batch structure.
