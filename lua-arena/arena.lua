-- One local player and a sparring bot. The same rules process both commands.
local fw = require "fieldwork"
local arena = {}
local pilots = {} -- Indexed by stable character handle, independent of the camera.
local cooldown, respawn = fw.ticks(200), fw.ticks(1500)
local atan2 = math.atan2 or math.atan

local function pilot(z)
    local start = {0, 0.91, z}
    local p = {
        body = fw.character(start), start = start,
        hp = 100, score = 0, nextShot = 0, flashUntil = 0
    }
    pilots[p.body] = p
    return p
end

function arena.init()
    fw.box({0, -0.5, 0}, {32, 1, 32})
    for _, side in ipairs({-1, 1}) do
        fw.box({16 * side, 2, 0}, {1, 4, 32})
        fw.box({0, 2, 16 * side}, {32, 4, 1})
        fw.box({7 * side, 1.2, -2 * side}, {4, 2.4, 1})
        fw.box({4 * side, 0.5, 6 * side}, {1, 1, 4})
        fw.box({11 * side, 1, 0}, {1, 2, 4})
    end
    arena.player, arena.bot = pilot(12), pilot(-12)
    fw.follow(arena.player.body)
end

local function fire(p, cmd, tick)
    p.nextShot = tick + cooldown
    local enemy = pilots[p.body:trace(cmd, 60)]
    if not enemy then return end

    p.flashUntil = tick + fw.ticks(110)
    enemy.hp = math.max(0, enemy.hp - 25)
    if enemy.hp == 0 then
        p.score = p.score + 1
        enemy.respawnAt = tick + respawn
        enemy.body:set_active(false)
    end
end

local function update(p, cmd, tick)
    if p.hp == 0 then
        if tick < p.respawnAt then return end
        p.body:teleport(p.start)
        p.body:set_active(true)
        p.hp = 100
    end

    p.body:move(cmd, 6, 6.5) -- Run speed and jump speed in metres per second.
    if cmd.fire and tick >= p.nextShot then fire(p, cmd, tick) end
end

function arena.bot_command(tick)
    local x, y, z = arena.bot.body:position()
    local px, py, pz = arena.player.body:position()
    local dx, dz = px - x, pz - z
    return {
        yaw = atan2(dx, -dz), pitch = atan2(py - y, math.sqrt(dx*dx + dz*dz)),
        x = tick % fw.ticks(3000) < fw.ticks(1500) and 0.5 or -0.5,
        fire = tick > 0 and tick % fw.ticks(1000) == 0
    }
end

function arena.fixed_update(tick, input)
    update(arena.player, input, tick)
    update(arena.bot, arena.bot_command(tick), tick)
end

function arena.hud(tick)
    local p, bot = arena.player, arena.bot
    local status = p.hp > 0 and (p.hp .. " HP") or "Respawning..."
    return ("%s      You %d   /   Bot %d"):format(status, p.score, bot.score),
           tick < p.flashUntil
end

return arena
