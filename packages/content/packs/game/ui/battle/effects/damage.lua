-- The numbers over the fighters (packages/screens: damage_numbers.hpp; battle.numbers()): the
-- anchor in percent of the window, the first digit's offset from it in the original's pixels, the
-- value, its kind and its icon. Each digit is 8 pixels square, 7 apart (utils2.c: drawEntityText);
-- the icon, when there is one, is 8 pixels square right before the first digit (entity_text.c:
-- renderEntityText, utils2.c: drawEntityTextIcon).

battle_damage = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property

-- Four fighters with up to 8 numbers each, of up to 4 digits (entity_text.c: ENTITY_TEXT_DATA).
local max_numbers = 32
local number_digits = 4

local function draw_icon(document, index, icon)
  local icon_id = "di-" .. index
  set_class(document, icon_id, "hidden", icon == nil)
  painter.swap_class(document, icon_id, "icon", icon ~= nil and ("i-" .. icon) or nil)
  if icon ~= nil and painter.changed(icon_id .. " text", icon) then
    lookup(document, icon_id):set_text(battle_state.text("battle.number_icon." .. icon))
  end
end

local function draw_number(document, index, shown, hud, placed)
  local id = "dn-" .. index
  -- A skin may write the icon as a word: its measured width, else the original's 8 pixels.
  local icon_width = 0
  if shown.icon ~= nil then
    local _, _, w = lookup(document, "di-" .. index):rect()
    icon_width = math.max(24, w)
  end
  local width = icon_width + #tostring(shown.value or "") * 24
  local dx, dy = shown.dx * 3, shown.dy * 3
  local top, left =
    battle_zones.clear_of_hud(hud, shown.x, shown.y, dx - icon_width, dy, width, 24, placed)
  set_property(document, id, "left", left .. "%")
  set_property(document, id, "top", top .. "%")
  set_property(document, id, "transform", "translate(" .. dx .. "dp, " .. dy .. "dp)")
  set_class(document, id, "poison", shown.kind == "poison")
  set_class(document, id, "gain", shown.kind == "gain")
  draw_icon(document, index, shown.icon)
  local digits = tostring(shown.value)
  for place = 0, number_digits - 1 do
    local digit = string.sub(digits, place + 1, place + 1)
    battle_widgets.draw_digit(painter, document, "dd-" .. index .. "-" .. place, digit)
  end
end

function battle_damage.draw(document)
  local list = battle.numbers()
  local count = math.min(max_numbers, #list)
  local hud = count > 0 and battle_zones.hud(document) or nil
  local placed = battle_zones.bar_boxes()
  for index = 0, max_numbers - 1 do
    set_class(document, "dn-" .. index, "hidden", index >= count)
    if index < count then
      draw_number(document, index, list[index + 1], hud, placed)
    end
  end
end
