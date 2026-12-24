# Weapon kit setup

Build on Linux with Make, Python 3, a C compiler, a C++ linker, SDL3 and a current Fieldwork engine SDK. Rendering needs Vulkan. The comic and Forge examples also need `glslc`. The supplied GLBs work without Blender.

From the RogueShooter root, use a sibling Fieldwork checkout to build the SDK once.

```sh
make -C ../Fieldwork -j6 fieldwork
make -C weapon-kit test
make -C weapon-kit smoke gpu-test comic-test forge-test
make -C weapon-kit run RECIPE=shotgun
```

With a [standalone SDK](../second-shift/README.md#using-a-standalone-sdk), skip the engine build and set `SDK` to the absolute directory containing `libfieldwork.a`, `include/`, `shaders/` and `assets/`. Use a fresh output directory when switching SDKs.

```sh
export SDK=/path/to/release
make -C weapon-kit OUT=build/release test smoke gpu-test comic-test forge-test
```

The kit uses the shared [Make settings](../fieldwork.mk). SDL3 development files can come from `pkg-config` or from explicit `SDL_CFLAGS` and `SDL_LIBS`. Set `GLSLC` for a shader compiler outside the PATH. Tests capture frames offscreen. Interactive previews and recordings use desktop windows.

See the [artist workflow](ARTIST_GUIDE.md) for Blender and JSON authoring.
