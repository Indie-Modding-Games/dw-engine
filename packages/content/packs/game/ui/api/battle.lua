-- The UI API's battle (apps/docs/modding/ui-api.md, namespace battle): what a battle shows, as the
-- game publishes it (packages/screens: BattleView, BattleIntro, ScreensCommandMenu, DamageNumbers,
-- ScreensEnemyHpBars, ScreensDeathCountdown, CommandShout; apps/game: tournament_match_screen), and
-- the commands that ask the game to act in it. Every rule is the game's: which commands exist and
-- are available, what they cost, when the finisher is ready, how the opening and the numbers move.
-- Commands only ask; the game answers with events. Tables are fresh copies; pixels are 3dp each.

battle = {}

local function value(name, fallback)
  local found = ui.setting(name)
  if found == nil then
    return fallback
  end
  return found
end

local function whole(name)
  return math.floor(value(name, 0))
end

local function entry(list, index, field)
  return list .. "." .. index .. "." .. field
end

-- The numbers of a setting that packs them as text, separated by spaces.
local function numbers(name)
  local list = {}
  for found in string.gmatch(value(name, ""), "%S+") do
    list[#list + 1] = tonumber(found)
  end
  return list
end

-- The records packed in a list of numbers, as many numbers each as `fields` names.
local function records(values, fields)
  local list = {}
  for base = 0, #values - #fields, #fields do
    local record = {}
    for offset, field in ipairs(fields) do
      record[field] = values[base + offset]
    end
    list[#list + 1] = record
  end
  return list
end

-- A number of seconds the game publishes as -1 while there is none: nil then.
local function seconds(name)
  local found = whole(name)
  if found < 0 then
    return nil
  end
  return found
end

local function phase()
  return value("battle.phase", "fight")
end

-- The battle's state: phase, active, fast, frame_seconds, bag, revive_seconds, match_seconds,
-- cup and helper (fields: ui/contract/battle.yaml).
function battle.state()
  local match = seconds("battle.match_seconds")
  return {
    phase = phase(),
    active = ui.setting("battle.active") == true,
    fast = ui.setting("battle.fast") == true,
    frame_seconds = value("battle.frame_seconds", 0.05),
    bag = {
      available = value("battle.bag.available", false),
      open = value("battle.bag.open", false),
      item_in_flight = ui.setting("battle.item_in_flight") == true,
    },
    revive_seconds = seconds("battle.revive_seconds"),
    match_seconds = match,
    cup = match ~= nil,
    helper = ui.setting("coop_battle.shown") == true and ui.setting("coop_battle.role") == "helper",
  }
end

-- One fighter list the game publishes under `list` (battle.fighter or battle.ally).
local function fighters_of(list)
  local found = {}
  for index = 0, whole(list .. ".count") - 1 do
    found[index + 1] = {
      name_key = value(entry(list, index, "name"), ""),
      status_key = value(entry(list, index, "status"), ""),
      hp = whole(entry(list, index, "hp")),
      max_hp = whole(entry(list, index, "max_hp")),
      mp = whole(entry(list, index, "mp")),
      max_mp = whole(entry(list, index, "max_mp")),
      fainted = value(entry(list, index, "fainted"), false),
      hp_bar = value(entry(list, index, "hp_bar"), false),
      id = whole(entry(list, index, "id")),
      tag = value(entry(list, index, "tag"), ""),
      targeted = value(entry(list, index, "targeted"), false),
      queued = value(entry(list, index, "queued"), false),
    }
    -- Only an ally's card has its revive countdown (the partner's is battle.state's).
    if ui.setting(entry(list, index, "revive_seconds")) ~= nil then
      found[index + 1].revive_seconds = seconds(entry(list, index, "revive_seconds"))
    end
    if list == "battle.ally" then
      found[index + 1].order_key = value(entry(list, index, "order"), "")
      found[index + 1].throw_target = value(entry(list, index, "throw_target"), false)
    end
  end
  return found
end

-- The fighters, the partner first, then the enemies (fields: ui/contract/battle.yaml); in a co-op
-- battle the partner is this player's own.
function battle.fighters()
  return fighters_of("battle.fighter")
end

-- The other players' partners beside this player's in a co-op battle, as battle.fighters with
-- revive_seconds, order_key and throw_target; empty in any other battle.
function battle.allies()
  return fighters_of("battle.ally")
end

-- The command strip in the game's order, the finisher first (fields: ui/contract/battle.yaml).
function battle.commands()
  local list = {}
  for index = 0, whole("battle.menu.count") - 1 do
    list[index + 1] = {
      command = whole(entry("battle.menu", index, "command")),
      label_key = value(entry("battle.menu", index, "label"), ""),
      icon = value(entry("battle.menu", index, "icon"), ""),
      available = value(entry("battle.menu", index, "available"), false),
      current = value(entry("battle.menu", index, "current"), false),
      mp_cost = whole(entry("battle.menu", index, "mp_cost")),
      problem_key = value(entry("battle.menu", index, "problem"), ""),
      area = value(entry("battle.menu", index, "area"), ""),
      friendly_fire = value(entry("battle.menu", index, "friendly_fire"), false),
      icon_image = value(entry("battle.menu", index, "icon_image"), ""),
    }
  end
  return list
end

-- The Folder battle's HUD (apps/docs/architecture/folder-battle.md; fields:
-- ui/contract/battle.yaml).
function battle.folder()
  local queue, queue_targets, queue_tags = {}, {}, {}
  for index = 0, whole("battle.folder.queue.count") - 1 do
    queue[index + 1] = value(entry("battle.folder.queue", index, "move"), "")
    queue_targets[index + 1] = value(entry("battle.folder.queue", index, "target"), "")
    queue_tags[index + 1] = value(entry("battle.folder.queue", index, "tag"), "")
  end
  local notice = nil
  if value("battle.folder.notice", "") ~= "" then
    notice = {
      key = value("battle.folder.notice", ""),
      move_key = value("battle.folder.notice_move", ""),
      reason_key = value("battle.folder.notice_reason", ""),
      by_key = value("battle.folder.notice_by", ""),
    }
  end
  return {
    active = value("battle.folder.active", false),
    move_key = value("battle.folder.move", ""),
    phase = value("battle.folder.phase", ""),
    phase_percent = whole("battle.folder.phase_percent"),
    committed = value("battle.folder.committed", false),
    active_target_key = value("battle.folder.active_target", ""),
    active_tag = value("battle.folder.active_tag", ""),
    queue = queue,
    queue_targets = queue_targets,
    queue_tags = queue_tags,
    stance = value("battle.folder.stance", ""),
    broken_seconds = whole("battle.folder.broken_seconds"),
    stance_delay_seconds = whole("battle.folder.stance_delay_seconds"),
    target_tag = value("battle.folder.target_tag", ""),
    bar = whole("battle.folder.bar"),
    bar_max = whole("battle.folder.bar_max"),
    broken = value("battle.folder.broken", false),
    target_key = value("battle.folder.target", ""),
    notice = notice,
  }
end

-- The finisher's gauge: progress of goal, ready (full), charging (its aura: each battle.charge()
-- counts), charge (the aura's charge, in percent) and gauge, the charge gauge over the partner
-- while the aura lasts ({x, y}: its top-left corner, in percent), or nil.
function battle.finisher()
  local corner = numbers("battle.finisher.gauge")
  return {
    progress = whole("battle.finisher.progress"),
    goal = whole("battle.finisher.goal"),
    ready = value("battle.finisher.ready", false),
    charging = value("battle.finisher.charging", false),
    charge = whole("battle.finisher.charge"),
    gauge = #corner == 2 and { x = corner[1], y = corner[2] } or nil,
  }
end

-- Where the strip and the partner's bars are while they slide (the original look's): top and
-- bottom (the strip's edges, in lines from the screen's middle), blink (the hovered icon shows its
-- second frame) and hp_x, mp_x (each bar's left edge from the middle, or nil before the game moves
-- them).
function battle.strip()
  return {
    top = whole("battle.menu.top"),
    bottom = whole("battle.menu.bottom"),
    blink = value("battle.menu.blink", false),
    hp_x = ui.setting("battle.bars.hp_x"),
    mp_x = ui.setting("battle.bars.mp_x"),
  }
