# Reproducing the Arena benchmarks

[Measured results](RESULTS.md) · [Per-run CSV](runs.csv)

Run these commands from the RogueShooter root. Zig builds the engine and both benchmark programs together. Install Python 3, pkg-config and the Lua 5.2 development package.

```sh
zig build -Doptimize=ReleaseFast bench-lua -- --quick
zig build -Doptimize=ReleaseFast bench-lua
```

The first command checks the drivers and all the workloads with short runs. Use the second for performance data. The Linux run can restrict both executables to a pair of physical cores, wait for lower system load before each pair, and save a separate CSV.

```sh
zig build -Doptimize=ReleaseFast bench-lua -- --cpus 1,2 --wait-idle --output ../zig-out/bin/lua-arena/local.csv
```

Choose CPUs that are available on the machine. Before each pair the optional wait checks the last half-second of machine-wide activity and proceeds when it falls below 50%. The whole suite shares a 60-second wait allowance. Background activity can still change during a run. Running the benchmark creates no window, connects to no server and uses no GPU. The worker physics check must succeed.

## What actually runs

The [driver](driver.c) compiles twice to exercise the real static functions in [arena.c](../arena.c) and [host.c](../host.c). The same scripted input generator feeds both executables. The Lua host converts those inputs into a command table and calls [arena.lua](../arena.lua) through its normal protected dispatch. [stress.lua](stress.lua) replaces the update only for the extra stress cases.

| Case | Work on every logical tick |
| --- | --- |
| duel | Two pilots with the Arena rules. A 900-tick input cycle includes aimed bursts, strafing, diagonal movement, jumps and a period when the player stops firing. The bot keeps aiming, moving and firing. Death, respawn and scoring all remain enabled. |
| hud | The duel plus one HUD callback that formats the text and emits the crosshair and text quads. This measures CPU command preparation without GPU submission. |
| squad | Sixteen physical characters, each tracking another character, strafing and jumping. All shoot together every 12 ticks, equivalent to five shots per second per character. They stay alive to keep the workload constant. |
| volley | Same 16 characters with 16 traces on **every** tick. Every trace checks fixed cover and the other 15 capsules. At 60 Hz that is 960 traces and 14,400 candidate capsule tests per simulated second. |
| queries | Repeated reads of two published transforms through the game API. Both versions sum the three position components. Counts represent calls, not unique entities. |
| reuse | Update simple two-axis projectile records and accumulate a checksum. Lua modifies four-field tables in place. C updates a contiguous array of four doubles. |
| churn | Same arithmetic and C baseline. Lua replaces each record with a new four-field table on every tick. This measures allocation, table construction and collection together. |
| batch | Lua calls a benchmark-only C function once to update 50,000 records. The function uses the same C array and arithmetic as the native game. Only a checksum crosses back to Lua. |
| soak | One additional uninterrupted duel per language, with 216,000 measured ticks, equivalent to one simulated hour at 60 Hz. |

The synthetic query and projectile cases retain two physics bodies. The records have no individual colliders, queries, AI or rendering. The 16-character cases are offline stress tests. They do not include networking, replication or multiplayer prediction.

## How to read a run

Each pair starts two new processes sequentially. Six measured rounds alternate C first and Lua first and reverse the scenario order. Each case has its own warm-up and sample count in [run.py](run.py). A separate verification pass compares per-tick published positions and velocities, gameplay fields, HUD command hashes when applicable, and the relevant stress checksum. Timed pairs compare the final published state after physics. A mismatch, a failed callback or an incomplete sample file stops the run.

The driver records nanosecond intervals in a preallocated buffer, writes it after timing stops and keeps per-run summaries. The default locations are `build/bench/runs.csv` and `build/bench/quick.csv`.

- **gameplay** times the rule callback including any native helpers, command marshaling and automatic Lua collections. Scripted input generation is outside this interval. Both sides pay the same monotonic clock measurement cost.
- **gameplay_cpu** measures CPU time on the calling thread for the synthetic cases. It brackets the two elapsed-time readings as well as the callback, so it has a small additional timer cost. It excludes waits while the thread is descheduled.
- **hud** covers only the HUD callback in the HUD case.
- **total** runs from the start of one fixed update to the next. It includes scripted input, gameplay, optional HUD work, timing instrumentation, the engine loop, worker scheduling, the physics solve and publication. Headless fixed-frame mode runs as fast as possible. It does not sleep to meet the 60 Hz schedule.
- **process_us_per_tick** divides process CPU time over the entire measured span by the tick count. It includes all threads. This field repeats on each metric row. **machine_busy_pct** estimates whole-machine activity during the process including warm-up, when Linux exposes the counters.
- **mean, p50, p95, p99, p999 and max** are per-run microseconds. Quantiles use nearest rank. **late** counts intervals above 1/60 second for that specific metric. Only the total rows count full simulation overruns. These are budget comparisons, not observed dropped display frames.
- **heap_start, heap_sampled_max, heap_end** are Lua-reported bytes. Start and end are after full collections outside the timed interval. The sampled maximum checks every 64 ticks including warm-up and can miss peaks. The C rows use zero as a placeholder. These values exclude native memory and do not measure process RSS.

Each printed p50 and p99 is the median of the individual runs’ percentiles. The delta is the median of the within-pair differences in p50. This can differ slightly from subtracting the two displayed medians. The `verified` column repeats the size of the single preflight pass for that case. The soak checks only the final state. Count ticks once per language using the `total` rows.
