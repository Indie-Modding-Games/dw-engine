-- The enemies' HP bars beside them (packages/screens: enemy_hp_bars.hpp; battle.hp_bars()): the
-- enemy (1 to 3), the anchor in percent of the window, the bar's top-left corner from it in the
-- original's pixels, the fill's width in pixels, its red and green tint (128 as it is, 255 twice as
-- bright) and the HP (battle_main.c: BTL_renderEnemyHPBars).

battle_hp_bars = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property

local max_enemies = 3
local fill_pixels = 50
local number_digits = 4
-- The fill sprite is a grey ramp from its left end to its right (BTLCOMND, palette 3); the tint's
-- blue never changes.
local ramp_left = 0x63
local ramp_right = 0xce
local plain_tint = 128

-- skin.yaml layout: battle: hp_bar: "short" draws a 50-pixel outline with a fill of 45 at most
-- (at least 1 while the enemy lives) and the HP centred over it.
local function short_bar()
  return ui.layout("hp_bar") == "short"
end

local function frame_pixels()
  return short_bar() and 50 or 55
end

local function pixels(value)
  return string.format("%.2fdp", value * 3)
end

-- A tinted channel: 128 keeps the grey, 255 doubles it, up to white.
local function tinted(grey, tint)
  return math.min(255, math.floor(grey * tint / plain_tint))
end

local function fill_colour(pixel, red, green)
  local grey = ramp_left + (ramp_right - ramp_left) * pixel / fill_pixels
  return string.format(
    "#%02x%02x%02x",
    tinted(grey, red),
    tinted(grey, green),
    tinted(grey, plain_tint)
  )
end

-- Where along the fill a channel's tint reaches white, when it does inside it.
local function saturation(tint)
  if tint <= plain_tint then
    return nil
  end
  local pixel = (255 * plain_tint / tint - ramp_left) * fill_pixels / (ramp_right - ramp_left)
  if pixel > 0 and pixel < fill_pixels then
    return pixel
  end
  return nil
end

