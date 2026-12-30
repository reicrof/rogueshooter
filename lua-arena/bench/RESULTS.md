# Arena performance in C and Lua

**Use Lua for the rules, bot decisions and HUD. Keep large sets of moving objects in C and expose a batch operation.** For the offline duel, moving the rules to Lua added **2.00 µs per update** and **2.39 µs per full simulation tick** in the paired comparison. That full-tick difference uses **0.014% of a 16.67 ms budget**. Even with 16 pilots each firing every tick, the extra elapsed time was **22.06 µs**, or **0.13%** of that budget.

[Per-run data](runs.csv) · [How to repeat the test](README.md) · [C game](../arena.c) · [Lua game](../arena.lua) · [Lua host](../host.c)

## What the game author pays

The first table measures **elapsed microseconds** inside each callback. Lua includes command conversion, protected dispatch, the script, its calls back into Fieldwork and automatic collection. The HUD row isolates text formatting and command generation. The duel callback took about 6.3 times as long in Lua, starting from a fraction of a microsecond in C.

| Work per tick | C p50 | Lua p50 | Extra | C p99 | Lua p99 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Duel | 0.38 | 2.38 | +2.00 | 1.20 | 9.94 |
| HUD alone | 0.39 | 1.20 | +0.80 | 0.76 | 2.50 |
| 16 pilots, 5 shots/s each | 4.83 | 18.77 | +14.00 | 17.63 | 43.86 |
| 16 pilots, firing every tick | 14.02 | 32.45 | +18.38 | 19.77 | 60.08 |
| One-hour duel | 0.34 | 2.44 | +2.09 | 1.30 | 10.11 |

The second table measures **elapsed microseconds for the whole simulation tick**, including worker physics and waiting for the worker. Both versions ran headless as fast as possible. Late counts ticks longer than 1/60 second. Rendering and networking are outside the benchmark, so these measurements cannot predict displayed FPS.

| Simulation | C p50 | Lua p50 | Extra | C p99 | Lua p99 | Late C | Late Lua | Ticks each |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Duel | 11.93 | 14.20 | +2.39 | 23.13 | 31.65 | 0 | 0 | 162,000 |
| Duel with HUD | 12.21 | 15.37 | +3.00 | 22.91 | 32.61 | 0 | 0 | 108,000 |
| 16 pilots, 5 shots/s each | 27.93 | 42.50 | +15.07 | 47.05 | 85.04 | 0 | 0 | 54,000 |
| 16 pilots, firing every tick | 36.98 | 59.03 | +22.06 | 56.73 | 136.01 | 0 | 0 | 54,000 |
| One-hour duel | 12.64 | 15.39 | +2.74 | 29.34 | 35.17 | 0 | 0 | 216,000 |

- **No Arena overruns** in 594,000 measured ticks per language. The slowest full Arena tick took 3.94 ms in C and 6.48 ms in Lua. In the 16-pilot volley, Lua's per-run p99 ranged from 0.083 to 1.73 ms as system load changed.
- **Whole-process CPU cost** averaged 12.42 µs for the C duel and 15.48 µs for Lua per tick, taking the median of six run averages. The 16-pilot volley used 37.91 µs and 62.86 µs respectively. CPU time sums all threads.
- **One simulated hour** ended with matching published state after 216,000 measured ticks. Lua reported 34,170 bytes after full collection both before warm-up and after the run. The largest sample was 99,423 bytes. This checks retained Lua memory in this scenario and excludes native allocations.

## Where the cost grows

The following table uses **milliseconds**. CPU columns time the gameplay thread, excluding time when the scheduler paused it. Tick columns and late counts use the full elapsed simulation interval. The C baseline for all three projectile strategies is the same packed array. Each record stores two positions and two velocities. The benchmark updates those numbers and sums the results. The records have no collision, AI or rendering costs.

