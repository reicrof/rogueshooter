# Lua as Fieldwork’s game API

**I would ship an optional Lua game runner alongside the C SDK.** A game author would supply Lua files and assets. Fieldwork would ship the executable, including the bindings. Budget **3–5 engineer-weeks** for a reusable offline version and **6–10 weeks total** for an online shooter with Crosswind’s gameplay and the existing native networking services.

[Lua game](arena.lua) · [C game](arena.c) · [Lua adapter](host.c) · [Scripted checks](check.lua) · [C vs Lua timings](bench/RESULTS.md)

### Compare the same duel in C and Lua

[arena.c](arena.c) runs directly on Fieldwork. It includes its own bindings, physics queries, drawing and session setup. [arena.lua](arena.lua) delegates those responsibilities to [host.c](host.c). The script is shorter because the host supplies those helpers. C games could also share a library of these functions.

| Gameplay | Native C | Lua |
| --- | --- | --- |
| Spawn | [pilot](arena.c#L70) | [pilot](arena.lua#L8) |
| Walls and cover | [init](arena.c#L93) | [init](arena.lua#L18) |
| Damage and score | [fire](arena.c#L184) | [fire](arena.lua#L31) |
| Movement and respawn | [update](arena.c#L200) | [update](arena.lua#L45) |
| Aim and strafe | [bot_command](arena.c#L220) | [bot_command](arena.lua#L57) |
| Both pilots per tick | [step](arena.c#L234) | [fixed_update](arena.lua#L68) |
| Health and score display | [hud](arena.c#L320) | [hud](arena.lua#L73) |

## What works today

This directory is an independent experiment using the sibling Fieldwork checkout. It adds no Lua dependency to Fieldwork or Second Shift. The reference is [Fieldwork’s Arena, called Crosswind](../../Fieldwork/src/arena/arena.c). [Relay 149](../tests/network/arena/README.md) is a separate networking experiment.

The **80 lines of Lua** build the same 11 collision boxes, place two pilots at opposite ends of the central lane, control a strafing bot and decide when shots, damage, deaths and respawns happen. Both pilots use the same update function. Changing damage, times, cover placement, the bot or the HUD text takes a script edit and restart.

The **C adapter** includes a small FPS framework. They set up the VM, translate input into commands, validate character handles, implement movement and a cover-aware capsule trace, follow the player, draw boxes and a crosshair, and run the engine. These helpers are part of this example. Stock Fieldwork does not provide a Lua module yet. The split is useful for another FPS, but a different genre still needs API work.

### Try it

From the RogueShooter root, with Zig 0.16.0, pkg-config and Lua 5.2 development headers installed, run the following on Linux.

```sh
zig build test-lua-script     # headless simulation with worker physics
zig build test-lua     # six offscreen frames, checks draw submission
zig build run-lua      # interactive window, only on explicit launch
zig build test-arena-c   # same offscreen check for the standalone C game
zig build run-arena-c    # interactive C game, no Lua dependency
zig build -Doptimize=ReleaseFast bench-lua     # headless comparison, requires Python 3
```

Move with **WASD**, aim with the mouse, hold **left click** to shoot, press **Space** to jump and **Esc** to quit. Click to recapture the pointer after losing focus. The bot fires once a second. The center lane is open, while the tall side barriers block shots.

Only the Lua targets require the Lua 5.2 development package and `pkg-config lua5.2`. The host opens the standard libraries. **Run only trusted local scripts.** The original duel has no network connection, downloads, audio, persistent saves or automatic reload. The optional [entity examples](#entity-examples) use checkpointable worlds and replay.

## Entity examples

With an entity-enabled Fieldwork SDK, the same Arena executable has a headless `--rules` mode. [Pressure plates](plates.lua) and [an ordered fetch quest](quest.lua) are independent games. Each declares its own schemas before map loading, then runs through [the session callbacks](rules.h) using [the same API](entities.h). The original shooter bindings and controls are unchanged. A checkout without the event header still builds the duel.

For the complete comparison, set `FW_LUA_ARENA` to the absolute path of this directory. From the entity-enabled Fieldwork root run the following command on Linux with Python 3.12, Zig 0.16 and Lua 5.2 development files.

```sh
FW_LUA_ARENA=/path/to/RogueShooter/lua-arena \
    python3 tools/test_quiet.py --optimize ReleaseFast test-entity-clients
```

This builds one package and stages private copies of the clients, maps, scripts and checkpoint slots. It compares the two native programs with this host, including a crate rule, two changes of panel order, an alternate cell and fresh-process replay. The same command exercises the original duel and [history and performance cases](rule_checks.lua). Without `FW_LUA_ARENA` the SDK check builds only native clients. The optional scripting package stays outside the engine.

To run an individual example from this directory, use a path to a fresh build of `host`, a writable temporary directory and the extracted SDK.

```sh
export FW_TEST_OFFSCREEN=1
for mode in record play; do
    "$HOST" --rules "$PWD/plates.lua" "$SDK/bin/assets/maps/concourse.glb" \
        "$mode" "$TMP/plate.rec" "$TMP/plate.slot"
done
```

### Writing a rule

```lua
local fw = require "fieldwork"
local Counter = fw.component("demo.counter", 1, {{"total", "uint", max=100}})
local Hit = fw.event("demo.hit", 1, {{"target", "entity"}}, 64)

local function published()
    for hit in fw.each(Hit) do
        local value = fw.get(hit.target, Counter, "total")
        if value and fw.live(hit.target) then
            assert(fw.write(hit.target, Counter, {total=math.min(value+1, 100)}))
        end
    end
end
```

Declare types at file scope. Return a table with `init`, `restore`, `fixed_update` and, when declaring events, `published`. Bind IDs and tags in `init`, rebuild them in the read-only `restore` callback and store progress in components. Return true on the last scripted tick. The host hashes the entry script via Fieldwork's gameplay file, so keep the rule in that file. Scripts are trusted local code. The example runs one map per process and has no HUD or interactive movement.

| Operation | Contract |
| --- | --- |
| `fw.component(key, version, fields)`, `fw.event(key, version, fields, capacity)` | Ordered field declarations support `bool`, `float`, `uint`, `enum` with choices, `vec3`, `color`, `entity` and `reference`. Add bounds, defaults and `authored=true` for GLB values as needed. Use only runtime fields on events. |
| `fw.spawn(place)`, `fw.resolve(uuid, place)`, `fw.live(id, place)`, `fw.destroy(id)` | Default placement is zero. Handles preserve all 64 bits and work as table keys. Never use numeric conversions. Destruction is deferred. |
| `fw.attach(id, Type, initial)`, `fw.has`, `fw.get`, `fw.write`, `fw.detach` | Read a snapshot or one field. Write a validated table of changed runtime fields. An invalid patch cannot partially update the component. Complete queries before changing membership. |
| `fw.tag(name)`, `fw.add_tag`, `fw.has_tag`, `fw.remove_tag`, `fw.match(tag, Type, place)` | Cache the token at binding time. Iterate live members with optional type and placement filters. |
| `fw.attach_box(id, center, half)`, `fw.box_center(id)`, `fw.points(samples, origin)`, `fw.in_box(id, points)` | Each sample is an ID and a position triple. Supply eligible points after game movement. The query uses strict box faces and the placement of the box. The small sample path tests each supplied point. |
| `fw.emit(Type, payload, scope)`, `fw.each(Type, scope)` | Check the emission result for overflow. During publication, iterate payload, tick, sequence and scope. Omit scope to read the whole type. Emissions during consumption wait until the next tick. |

All iterators and point batches expire at the end of the callback. Only IDs and copied values cross the language boundary. The VM is never part of a save. This sample host reserves 256 entity slots, supports up to 32 declared types with 64 fields each and stops a runaway recording after 100,000 ticks. The benchmark uses a larger registry for its synthetic load.

## How much work remains?

These are planning estimates for one engineer familiar with Fieldwork, building on the existing SDK and game services. A week is five working days. The first two rows are alternative goals. The third extends the second.

| Goal | Effort | What ships |
| --- | ---: | --- |
| Script only the rules of the current C game | 3–6 days | Keep the existing launcher, pawn records, weapons, rendering and connection handling. Call Lua for cooldowns, damage, scoring and respawns. Test against the original rules. |
| Let an author build a small offline game without compiling C | 15–25 days | A packaged Linux runner, configurable controls, entity and physics helpers, camera, geometry, basic HUD and effects, diagnostics, tests, examples and a second small game that uses the same executable. |
| Support a Crosswind-style multiplayer game | +15–25 days | Add typed commands and replicated records, a server rules callback, client prediction integration, compensated traces, lifecycle handling, and regression tests. Keep the native launcher, lobby, voice and transport. |

**Offline breakdown.** Allow 3–5 days for a pinned Lua build, source loading, action declarations and protected callbacks. Allow 4–6 for entity lifetimes, collision queries, contacts and movement. Allow 4–7 for a reusable camera, draw batches, HUD, assets and basic sound playback. Allow 4–7 for error handling, memory checks, documentation and a second game. That last game should be something different, such as a pickup race, so it exposes any remaining per-game C work.

**Online breakdown.** Allow 4–6 days for schema validation and native records, 5–8 for authoritative updates, hit history and prediction, 3–5 for joining, leaving, reconnects and presentation events, and 3–6 for tests with latency, loss, respawns, input replay and seat reuse. The low end assumes reuse of Crosswind's movement and existing service code. A fully scriptable lobby, menu toolkit or voice pipeline falls outside this range.

| Optional work beyond those milestones | Additional effort | Why |
| --- | ---: | --- |
| Offline reload during development | 1–2 weeks | Stage new code, validate it, preserve compatible state and keep the old game running if loading fails. |
| Offline checkpoints, rewind and deterministic replay | 2–4 weeks | Put persistent fields in the relocatable world, rebind handles and verify the restored simulation on the next tick. |
| Authored maps and F12 integration | 1–2 weeks | Generate the editor catalog, validate properties and build replacement levels without changing the live one on failure. |
| Other desktop targets and distribution | 1–2 weeks | Stage runtime files, build with Zig, test Windows and macOS and ship a matching runner. |

With all four options, plan for roughly **11–20 engineer-weeks** including the online milestone. This excludes porting Second Shift, exposing every renderer feature, and supporting untrusted mods. A full SDK replacement needs a separate inventory of the games being migrated.

## Where the language boundary belongs

[Crosswind’s launch code](../../Fieldwork/src/arena/launch.c#L207) already builds a [game configuration and a callback table](../../Fieldwork/src/fieldwork/game.h#L285). Second Shift [composes the same callbacks](../second-shift/station.c). A Lua runner can implement this table once. There is no need for a second game loop.

| Game author writes | Runner or engine owns |
| --- | --- |
| A returned table of game callbacks, action defaults and assets | Read the declarations **before** creating the session. Install bindings, then call Lua initialization. This prototype hardcodes the action map. |
| `arena.fixed_update(tick, input)` | Sample held actions and latch edges. Run one protected Lua call per active tick on the main thread. Return the native world from `physics_tick` for the worker. |
| `body:move(cmd, speed, jump)`, `body:trace(cmd, range)` | Resolve the full [64-bit entity ID](../../Fieldwork/src/fieldwork/entity_id.h) on each use. Read published poses and contact normals. Queue velocity. Keep raw pointers out of the game API. |
| HUD content, camera target and visual choices | Interpolate poses and build batches in native frame storage. A scene may be built more than once per tick. Drawing must never advance simulation. |

Crosswind’s six C files contain 2,277 lines and reference 99 distinct `fw_*` call names, including helpers and macros. The sample exposes ten Lua operations. For example, a single `move` call normalizes diagonal speed, checks ground contact, preserves vertical velocity and moves relative to yaw. Reuse these helpers across shooters and keep a separate, smaller set of general operations available to other genres.

### The multiplayer difference

The offline script uses `pilots[body]` to find the player hit by a shot. In the online version I would keep the same rule and change how the host supplies a validated hit. A proposed server callback could look like this.

```lua
-- Proposed online API. The example executable implements only offline play.
function arena.server_tick(match, tick)
    for p, cmd in match:players_in_seat_order() do
        if p.hp == 0 and tick >= p.respawnAt then
            p:respawn(p.start)    -- teleport, clear motion, advance life
            p.hp = 100
        end
        if p.hp > 0 then
            p:move(cmd, 6, 6.5)
            if cmd.fire and tick >= p.nextShot then
                p.nextShot = tick + cooldown
                local victim = match:trace_shot(p, cmd, 60)
                if victim then
                    victim.hp = math.max(0, victim.hp - 25)
                    if victim.hp == 0 then
                        p.score = p.score + 1
                        victim.respawnAt = tick + respawn
                    end
                end
            end
        end
    end
end
```

Three details drive the online estimate.

1. **State has a layout.** [Replication](../../Fieldwork/src/fieldwork/replication.h) reads declared fields at native offsets. Start with the existing [Pawn and Command declarations](../../Fieldwork/src/arena/arena.c#L34). Later let games declare ordered fields once, validate them at startup and expose typed accessors. Replicate HP, score and the life counter. Keep cooldowns and respawn deadlines private to the server. A life change must reset interpolation.
2. **Input can run more than once.** [Prediction](../../Fieldwork/src/arena/arena.c#L111) restores a position, velocity and grounded flag and replays pending movement. Share that movement implementation. Never rescore a hit or replay audiovisual effects while reconciling. The server accepts commands, never a client-supplied victim.
3. **A shot refers to a past view.** Preserve aim and the viewed tick with the fire event. [Crosswind’s trace](../../Fieldwork/src/arena/arena.c#L258) checks fixed cover, caps history by measured delay plus an allowance and a hard 150 ms limit, then checks peer and life before damage. [After physics](../../Fieldwork/src/arena/arena.c#L492), update history at 60 Hz and publish at 20 Hz. These are separate from the offline rewind feature.

### State, errors and iteration

Use one Lua state per session. Keep the VM, callback references and resource handles outside the world. The sample keeps HP in ordinary Lua tables because it has no saves. For checkpointable games, expose persistent values through typed world records, use engine random streams, and rebuild Lua views after restore. Never put the VM heap in a checkpoint. Include script and schema revisions in compatibility checks.

For offline development, [gameplay_file and load_data](../../Fieldwork/src/fieldwork/game_assets.c#L23) offer a watched entry file with a content hash. Use a bundled script or include the contents of required modules in that identity. Validate a candidate before committing it. A callback error during an update can happen after writes, so the sample prints a traceback and stops. Crosswind sets `live_session`, which rules out local timeline operations and hot replacement during a match.

## Evidence from this checkout

The C adapter used the public Fieldwork debug SDK, SDL3 and Lua 5.2.4 on Linux. The headless script checked the 12-tick fire interval, four hits to kill, a single score increment, 90 ticks to respawn, cover, range, bot aim, walking, jumping and handle identity. The offscreen test submitted frames using Vulkan on llvmpipe. A separate ASan/UBSan build instrumented the adapter only. Syntax errors and failures in initialization and update produced tracebacks and a nonzero exit.

The [release benchmarks](bench/RESULTS.md) compare the two implementations with identical inputs. They cover the duel, HUD, 16 simultaneous shooters, repeated engine calls, allocation pressure and a one-hour simulation. The [reproduction guide](bench/README.md) explains the checks and how to run a shorter smoke test.

The entity examples exercise two additional rule sets in one host. A future online experiment could move Crosswind’s scoring and respawn rules behind the server callback while preserving its existing command format and native prediction.
