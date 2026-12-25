# Build the weapon kit

Keep Fieldwork and RogueShooter side by side. Run from the RogueShooter root with Zig 0.16.0 and Python 3. Zig builds the shared engine, SDL, shaders and catalogs for the selected target.

```sh
zig build weapon-kit comic forge
zig build test-weapon-kit
zig build test-preview test-weapon-gpu test-comic test-forge
zig build preview -- shotgun
```

The preview and inspector live under `zig-out/bin/weapon-kit/`. The comic and forge programs share `zig-out/bin/outpost/`. Append `-Doptimize=ReleaseFast` before any `--` for optimized builds.

See the [artist workflow](ARTIST_GUIDE.md) for Blender and JSON authoring.
