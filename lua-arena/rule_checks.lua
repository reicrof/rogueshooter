-- Extra scripts for the isolated SDK checks. These use only the public bindings.
local game, high, adjacent = ...
local fw = require "fieldwork"
local stale, samples, probe, expired
local high_table = {[high]=1, [adjacent]=2}
assert(high ~= adjacent and high_table[high] == 1 and high_table[adjacent] == 2)
assert(tostring(high) == "18446744073709551614" and tostring(adjacent) == "18446744073709551615")

if not game.Activation then
    function game.held()
        local held, echo = 0, false
        for id in fw.match(fw.tag("echo.plates")) do
            local plate = fw.get(id, game.Plate)
            held = held + (plate.player and 1 or 0)
            echo = echo or plate.echo
        end
        local gate = fw.match(fw.tag("echo.gate"))()
        assert(held == 1 and not echo and not fw.get(gate, game.Gate, "open"))
    end
    function game.branch()
        assert(not game.update(fw.points({})).open)
    end
    return
end

local Activation, Progress = game.Activation, game.Progress
local Value = fw.component("check.value", 1, {
    {"tint", "color", min=0, max=1}, {"rate", "float", min=-5, max=5, default=1.5},
    {"point", "vec3"}, {"owner", "entity"}, {"id", "uint"}, {"enabled", "bool", default=true}
})
local Noise = fw.event("check.other", 1, {{"visible", "bool"}}, 256)
local function current()
    local id = fw.match(fw.tag("fetch.active"), Progress)()
    return id, fw.get(id, Progress, "player")
end

function game.check()
    assert(not pcall(fw.component, "check.late", 1, {{"n","uint"}}))
    assert(not pcall(fw.each, Activation))
    local id, actor = current()
    local tag, p = fw.tag("check.probe"), fw.spawn()
    assert(fw.add_tag(p, tag) and fw.attach(p, Value, {owner=high, id=4294967295}))
    assert(not fw.attach(p, Value))
    local v = fw.get(p, Value)
    assert(v.owner == high and high_table[v.owner] == 1 and v.id == 4294967295 and v.enabled and v.rate == 1.5)
    assert(not pcall(fw.write, p, Value, {enabled=false, rate=6}))
    assert(not pcall(fw.write, p, Value, {tint={1.1,0,0}}))
    assert(not pcall(fw.write, p, Value, {unknown=true}))
    assert(not pcall(fw.write, p, Value, {id=1.5}))
    assert(not pcall(fw.write, p, Value, {owner=123}))
    assert(fw.get(p, Value, "enabled"))
    assert(fw.write(p, Value, {point={1,2,3}, tint={0,1,0}}))
    assert(fw.get(p, Value, "point")[3] == 3)
    assert(fw.match(tag, Value)() == p)
    assert(fw.remove_tag(p, tag) and not fw.match(tag)())
    assert(fw.add_tag(p, tag))
    assert(fw.attach_box(p, {0,0,0}, {1,1,1}))
    local other = fw.spawn(2)
    assert(fw.add_tag(other, tag) and fw.match(tag,nil,2)() == other)
    samples = fw.points({{actor,{0,0,0}}, {other,{0,0,0}}, {p,{1,0,0}}})
    probe = fw.in_box(p, samples)
    assert(probe() == actor and not probe())
    assert(fw.detach(p, Value) and not fw.has(p, Value))
    stale = p
    assert(fw.destroy(p) and not fw.live(p) and not fw.match(tag)())
    local marker = game.marker(id)
    assert(not game.interact(id, actor, {99,99,99}, marker, "use"))
    assert(not game.interact(id, other, fw.box_center(marker), marker, "use"))
    assert(not pcall(fw.emit, Activation, {actor=actor, action="unknown"}))
    local step = fw.match(fw.tag("fetch.steps"))()
    assert(not pcall(fw.write, step, game.Step, {order=3}))
    assert(fw.emit(Noise, {visible=true}))
    for i=1,256 do
        local key = i%2 == 1 and high or adjacent
        assert(fw.emit(Activation, {actor=key, target=marker, instance=id, action="use"}, key))
    end
    assert(not fw.emit(Activation, {}, actor))
end

function game.check_batch()
    local replacement = fw.spawn()
    assert(replacement ~= stale and not fw.live(stale))
    assert(not pcall(probe) and not pcall(fw.in_box, replacement, samples))
    for pass=1,2 do
        local n = 0
        for ev, tick, seq, scope in fw.each(Activation) do
            n = n + 1
            assert(tick == 1 and seq == n+1 and ev.actor == scope and high_table[scope] == (n%2 == 1 and 1 or 2))
        end
        assert(n == 256)
    end
    local n = 0
    for ev in fw.each(Activation, high) do
        n = n + 1
        assert(ev.actor == high)
    end
    assert(n == 128)
    expired = fw.each(Activation)
    game.update()
    local id, actor = current()
    assert(fw.get(id, Progress, "next") == 0)
    local first = game.marker(id)
    local second = fw.resolve("f37c4ace-c122-481d-bf5a-000000000002")
    for _, target in ipairs({second, first, first, second, second}) do
        assert(game.interact(id, actor, fw.box_center(target), target, target==first and "use" or "collect"))
    end
end

function game.mid()
    assert(not pcall(expired))
    game.update()
    local id = current()
    local q = fw.get(id, Progress)
    assert(q.accepted and q.carrying and q.next == 2 and q.rewards == 0)
end

function game.future()
    local id, actor = current()
    local s = game.marker(id)
    assert(game.interact(id, actor, fw.box_center(s), s, "use"))
end

function game.abandon()
    game.update()
    assert(fw.get(current(), Progress, "next") == 3)
    game.future()
end

function game.branch()
    assert(not fw.each(Activation)())
    game.mid()
    local id = current()
    local s = game.marker(id)
    game.future()
    assert(fw.destroy(s) and not game.marker(id))
end

function game.removed()
    game.update()
    assert(fw.get(current(), Progress, "next") == 2)
end

-- Measure only the named operation. All active quests start at step zero.
local events, active = {}, {}
function game.setup(count)
    local id = current()
    local target = game.marker(id)
    for i=1,count do
        local player, quest = fw.spawn(), fw.spawn()
        assert(fw.add_tag(player, fw.tag("fetch.player")))
        assert(fw.attach(quest, Progress, {player=player}))
        if i <= 256 then
            active[i] = quest
            events[i] = {actor=player, target=target, instance=quest, action="use"}
        end
    end
end

function game.reset()
    for _, id in ipairs(active) do
        assert(fw.write(id, Progress, {next=0, accepted=false}))
    end
    for i=1,256 do
        local actor = events[(i-1)%#events+1].actor
        assert(fw.emit(Noise, {visible=true}, actor))
    end
end

function game.emit()
    for _, ev in ipairs(events) do assert(fw.emit(Activation, ev, ev.actor)) end
end

function game.read(times)
    for i=1,times do
        local n = 0
        for ev in fw.each(Activation) do
            n = n + 1
            assert(ev.actor == events[n].actor)
        end
        assert(n == #events)
    end
end

function game.verify()
    for _, id in ipairs(active) do assert(fw.get(id, Progress, "next") == 1) end
end

function game.published(mode)
    if mode == 0 then game.update() -- idle
    elseif mode == 1 or mode == 2 then game.read(mode)
    elseif mode == 3 then game.update()
    elseif mode == 10 then game.check_batch()
    elseif mode == 11 then game.mid()
    elseif mode == 12 then game.abandon()
    elseif mode == 13 then game.branch()
    elseif mode == 14 then game.removed()
    else error("invalid operation") end
end
