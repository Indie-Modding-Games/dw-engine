-- The partner's HP and MP under the field menu (menu_vitals, an improvement): each pool's label,
-- current / max and a bar, from the field HUD's pools; the current value also as the original's HUD
-- digits (common/hud_digits.lua), for a skin that draws the battle's bars here.

pause_vitals = {}

local function fill(value, max)
  if max <= 0 then
    return 0
  end
  return math.max(0, math.min(100, value * 100 / max))
end

local function set_class(document, id, class, on)
  local element = document:get(id)
  if element:has_class(class) ~= on then
    element:set_class(class, on)
  end
end

function pause_vitals.draw(document)
  local shown = options.get("menu_vitals") ~= false and not pause_state.at_title
  document:get("vitals-box"):set_class("hidden", not shown)
  if not shown then
    return
  end
  for index, pool in ipairs(partner.status().pools) do
    local prefix = "menu-vital-" .. (index - 1)
    local value = math.max(0, math.min(pool.value, pool.max))
    document:get(prefix):set_class(pool.id, true)
    document:get(prefix .. "-label"):set_text(pool.label_key ~= "" and t(pool.label_key) or "")
    document:get(prefix .. "-value"):set_text(value .. "/" .. pool.max)
    document:get(prefix .. "-fill"):set_property("width", fill(value, pool.max) .. "%")
    hud_digits.draw(document, prefix .. "-d-", value, set_class)
  end
end
