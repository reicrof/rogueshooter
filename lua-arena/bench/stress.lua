-- Extra workloads for the offline benchmark. The duel uses arena.lua unmodified.
local arena, kind, n, advance_pool = ...
local fw = require "fieldwork"
local atan2 = math.atan2 or math.atan
local actors = { arena.player.body, arena.bot.body }
arena.result = 0

if kind == "squad" or kind == "volley" then
    for _, x in ipairs({-6, 6, -12, 12, -3, 3, 9}) do
        for _, z in ipairs({12, -12}) do
            actors[#actors+1] = fw.character({x, 0.91, z})
        end
    end
    local index = {}
    for i, body in ipairs(actors) do index[body] = i end

    -- Everyone stays alive. A synchronized volley exercises all 16 traces.
    function arena.fixed_update(tick)
        local shoot = kind == "volley" or tick % 12 == 0
        for i, body in ipairs(actors) do
            local other = actors[i % 2 == 1 and i+1 or i-1]
            local x, y, z = body:position()
            local tx, ty, tz = other:position()
            local dx, dz = tx-x, tz-z
            local cmd = {
                yaw = atan2(dx, -dz), pitch = atan2(ty-y, math.sqrt(dx*dx + dz*dz)),
                x = (tick + i*7) % 90 < 45 and 0.5 or -0.5,
                jump = (tick + i*13) % 150 == 0
            }
            body:move(cmd, 6, 6.5)
            if shoot then
                local hit = body:trace(cmd, 60)
                arena.result = arena.result + (index[hit] or 0) * i
            end
        end
    end
elseif kind == "queries" then
    -- Repeated reads of two published transforms, no extra simulated actors.
    function arena.fixed_update()
        local sum = 0
        for i = 1, n do
            local x, y, z = actors[(i-1) % 2 + 1]:position()
            sum = sum + x + y + z
        end
        arena.result = sum
    end
elseif kind == "batch" then
    -- One native call, with a single numeric return value.
    function arena.fixed_update()
        arena.result = advance_pool()
    end
else
    -- Transient projectile records, no physics bodies or collision detection.
    local pool = {}
    for i = 1, n do
        pool[i] = { x=i, z=-i, vx=i%7-3, vz=i%5-2 }
    end
    local churn = kind == "churn"
    function arena.fixed_update()
        local sum = 0
        for i = 1, n do
            local p = pool[i]
            local x, z = p.x + p.vx, p.z + p.vz
            if churn then
                pool[i] = { x=x, z=z, vx=p.vx, vz=p.vz }
            else
                p.x, p.z = x, z
            end
            sum = sum + x + 2*z
        end
        arena.result = sum
    end
end