end

-- The opening's marks: one per slot, each {shown, x, y} in percent of the window.
local function marks(list, count)
  local found = {}
  for index = 0, count - 1 do
    found[index + 1] = {
      shown = value(entry(list, index, "shown"), false),
      x = value(entry(list, index, "x"), 0),
      y = value(entry(list, index, "y"), 0),
    }
  end
  return found
end

-- The banner's pieces come as seven numbers each (x, y, width, height, texture, trail, left), each
-- piece's group ending with a space.
local piece_pattern = "((%S+) (%S+) (%S+) (%S+) (%S+) (%S+) (%S+) )"

-- The opening: its step, the anger and flee marks, their scale, the banner's flash and its pieces
-- (each piece's key changes whenever one of its numbers does) (fields: ui/contract/battle.yaml).
function battle.intro()
  local pieces = {}
  for key, x, y, width, height, texture, trail, left in
    string.gmatch(value("battle.intro.pieces", ""), piece_pattern)
  do
    pieces[#pieces + 1] = {
      key = key,
      x = tonumber(x),
      y = tonumber(y),
      width = tonumber(width),
      height = tonumber(height),
      texture = tonumber(texture),
      trail = tonumber(trail),
      left = tonumber(left),
    }
  end
  return {
    step = value("battle.intro.step", "done"),
    anger = marks("battle.intro.anger", 3),
    flee = marks("battle.intro.flee", 8),
    anger_scale = whole("battle.intro.anger.scale"),
    flash = whole("battle.intro.flash"),
    pieces = pieces,
  }
end

local number_icons = { "hp", "mp", "offense", "defense", "speed" }
local number_kinds = { [11] = "gain", [12] = "poison" }

-- The numbers over the fighters (x and y in percent of the window).
function battle.numbers()
  local fields = { "x", "y", "dx", "dy", "value", "kind", "icon" }
  local list = records(numbers("battle.damage.numbers"), fields)
  local advantages = value("damage_arrows", true) and numbers("battle.damage.advantages") or {}
  for index, number in ipairs(list) do
    number.value = math.floor(number.value)
    number.kind = number_kinds[number.kind] or "damage"
    number.icon = number_icons[math.floor(number.icon)]
    number.advantage = math.floor(advantages[index] or 0)
  end
  return list
end

-- The enemies' HP bars beside them (x and y in percent of the window).
function battle.hp_bars()
  local fields = { "enemy", "x", "y", "left", "top", "fill", "red", "green", "hp" }
  local bars = records(numbers("battle.hp_bars"), fields)
  for _, bar in ipairs(bars) do
    bar.enemy = math.floor(bar.enemy)
  end
  return { always = ui.setting("battle.hp_bars.always") == true, bars = bars }
end

-- The marks over the fighters of a cup match between two of the same species.
function battle.markers()
  local list = records(numbers("battle.markers"), { "fighter", "x", "y" })
  for _, mark in ipairs(list) do
    mark.fighter = math.floor(mark.fighter)
  end
  return list
end

-- The stun signs the field draws over the fighters, in percent of the window.
function battle.stun_signs()
  return records(numbers("battle.stun_signs"), { "left", "top", "width", "height" })
end

-- The countdown over the fallen partner, or nil (x and y in percent of the window).
function battle.death_countdown()
  local values = numbers("battle.death_countdown")
  if #values ~= 7 then
    return nil
  end
  local fields = { "x", "y", "digit", "digit_scale", "badge_scale", "turn", "palette" }
  return records(values, fields)[1]
end

-- The player's shout over the partner, or nil: text_key, x, y (the anchor, in percent), node_x,
-- node_y (the partner's point from the screen's middle), line (its line), hop and scale.
function battle.shout()
  if not value("battle.shout.shown", false) then
    return nil
  end
  return {
    text_key = value("battle.shout.text", ""),
    x = value("battle.shout.anchor_x", 50),
    y = value("battle.shout.anchor_y", 50),
    node_x = whole("battle.shout.node_x"),
    node_y = whole("battle.shout.node_y"),
    line = whole("battle.shout.y"),
    hop = whole("battle.shout.hop"),
    scale = value("battle.shout.scale", 1),
  }
end

-- The end box: its outcome, lines (parts are text keys, or marks in braces), stats, bits, money
-- and pacing (fields: ui/contract/battle.yaml).
function battle.result()
  local lines = {}
  for index = 0, whole("battle.end.count") - 1 do
    local parts = {}
    for part in string.gmatch(value(entry("battle.end", index, "parts"), ""), "[^|]+") do
      parts[#parts + 1] = part
    end
    lines[index + 1] = {
      parts = parts,
      name_key = value(entry("battle.end", index, "name"), ""),
      subject_key = value(entry("battle.end", index, "subject"), ""),
      amount = whole(entry("battle.end", index, "amount")),
    }
  end
  local stats = {}
  for index = 0, 5 do
    stats[index + 1] = {
      value = whole(entry("battle.end.stat", index, "value")),
      max = whole(entry("battle.end.stat", index, "max")),
      gain = whole(entry("battle.end.gain", index, "value")),
    }
  end
  return {
    outcome_key = value("battle.end.outcome", ""),
    lines = lines,
    stats = stats,
    bits = whole("battle.end.bits"),
    money = whole("battle.end.money"),
    count_delay_frames = whole("battle.end.count_delay_frames"),
    wait_frames = whole("battle.end.wait_frames"),
  }
end

local function match_number(name, fallback)
  local found = ui.setting(name)
  if type(found) ~= "number" then
    return fallback
  end
  return found
end

local function match_text(name)
  local found = ui.setting(name)
  if type(found) ~= "string" then
    return ""
  end
  return found
end

local function match_flag(name)
  local found = ui.setting(name)
  return found == true or (type(found) == "number" and found ~= 0)
end

-- What a cup match shows over the arena, its texts in the player's language (fields:
-- ui/contract/battle.yaml).
function battle.match()
  local stat = {}
  for index = 0, 5 do
    local prefix = "tournament_match.stat." .. index .. "."
    stat[index + 1] = {
      label = match_text(prefix .. "label"),
      value = match_number(prefix .. "value", 0),
      width = match_number(prefix .. "width", 1),
    }
  end
  local wipe = {}
  for index = 0, 31 do
    wipe[index + 1] = match_number("tournament_match.wipe." .. index, 0)
  end
  return {
    shown = match_flag("tournament_match.shown"),
    name = match_text("tournament_match.name"),
    name_y = match_number("tournament_match.name_y", 0),
    stats = match_flag("tournament_match.stats"),
    counted = match_flag("tournament_match.counted"),
    stat = stat,
    time_up = match_flag("tournament_match.time_up"),
    time_up_label = match_text("tournament_match.time_up_label"),
    box = match_flag("tournament_match.box"),
    partner = match_text("tournament_match.partner"),
    rival = match_text("tournament_match.rival"),
    damage_label = match_text("tournament_match.damage_label"),
    dealt = match_number("tournament_match.dealt", 0),
    taken = match_number("tournament_match.taken", 0),
    wipe = wipe,
  }
end

-- The windows the commands work in, as the game's: the fight's input (the opening, the poses and
-- the end box take no command), the bag open over it, the end box.
local not_now = "the battle takes no such command now"

local function whole_number(number)
  return type(number) == "number" and number == math.floor(number)
end

-- Sends a command when the battle takes it now.
local function send_if(allowed, command)
  if not allowed then
    return false, not_now
  end
  ui.send(command)
  return true
end

-- A Folder battle's stances (Attack, Moderate, Distance, Defend), which its opening takes too.
local stance_commands = { [2] = true, [4] = true, [5] = true, [6] = true }

-- Asks the partner to follow a command of the strip (its command number, battle.commands()).
function battle.command(command)
  if not whole_number(command) or command < 0 or command > 255 then
    return false, "command must be a whole number from 0 to 255"
  end
  local opening_stance = phase() == "intro"
    and value("battle.folder.active", false)
    and stance_commands[command] ~= nil
  if phase() ~= "fight" and not opening_stance then
    return false, not_now
  end
  ui.send(commands.BattleCommand, command)
  return true
end

-- One press of the finisher's charge, while its aura lasts.
function battle.charge()
  return send_if(phase() == "fight", commands.BattleCharge)
end

-- Asks to open the player's bag over the fight (the game shows the partner_menu screen on its items
-- page) when it can open.
function battle.open_bag()
  return send_if(
    phase() == "fight" and value("battle.bag.available", false),
    commands.BattleBagOpen
  )
end

-- Asks to close the player's bag and go back to the fight.
function battle.close_bag()
  return send_if(value("battle.bag.open", false), commands.BattleBagClose)
end

-- The end box is done: the battle closes.
function battle.close()
  return send_if(phase() == "end", commands.BattleClose)
end

-- A point or a bit of the end box counted (its sound), and all the bits in (the sound that ends
-- the count): the UI paces the count and the game plays its sounds.
function battle.end_count()
  return send_if(phase() == "end", commands.BattleEndCount)
end

function battle.end_counted()
  return send_if(phase() == "end", commands.BattleEndCounted)
end

-- The battle's events (hooks.on).
event_source("battle.active", "battle.started", true)
event_source("battle.active", "battle.ended", false)
event_source("battle.phase", "battle.phase")
event_source("battle.revision", "battle.changed")
event_source("battle.fast", "battle.speed")
event_source("battle.menu.motion", "battle.strip_moved")
event_source("battle.intro.revision", "battle.intro")
event_source("battle.damage.revision", "battle.numbers")
event_source("battle.hp_bars.revision", "battle.overlays")
event_source("battle.hp_bars.always", "battle.overlays")
event_source("battle.shout.revision", "battle.shout")
event_source("tournament_match.revision", "battle.match")
