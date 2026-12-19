# Fieldwork mesh example

The shared Fieldwork checkout has already been updated. Run `make -C weapon-kit run` from RogueShooter. See the [artist workflow](ARTIST_GUIDE.md) for Blender and JSON authoring.

## Using the archive with another checkout

The archive includes an engine source patch, the weapon kit, a Blender library, a pre-exported GLB and rendered examples. It excludes Fieldwork itself, third-party SDKs, Python packages and local build outputs.

The included `fieldwork-mesh-parts.patch` targets clean Fieldwork commit `e9d5f8a4ecc251cd09329e0f5400e815aae7799b`. It excludes local replay changes. On that revision, place the unzipped files in a folder called `RogueShooter` next to `Fieldwork`. With the normal Fieldwork build prerequisites installed, run the following from `RogueShooter`. Skip the first two commands if your engine already provides `fw_renderer_load_parts`.

```sh
git -C ../Fieldwork apply --check ../RogueShooter/fieldwork-mesh-parts.patch
git -C ../Fieldwork apply ../RogueShooter/fieldwork-mesh-parts.patch
make -C ../Fieldwork fieldwork test-parts
make -C weapon-kit test
make -C weapon-kit run RECIPE=shotgun
```

If you use a different layout, set `ENGINE_DIR` to the absolute Fieldwork source path when running Make in the kit. Rebuild the game host and any dynamic modules together because the public rendering structures changed. The module ABI is 24.

Verified on Linux with Vulkan and Blender 4.0.2. The pre-exported example runs without Blender. The preview uses the normal desktop window manager. On an X11 desktop that waits indefinitely for window placement, `SDL_X11_FORCE_OVERRIDE_REDIRECT=1 make -C weapon-kit run` starts an unmanaged window. That mode may affect keyboard focus. For unattended checks use `make -C weapon-kit smoke` or `make -C weapon-kit gpu-test`.

[Watch the progression](examples/shotgun.mp4) · [Read the engine API guide](../../Fieldwork/docs/mesh-parts.md)
