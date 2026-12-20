-- The player's shout (command_shout.c: BTL_drawCommandShout, BTL_renderCommandShout): the game
-- gives the anchor and its line; the shout is as wide as 12 pixels a character (the original's,
-- strlen * 12) and keeps 140 pixels of the middle on each side, then hops and grows from its
-- centre.

battle_shout = {}

local painter = battle_state.painter
local set_class, set_property = painter.set_class, painter.set_property

local shout_glyph = 12
local shout_edge = 140

local function draw_line(document, line)
  if painter.changed("shout text", line) then
    painter.lookup(document, "shout-text"):set_text(line)
    painter.lookup(document, "shout-shadow"):set_text(line)
  end
end

function battle_shout.draw(document)
  local shout = battle.shout()
  set_class(document, "shout", "hidden", shout == nil)
  if shout == nil then
    return
  end
  local line = battle_state.text(shout.text_key)
  draw_line(document, line)
  local half = math.floor(((utf8.len(line) or #line) * shout_glyph) / 2)
  local node_x, node_y = shout.node_x, shout.node_y
  local x = node_x
  if x - half < -shout_edge then
    x = half - shout_edge
  end
  if x + half > shout_edge then
    x = shout_edge - half
  end
  local y = shout.line + shout.hop
  local dx, dy = (x - node_x) * 3, (y - node_y) * 3
  local hud = battle_zones.hud(document)
  local top, left =
    battle_zones.clear_of_hud(hud, shout.x, shout.y, dx - half * 3, dy, half * 6, 48)
  set_property(document, "shout", "left", left .. "%")
  set_property(document, "shout", "top", top .. "%")
  local transform = string.format("translate(%ddp, %ddp) scale(%.2f)", dx, dy, shout.scale)
  set_property(document, "shout", "transform", transform)
end
