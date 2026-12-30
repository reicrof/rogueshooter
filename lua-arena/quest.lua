-- All authored definitions, actions and rules belong to this game.
local fw = require "fieldwork"
local actions = {"use", "collect"}
local Step = fw.component("fetch.step", 1, {
    {"order", "uint", min=1, max=8, default=1, authored=true},
    {"target", "reference", authored=true},
    {"action", "enum", choices=actions, authored=true},
    {"effect", "enum", choices={"accept", "take", "install", "reward", "inspect"}, authored=true}
})
local Target = fw.component("fetch.target", 1, {
    {"role", "enum", choices={"terminal", "cell", "socket", "panel"}, authored=true}
})
local Progress = fw.component("fetch.progress", 1, {
    {"player", "entity"}, {"next", "uint", max=8}, {"rewards", "uint", max=1},
    {"accepted", "bool"}, {"carrying", "bool"}, {"installed", "bool"}
})
local Activation = fw.event("fetch.activation", 1, {
    {"actor", "entity"}, {"target", "entity"}, {"instance", "entity"},
    {"action", "enum", choices=actions}
}, 256)

local game = {Activation=Activation, Progress=Progress, Step=Step}
local targets, players, steps, instance

local function apply(q, effect)
    if effect == "accept" and not q.accepted then q.accepted = true
    elseif effect == "take" and q.accepted and not q.carrying and not q.installed then q.carrying = true
    elseif effect == "install" and q.carrying then q.carrying, q.installed = false, true
    elseif effect == "reward" and q.installed and q.rewards == 0 then q.rewards = 1
    elseif effect == "inspect" and q.accepted then return true
    else return false end
    return true
end

local function available(id)
    return fw.live(id) and fw.has_tag(id, targets) and fw.has(id, Target) and fw.box_center(id)
end

function game.bind()
    targets, players = fw.tag("fetch.targets"), fw.tag("fetch.player")
    local route, count = {}, 0
    local roles = {accept="terminal", take="cell", install="socket", reward="terminal", inspect="panel"}
    for id in fw.match(fw.tag("fetch.steps"), Step) do
        local s = fw.get(id, Step)
        s.target = assert(fw.resolve(s.target))
        assert(not route[s.order] and available(s.target))
        assert(fw.get(s.target, Target, "role") == roles[s.effect])
        assert(s.action == (s.effect == "take" and "collect" or "use"))
        route[s.order], count = s, count + 1
    end
    local preview = {rewards=0}
    for i=1,count do
        assert(route[i] and preview.rewards == 0 and apply(preview, route[i].effect))
    end
    assert(preview.rewards == 1)
    steps = route
end

local function eligible(id, actor, q)
    return q and q.player == actor and fw.live(id) and fw.live(actor) and fw.has_tag(actor, players)
end

function game.interact(id, actor, position, target, action)
    local center = available(target)
    if not center or not eligible(id, actor, fw.get(id, Progress)) then return false end
    local x, y, z = position[1]-center[1], position[2]-center[2], position[3]-center[3]
    return x*x+y*y+z*z <= 4 and fw.emit(Activation,
        {actor=actor, target=target, instance=id, action=action}, actor)
end

function game.update()
    for ev in fw.each(Activation) do
        local q = fw.get(ev.instance, Progress)
        local s = q and steps[q.next+1]
        if s and eligible(ev.instance, ev.actor, q) and ev.target == s.target and ev.action == s.action
           and available(ev.target) and apply(q, s.effect) then
            q.next = q.next + 1
            assert(fw.write(ev.instance, Progress, q))
        end
    end
end

function game.marker(id)
    local q = fw.get(id, Progress)
    local s = q and steps[q.next+1]
    if s and fw.live(id) and available(s.target) then return s.target end
end

function game.restore()
    game.bind()
    instance = assert(fw.match(fw.tag("fetch.active"), Progress)())
end

function game.init()
    game.bind()
    local actor = fw.spawn()
    instance = fw.spawn()
    assert(fw.add_tag(actor, players) and fw.add_tag(instance, fw.tag("fetch.active")))
    assert(fw.attach(instance, Progress, {player=actor}))
end

-- Match the C client's input, including an action queued during publication.
local function approach(i)
    local actor = fw.get(instance, Progress, "player")
    local target = game.marker(instance)
    local p = fw.box_center(target)
    p[1] = p[1] + 1
    assert(game.interact(instance, actor, p, target, steps[i].action))
end

function game.fixed_update(tick)
    if tick ~= 1 then approach(tick+1) end
end

function game.published(tick)
    game.update()
    local q = fw.get(instance, Progress)
    assert(q.next == tick)
    if tick == 1 then approach(2) end
    local marker = game.marker(instance)
    print(("Step %d  %s  marker %s  rewards %d"):format(q.next, steps[q.next].effect,
        marker and tostring(marker) or "0", q.rewards))
    if tick == #steps then
        assert(not marker and q.installed and not q.carrying and q.rewards == 1)
        return true
    end
end

return game
