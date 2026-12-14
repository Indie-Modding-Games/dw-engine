-- The Perks tab (apps/docs/architecture/rulesets.md, «Player level perks»): every player level from
-- 1 to 10 with the perks it gives, as sentences built from each perk and its number, the levels the
-- player reached marked and the current one framed. The tab shows only when the ruleset has perks
-- (player.perks.on); the game publishes each level's perks as "key=value,..."
-- (player.perks.level.<n>).

pause_perks = {}

local highest_level = 10
local tab_names = { "player", "chart", "medals", "card", "city", "perks" }
local tab_edges = 24

function pause_perks.on()
  return ui.setting("player.perks.on") == true
end

local function sentence(key, value)
  local signed = value > 0 and string.format("+%d", value) or string.format("%d", value)
  local text_key = "pause_menu.perk." .. key
  local text = t(text_key, { value = string.format("%d", value), signed = signed })
  return text ~= text_key and text or string.format("%s %s", key, signed)
end

local function sentences(line)
  local parts = {}
  for key, value in string.gmatch(line or "", "([%w_]+)=(%-?%d+)") do
    parts[#parts + 1] = sentence(key, tonumber(value))
  end
  return parts
end

-- With the Perks tab the strip holds six tabs: each label is squeezed into its tab.
local function fit_tab_labels(document)
  for _, name in ipairs(tab_names) do
    local tab = document:get("player-tab-" .. name)
    fit_text.fit(document:get("player-tab-" .. name .. "-label"), nil, function()
      local _, _, width = tab:rect()
      return width - tab_edges
    end, "50% 50%")
  end
end

function pause_perks.refresh(document)
  local on = pause_perks.on()
  document:get("panel"):set_class("has-perks", on)
  document:get("player-tab-perks"):set_class("hidden", not on)
  document:get("player-perks"):set_class("hidden", not on)
  if on then
    fit_tab_labels(document)
  end
  local level = math.floor(tonumber(ui.setting("player.level")) or 0)
  document:get("perks-level"):set_text(string.format("%d", level))
  for n = 1, highest_level do
    local parts = sentences(ui.setting(string.format("player.perks.level.%d", n)))
    local row = document:get("perk-row-" .. n)
    row:set_class("reached", n <= level)
    row:set_class("current", n == level)
    row:set_class("empty", #parts == 0)
    local label = t("pause_menu.perk_level", { level = string.format("%d", n) })
    document:get("perk-level-" .. n):set_text(label)
    local words = document:get("perk-words-" .. n)
    words:set_text(#parts > 0 and table.concat(parts, "  /  ") or t("pause_menu.perks_none"))
    fit_text.fit(document:get("perk-text-" .. n), { words })
  end
end
