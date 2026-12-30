-- Drive the actual game callbacks with deterministic input and worker physics.
local fw = require "fieldwork"
local arena = dofile("arena.lua")
local step, bot = arena.fixed_update, arena.bot_command
local shot, delay = fw.ticks(200), fw.ticks(1500)
local kill = 3 * shot
local back = kill + delay
local idle = function() return {} end

function arena.fixed_update(tick, input)
    local p, enemy = arena.player, arena.bot
    if tick == 0 then
        assert(shot == 12 and delay == 90, "these checks use the 60 Hz SDK")
        assert(not input.fire and input.x == 0 and input.z == 0)
        assert(not pcall(fw.character, {0, 0.91, 0}), "spawn must be init-only")
        assert(not pcall(p.body.teleport, p.body, {0, 0/0, 0}), "NaN must be rejected")
        assert(p.body:trace(input, 60) == enemy.body, "handle identity")
        assert(p.body:trace(input, 10) == nil, "out of range")
        assert(p.body:trace({yaw = 0.2}, 60) == nil, "off target")
        arena.bot_command = idle
    end

    if tick <= kill then
        input.fire = true
        step(tick, input)
        local hits = math.floor(tick / shot) + 1
        assert(enemy.hp == 100 - 25 * hits, "damage or cooldown at tick " .. tick)
        assert(p.score == (tick == kill and 1 or 0))
        local _, flash = arena.hud(tick)
        assert(flash == (tick % shot < fw.ticks(110)))
    elseif tick < back then
        step(tick, input)
        assert(enemy.hp == 0 and p.score == 1 and not p.body:trace(input, 60))
    elseif tick == back then
        step(tick, input)
        assert(enemy.hp == 100 and p.score == 1 and p.body:trace(input, 60) == enemy.body)
        p.body:teleport({-7, 0.91, 12})
        enemy.body:teleport({-7, 0.91, -12})
        assert(not p.body:trace(input, 60), "cover must block shots")
    elseif tick <= back + 10 then
        input.z = 1
        input.fire = tick == back + 1
        step(tick, input)
        assert(enemy.hp == 100 and p.nextShot == back + 1 + shot, "a blocked shot still has a cooldown")
    elseif tick == back + 11 then
        local _, _, z = p.body:position()
        assert(z < 11.2, "worker did not publish forward movement")
        input.jump = true
        step(tick, input)
    elseif tick == back + 12 then
        local _, y = p.body:position()
        assert(y > 0.95, "grounded jump")
        p.body:teleport(p.start)
        enemy.body:teleport(enemy.start)
        arena.bot_command = bot
        step(tick, input)
    else
        step(tick, input)
        if tick == fw.ticks(3000) then
            assert(p.hp == 75, "live bot command must hit the player")
            print("PASS  Lua Arena: timing, damage, score, respawn, aim, cover, movement, jump and bot")
            fw.quit()
        end
    end
end

return arena
