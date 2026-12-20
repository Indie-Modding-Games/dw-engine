-- The other players' partners in a co-op battle (battle.allies(); ally-0..2 in the document).

battle_allies = {}

local painter = battle_state.painter
local lookup, set_class = painter.lookup, painter.set_class
local text, percent = battle_state.text, battle_state.percent

local max_allies = 3

local function draw_ally_bars(document, prefix, ally)
  set_class(document, prefix .. "-hp-row", "low", ally.max_hp > 0 and ally.hp * 5 < ally.max_hp)
  for stat, row in pairs({ hp = 0, mp = 1 }) do
    local current = ally[stat]
    local stat_prefix = prefix .. "-" .. stat
    lookup(document, stat_prefix .. "-label"):set_text(t(battle_state.stat_label_keys[row]))
    lookup(document, stat_prefix):set_text(tostring(current))
    hud_digits.draw(document, stat_prefix .. "-d-", current, set_class)
    local width = percent(current, ally["max_" .. stat]) .. "%"
    lookup(document, stat_prefix .. "-fill"):set_property("width", width)
  end
end

local function draw_ally(document, index, ally)
  local prefix = "ally-" .. index
  lookup(document, prefix):set_class("hidden", ally == nil)
  if ally == nil then
    return
  end
  lookup(document, prefix .. "-name"):set_text(text(ally.name_key))
  lookup(document, prefix .. "-status"):set_text(text(ally.status_key))
  draw_ally_bars(document, prefix, ally)
  lookup(document, prefix):set_class("fainted", ally.fainted)
  -- A co-op guest's next item flies to this ally (Q and E pick it in its bag).
  lookup(document, prefix):set_class("throw-target", ally.throw_target == true)
  local order = (ally.fainted or ally.order_key == "") and "" or text(ally.order_key)
  painter.set_text(document, prefix .. "-order", order)
  -- A fallen ally's revive countdown, as the partner's own over its body.
  local revive = lookup(document, prefix .. "-revive")
  revive:set_class("hidden", ally.revive_seconds == nil)
  if ally.revive_seconds ~= nil then
    revive:set_text(t("battle.revive_countdown", { seconds = ally.revive_seconds }))
  end
end

function battle_allies.draw(document)
  local allies = battle.allies()
  set_class(document, "allies", "compact", #allies >= max_allies)
  lookup(document, "fight"):set_class("with-allies", #allies > 0)
  for index = 0, max_allies - 1 do
    draw_ally(document, index, allies[index + 1])
  end
end