local function fill_cuts(width, red, green)
  local cuts = { 0 }
  for _, tint in ipairs({ red, green }) do
    local pixel = saturation(tint)
    if pixel ~= nil and pixel < width then
      cuts[#cuts + 1] = pixel
    end
  end
  table.sort(cuts)
  cuts[#cuts + 1] = width
  return cuts
end

-- The fill as gradients between where the channels saturate: the colour runs straight in each. The
-- sprite is as wide as the HP left and shows the ramp's first pixels (GsSPRITE w), so the gradients
-- stop at that width themselves: the fill's box does not clip what it holds.
local function draw_fill(document, enemy, width, red, green)
  local cuts = fill_cuts(width, red, green)
  for segment = 0, 2 do
    local id = "hb-" .. enemy .. "-s" .. segment
    local from, to = cuts[segment + 1], cuts[segment + 2]
    if to ~= nil and to <= from then
      to = nil
    end
    set_class(document, id, "hidden", to == nil)
    if to ~= nil then
      set_property(document, id, "left", pixels(from))
      set_property(document, id, "width", pixels(to - from))
      local gradient = fill_colour(from, red, green) .. " " .. fill_colour(to, red, green)
      set_property(document, id, "decorator", "horizontal-gradient(" .. gradient .. ")")
    end
  end
end

local function hp_digits(hp)
  return string.sub(tostring(math.floor(hp)), -number_digits)
end

-- Where the four places start from the outline's left: the original's x 33, or with the short bar
-- so that the number (7 pixels a digit) sits in the middle of the outline.
local function value_offset(hp)
  if not short_bar() then
    return 33
  end
  local count = #hp_digits(hp)
  return (frame_pixels() - 7 * count) / 2 - 7 * (number_digits - count)
end

-- The fill's width in pixels: the screens' share of 50, or of 45 with the short bar.
local function fill_width(bar)
  local width = math.max(0, math.min(fill_pixels, bar.fill))
  if not short_bar() then
    return width
  end
  width = width * 45 / fill_pixels
  if bar.hp > 0 then
    width = math.max(1, width)
  end
  return width
end

-- The HP right-aligned in four places (utils2.c: drawEntityText(0, 4, ...)).
local function draw_hp_value(document, enemy, hp)
  local digits = hp_digits(hp)
  local first = number_digits - #digits
  for place = 0, number_digits - 1 do
    local digit = place >= first and string.sub(digits, place - first + 1, place - first + 1) or ""
    battle_widgets.draw_digit(painter, document, "hd-" .. enemy .. "-" .. place, digit)
  end
end

-- Where this draw puts a world bar's parts, from its anchor (dx, dy, w, h in dp): the offsets come
-- from `x`, `y`, as the last frame's rects lag a draw; sizes are measured, or the original's before
-- the parts have one.
local function bar_extent(document, id, x, y, tagged, hp)
  local parts = {
    { "-frame", x, y, frame_pixels() * 3, 21 },
    { "-value", x + value_offset(hp), y - 9, 84, 24 },
    tagged and { "-tag", x - 12, y - 9, 24, 24 } or nil,
  }
  local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
  for _, part in ipairs(parts) do
    local _, _, w, h = lookup(document, id .. part[1]):rect()
    if w <= 0 or h <= 0 then
      w, h = part[4], part[5]
    end
    left, top = math.min(left, part[2] * 3), math.min(top, part[3] * 3)
    right, bottom = math.max(right, part[2] * 3 + w), math.max(bottom, part[3] * 3 + h)
  end
  return left, top, right - left, bottom - top
end

-- The stun signs the field draws over the fighters come first: the bars keep off them.
local function sign_boxes(document, signs, placed)
  if #signs == 0 then
    return nil
  end
  local hud = battle_zones.hud(document)
  for _, sign in ipairs(signs) do
    local left, top = sign.left * hud.width / 100, sign.top * hud.height / 100
    placed[#placed + 1] = {
      left = left,
      top = top,
      right = left + sign.width * hud.width / 100,
      bottom = top + sign.height * hud.height / 100,
    }
  end
  return hud
end

local function folder_marks(enemy)
  local tag, aimed, waited = "", false, false
  for _, fighter in ipairs(battle_state.fighters) do
    if fighter.id == enemy and battle_state.folder.active then
      tag, aimed, waited = fighter.tag, fighter.targeted, fighter.queued
    end
  end
  return tag, aimed, waited
end

local function draw_parts(document, id, enemy, bar)
  local x, y = bar.left, bar.top
  set_property(document, id .. "-frame", "left", pixels(x))
  set_property(document, id .. "-frame", "top", pixels(y))
  set_property(document, id .. "-fill", "left", pixels(x + 2))
  set_property(document, id .. "-fill", "top", pixels(y + 2))
  local width = fill_width(bar)
  set_property(document, id .. "-fill", "width", pixels(width))
  draw_fill(document, enemy, width, bar.red, bar.green)
  set_property(document, id .. "-value", "left", pixels(x + value_offset(bar.hp)))
  set_property(document, id .. "-value", "top", pixels(y - 9))
  draw_hp_value(document, enemy, bar.hp)
end

-- The line from the outline's bottom-left corner to the node, both ends drawn.
local function draw_line(document, id, x, y)
  local dx, dy = -x, -(y + 6)
  set_property(document, id .. "-line", "left", pixels(x))
  set_property(document, id .. "-line", "top", pixels(y + 6))
  set_property(document, id .. "-line", "width", pixels(math.sqrt(dx * dx + dy * dy) + 1))
  local turn = string.format("rotate(%.2fdeg)", math.deg(math.atan(dy, dx)))
  set_property(document, id .. "-line", "transform", turn)
end

local function draw_bar(document, enemy, bar, hud, placed)
  local id = "hb-" .. enemy
  local x, y = bar.left, bar.top
  local tag, aimed, waited = folder_marks(enemy)
  local ex, ey, ew, eh = bar_extent(document, id, x, y, tag ~= "", bar.hp)
  local top, left = battle_zones.clear_of_hud(hud, bar.x, bar.y, ex, ey, ew, eh, placed)
  set_property(document, id, "left", left .. "%")
  set_property(document, id, "top", top .. "%")
  draw_parts(document, id, enemy, bar)
  set_class(document, id .. "-tag", "hidden", tag == "")
  set_class(document, id, "targeted", aimed)
  set_class(document, id, "queued", waited)
  if tag ~= "" then
    painter.set_text(document, id .. "-tag", tag)
    set_property(document, id .. "-tag", "left", pixels(x - 12))
    set_property(document, id .. "-tag", "top", pixels(y - 9))
  end
  draw_line(document, id, x, y)
end

function battle_hp_bars.draw(document)
  local shown = battle.hp_bars()
  -- Enemy life bars (a dwe improvement): the modern look draws them too while the option is on.
  set_class(document, "hp-bars", "always", shown.always or battle_state.folder.active)
  local bars = {}
  for _, bar in ipairs(shown.bars) do
    bars[bar.enemy] = bar
  end
  local placed = {}
  local signs = battle.stun_signs()
  local hud = sign_boxes(document, signs, placed)
  for enemy = 1, max_enemies do
    local bar = bars[enemy]
    set_class(document, "hb-" .. enemy, "hidden", bar == nil)
    if bar ~= nil then
      hud = hud or battle_zones.hud(document)
      draw_bar(document, enemy, bar, hud, placed)
    end
  end
  battle_state.bar_boxes = {}
  for index = #signs + 1, #placed do
    battle_state.bar_boxes[#battle_state.bar_boxes + 1] = placed[index]
  end
end
