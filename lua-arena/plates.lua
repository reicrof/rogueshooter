-- The player and either kind of echo must stand on opposite plates.
local fw = require "fieldwork"
local allow_crate = false
local opening_ticks = fw.ticks(450)
local Plate = fw.component("echo.plate", 1, {{"player", "bool"}, {"echo", "bool"}})
local Gate = fw.component("echo.gate", 1, {{"open", "bool"}, {"remaining", "uint", max=opening_ticks}})
local room = {Plate=Plate, Gate=Gate}
local left, right, player, solid, spectral, crate, gate, echoes, crates

local function sample(id, feet)
    local held = {player=false, echo=false}
    for actor in fw.in_box(id, feet) do
        if actor == player then held.player = true
        elseif fw.has_tag(actor, echoes) or (allow_crate and fw.has_tag(actor, crates)) then
            held.echo = true
        end
    end
    assert(fw.write(id, Plate, held))
    return held
end

function room.update(feet)
    local a, b = sample(left, feet), sample(right, feet)
    local door = assert(fw.get(gate, Gate))
    if not door.open and ((a.player and b.echo) or (b.player and a.echo)) then
        door.open, door.remaining = true, opening_ticks
    elseif door.remaining > 0 then
        door.remaining = door.remaining - 1
    end
    assert(fw.write(gate, Gate, door))
    return door
end

local function one(name)
    local it = fw.match(fw.tag(name))
    local id = assert(it())
    assert(not it())
    return id
end

function room.restore()
    left = assert(fw.resolve("fe905eb7-b4f7-457c-9c37-55396aa2501d"))
    right = assert(fw.resolve("2dbed230-9b6c-451e-a114-57e4bb233253"))
    local plates = fw.tag("echo.plates")
    for _, id in ipairs({left, right}) do
        assert(fw.has_tag(id, plates) and fw.has(id, Plate) and fw.box_center(id))
    end
    echoes, crates = fw.tag("echo.actor"), fw.tag("echo.crate")
    player, solid, spectral = one("echo.player"), one("echo.solid"), one("echo.spectral")
    crate, gate = one("echo.crate"), one("echo.gate")
end

function room.init()
    local function spawn(name)
        local id = fw.spawn()
        assert(fw.add_tag(id, fw.tag(name)))
        return id
    end
    spawn("echo.player")
    for _, role in ipairs({"echo.solid", "echo.spectral"}) do
        assert(fw.add_tag(spawn(role), fw.tag("echo.actor")))
    end
    spawn("echo.crate")
    assert(fw.attach(spawn("echo.gate"), Gate))
    room.restore()
end

-- Published foot samples for the headless example. The same cases drive C.
function room.fixed_update(tick)
    local a, b = fw.box_center(left), fw.box_center(right)
    local samples = {
        {{player,a}, {crate,b}},
        {{solid,a}, {spectral,b}},
        {{player,b}, {solid,b}, {spectral,b}},
        {{player,a}, {spectral,{b[1], b[2]+0.141, b[3]}}},
        {{player,b}, {solid,a}},
        {{player,a}, {spectral,b}}
    }
    local door = room.update(fw.points(samples[tick+1] or {}))
    local function held(id)
        local p = fw.get(id, Plate)
        return (p.player and 1 or 0) + (p.echo and 2 or 0)
    end
    print(("Plate %d %d %d %d %d"):format(tick, held(left), held(right), door.open and 1 or 0, door.remaining))
    return tick == 32
end

return room