| Work per tick | C CPU p50 | Lua CPU p50 | Lua CPU p99 | Lua tick p50 | Lua tick p99 | Late C | Late Lua | Ticks each |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,024 position reads | 0.0055 | 0.173 | 0.247 | 0.191 | 0.462 | 0 | 0 | 14,400 |
| 16,384 position reads | 0.0805 | 2.804 | 3.737 | 2.838 | 4.396 | 0 | 0 | 2,880 |
| 1,024 records reused | 0.0015 | 0.119 | 0.164 | 0.136 | 0.282 | 0 | 0 | 14,400 |
| 1,024 fresh tables | 0.0015 | 0.382 | 0.554 | 0.401 | 0.848 | 0 | 0 | 9,000 |
| 10,000 records reused | 0.0097 | 1.105 | 1.350 | 1.138 | 1.738 | 0 | 0 | 5,400 |
| 10,000 fresh tables | 0.0099 | 4.539 | 10.580 | 4.579 | 10.784 | 0 | 78 | 3,600 |
| 50,000 records reused | 0.0478 | 5.839 | 7.655 | 5.944 | 7.709 | 0 | 3 | 1,440 |
| 50,000 fresh tables | 0.0559 | 61.308 | 92.794 | 61.413 | 105.698 | 0 | 900 | 900 |
| 50,000 records, one native call | 0.0571 | 0.073 | 0.105 | 0.094 | 0.398 | 0 | 0 | 7,200 |

**Repeated reads.** Fetching the positions of the same two bodies 16,384 times added about 2.71 ms of gameplay CPU per tick. The loop includes table indexing, handle validation, API calls and arithmetic. Cache positions within a tick or ask the engine for a group of results.

**Allocation.** At 10,000 records, reusing tables cut typical Lua CPU time from 4.54 to 1.11 ms. All 78 full-tick overruns with fresh tables occurred in rounds 1 and 2, when the host was busier. In 38 ticks, gameplay thread CPU time alone exceeded the budget. This case measures table construction, allocation and automatic collection together. It cannot identify individual garbage collection pauses.

**Batching.** At 50,000 records, fresh tables exceeded the CPU budget in **900 of 900 ticks**. Reuse brought the Lua loop down to 5.84 ms of CPU, with three full-tick overruns and no gameplay CPU overruns. Lua calling the same C loop once needed 0.073 ms of gameplay CPU and had zero full-tick overruns in 7,200 ticks. The sampled Lua heap reached 24.38 MiB with replacement and 11.42 MiB with reuse. The batched version stores the 1.53 MiB array outside the VM.

The [test binding](driver.c) keeps the entire array in C. The [Lua callback](stress.lua) receives a single checksum. This result assumes the script can leave the data there. Returning 50,000 Lua tables every tick would change the workload.

```lua
function arena.fixed_update()
    arena.result = advance_pool()
end
```

## How much confidence to place in the numbers

- The [runner](run.py) compared 8,315 matching per-tick snapshots in a separate pass over 13 workloads. It also checked the final state of all 79 timed pairs. Each language ran 653,220 measured ticks including the synthetic workloads. The 16-character cases exercise the example adapter's limit with offline pilots.
- Each repeated case used six paired runs, alternating which language ran first. The one-hour duel ran once per language. Columns show medians of run-level percentiles. **Extra** is the median of the six paired p50 differences, so it can differ from subtracting the displayed medians. Late counts include all runs. A median p99 can hide a slow run.
- This was a shared machine. Whole-machine activity measured during the processes ranged from 12% to 100%, with a median of 39%. The first duel pair had a 6.79 µs full-tick difference. The remaining five pairs ranged from 2.08 to 2.86 µs. The difference between two tiny native loop timings is particularly sensitive to load. The batch test demonstrates the value of keeping data in C and does not isolate the cost of a single Lua call.
- Linux 6.8.0-163, Ryzen 5 3600X, affinity to logical CPUs 1 and 2 on separate physical cores. GCC 13.3 compiled both clients with `-O3 -DNDEBUG`. Both used the same Fieldwork release SDK, worker physics and a 60 Hz fixed step. The Lua client used the system Lua 5.2.4 interpreter with default collection settings. Other Lua versions and JIT runtimes remain unmeasured.
- The installed release archive had SHA-256 `a1509807d3e06a4f58b801938fe6b76c99bf48a61db0ffb4e86d992d592c1dba`. The sibling checkout included local changes. The recorded command from the RogueShooter root was `zig build -Doptimize=ReleaseFast bench-lua -- --cpus 1,2 --wait-idle`.
