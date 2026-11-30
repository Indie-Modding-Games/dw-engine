-- The partner's menu. The game publishes the partner's status and the bag as settings
-- (packages/screens: partner_status_view.hpp, bag_view.hpp) and bumps partner.revision and
-- bag.revision once per change; this script draws them and sends the player's choices with ui.send.
-- What an item does, whether the partner takes it, how the bag sorts: all of it is the game's.

local pages = { "status", "tech", "items", "care" }
local first_entry =
  { status = "tab-status", tech = "tech-change", items = "slot-0", care = "care-praise" }
local max_slots = 30
local pool_bars = 2
local stat_bars = 4
local meters = 3
local max_conditions = 7

-- The original's labels: the item options (main.item_menu_labels: use, move, sort, drop), the sort
-- orders (main.inventory_sort_labels) and the drop's question (main.inventory_confirm_labels).
local option_names = { "use", "move", "sort", "drop" }
local sort_orders = 3
local bits_label_key = "common.bits"
local context_setting = "partner_menu.context"
local battle_context = "battle"
local shortcut_context = "shortcut"

local function original_label(block, slot)
  return t(string.format("main.%s.%04d", block, slot))
end

local current = "status"
local editing_tech = false
-- The change view's help page is open (game_menu.c: renderDigimonMovesView, MENU_STATE 8).
local tech_help_open = false
local tech_icon_time = 0
local tech_info_focus = nil
local tech_info_revision = nil
local status_condition_bob = nil
-- The open box over the bag (options, sort-box, confirm-box) and its entries, or nil.
local box = nil
local box_parent = nil
local box_entries = {
  options = { "opt-use", "opt-move", "opt-sort", "opt-drop" },
  ["sort-box"] = { "sort-0", "sort-1", "sort-2" },
  ["confirm-box"] = { "confirm-yes", "confirm-no" },
}
-- The slot the options are for, and the slot being moved (move picks its destination next).
local picked = nil
local moving = nil
local row_offset = 0

local function setting(name, fallback)
  local value = ui.setting(name)
  if value == nil then
    return fallback
  end
  return value
end

local function number(name)
  return math.floor(setting(name, 0))
end

-- The bag's slots the document has: the ruleset's, up to the document's slot-0 to slot-29.
local function slot_count()
  return math.min(number("bag.slot.count"), max_slots)
end

-- The bag slot the cursor is on, or nil.
local function focused_slot(document)
  for index = 0, slot_count() - 1 do
    if document:get("slot-" .. index):has_focus() then
      return index
    end
  end
  return nil
end

local function text(key, arguments)
  if key == nil or key == "" then
    return ""
  end
  return t(key, arguments)
end

local function percent(value, minimum, maximum)
  if maximum <= minimum then
    return 0
  end
  return math.max(0, math.min(100, (value - minimum) * 100 / (maximum - minimum)))
end

local function slot_setting(index, field)
  return "bag.slot." .. index .. "." .. field
end

-- The battle opens this same bag over the fight (battle_tick.c: tamerTickBattle calls
-- addInventoryUI): only its items page, which closes back into the battle, and its Use throws the
-- item to the partner once the boxes have closed (inventory.c: tickInventoryUI,
-- startThrowingItem). What a battle can use is the game's (the slots' usable and discardable).
local function in_battle()
  return ui.setting(context_setting) == battle_context
end

-- The skin's layout of this menu (skin.yaml layout: partner_menu: menu): "original" lays it out as
-- the original game's (its status and tech pages, its item screen, Cancel closing it back to the
-- pause menu), anything else as the modern look's tabs.
local function original_menu()
  return ui.layout("menu") == "original"
end

-- The skin's look of the status, tech and item pages (skin.yaml layout: partner_menu: pages):
-- "original" draws them as the original game's full screens (the page classes on #scrim).
local function original_pages()
  return ui.layout("pages") == "original"
end

-- skin.yaml layout: partner_menu: pages: "compact" is one page for the partner, its status with
-- its techniques, no tab row, and Cancel closing the menu back to the pause menu.
local function compact_menu()
  return ui.layout("pages") == "compact"
end

-- The pause menu's entry this menu was opened for, "items" or "partner": the pause menu focuses
-- it again when Cancel goes back there (close_menu).
local opened_on = "partner"

local function slot_filled(index)
  return index < number("bag.slot.count") and not setting(slot_setting(index, "empty"), true)
end

-- In a battle the bag lays out only up to its last filled row, so it stays short over the fight.
local function shown_slot_count()
  local count = number("bag.slot.count")
  if not in_battle() then
    return count
  end
  local last = -1
  for index = 0, count - 1 do
    if slot_filled(index) then
      last = index
    end
  end
  return math.min(count, (math.floor(math.max(last, 0) / 2) + 1) * 2)
end

local function draw_bar(document, prefix, list, index)
  local base = list .. "." .. index .. "."
  local value = number(base .. "value")
  document:get(prefix .. "-label"):set_text(text(setting(base .. "label", "")))
  document:get(prefix):set_text(tostring(value))
  document
    :get(prefix .. "-fill")
    :set_property("width", percent(value, number(base .. "min"), number(base .. "max")) .. "%")
end

-- Whether the page shows its extras (the status_extras option, on unless turned off).
local function extras_shown()
  return options.get("status_extras")
end

-- A time of day as the clock shows it, 08:30.
local function clock_time(hour, minute)
  return string.format("%02d:%02d", hour, minute)
end

-- The care meters whose number is a percentage, written with a "%" (partner_menu.percent.value):
-- happiness (-100 to 100, the share of the happiest) and discipline (0 to 100). The virus bar is a
-- count of the partner's toilet mistakes, 0 to 16 in the original's rules, so it stays bare. The
-- tiredness, 0 to 100, is one too.
local percent_meters = { [0] = true, [1] = true }

local function percent_text(value)
  return t("partner_menu.percent.value", { value = value })
end

-- A care meter. A two-tone one fills the bar from the minimum to the middle of its range, then
-- fills it again in its second colour from the middle to the maximum (game_menu.c:
-- renderDigimonStatsView: happiness, discipline).
local function draw_meter(document, index)
  local prefix = "meter-" .. index
  local base = "partner.meter." .. index .. "."
  draw_bar(document, prefix, "partner.meter", index)
  if percent_meters[index] then
    document:get(prefix):set_text(percent_text(number(base .. "value")))
  end
  local high = 0
  if setting(base .. "two_tone", false) then
    local value, low, top = number(base .. "value"), number(base .. "min"), number(base .. "max")
    local middle = (low + top) / 2
    document:get(prefix .. "-fill"):set_property("width", percent(value, low, middle) .. "%")
    high = percent(value, middle, top)
  end
  if original_menu() then
    local value, low, top = number(base .. "value"), number(base .. "min"), number(base .. "max")
    local pink = percent(value, low, (low + top) / 2)
    if extras_shown() then
      -- With the extras the bars are narrower, to leave room for their numbers: the same fills as
      -- shares of the bar (the virus's 3 pixels a point too, 150 pixels being the whole bar).
      local share = index == 2 and math.max(0, math.min(100, value * 6)) or pink
      document:get(prefix .. "-fill"):set_property("width", share .. "%")
      document:get(prefix .. "-high"):set_property("width", high .. "%")
      return
    end
    if index == 2 then
      document
        :get(prefix .. "-fill")
        :set_property("width", math.max(0, math.min(150, value * 9)) .. "dp")
    else
      document:get(prefix .. "-fill"):set_property("width", math.floor(pink / 2) * 3 .. "dp")
    end
    document:get(prefix .. "-high"):set_property("width", math.floor(high / 2) * 3 .. "dp")
    return
  end
  document:get(prefix .. "-high"):set_property("width", high .. "%")
end

-- The carer's level and bar under the panel while the status shows (the poop cleanup, carer
-- namespace), with the key that opens the achievements; hidden while the cleanup is off.
local function draw_carer(document)
  local state = carer.state()
  local shown = state ~= nil and state.kit and current == "status"
  document:get("status-carer"):set_class("hidden", not shown)
  if not shown then
    return
  end
  document
    :get("status-carer-level")
    :set_text(t("poop_care.bar.label") .. ": " .. t(state.level_key))
  document:get("status-carer-score"):set_text(t("poop_care.bar.score", { score = state.score }))
  document:get("status-carer-fill"):set_property("width", string.format("%d%%", state.progress))
  document:get("status-carer-key"):set_prompt("tab_next", true)
end

-- The page's extras, which the original keeps hidden (the status_extras option, on by default):
-- the tiredness as a plain bar after the care meters, the numbers of the care bars, the counts of
-- care mistakes and battles, the hours it is awake today, the hours of life left and the evolution
-- counter with the hours its level checks from. The original look names the tiredness bar with the
-- tired need's word, short like the other bars' names, and writes the waking hours in the Active
-- field, hour to hour, as its two-digit fields, in an inset of its own (the class active-hours).
local function draw_extras(document)
  local extras = extras_shown()
  local original = original_menu()
  document:get("scrim"):set_class("status-extras", extras)
  document:get("status-active"):set_class("active-hours", extras and original)
  -- Keep the two progression timers visible in the unified dashboard even when the optional
  -- legacy extras (awake hours, battles and care mistakes) are disabled.
  local hours, check = number("partner.evolution.hours"), number("partner.evolution.check_hours")
  local evolution = check >= 0
      and t("partner_menu.evolution.value", { hours = hours, check = check })
    or t("partner_menu.hours.value", { hours = hours })
  -- The evolution timer info (the evolution_timer_info option, on by default): the hours left to
  -- the check instead of the counter, and the lifetime marked when it is short.
  local timer_info = options.get("evolution_timer_info")
  local left = math.floor(setting("partner.evolution.hours_left", -1))
  if timer_info and check >= 0 and left >= 0 then
    evolution = left > 0 and t("partner_menu.evolution.left", { left = left })
      or t("partner_menu.evolution.due")
  end
  local lifetime = document:get("status-lifetime-value")
  lifetime:set_text(t("partner_menu.hours.value", { hours = number("partner.lifetime_hours") }))
  lifetime:set_class("life-short", timer_info and setting("partner.life_short", false) == true)
  document:get("status-evolution-value"):set_text(evolution)
  if not extras then
    return
  end
  local value = number("partner.tiredness.value")
  local fill = percent(value, number("partner.tiredness.min"), number("partner.tiredness.max"))
  document:get("tiredness-label"):set_text(
    original and t("partner_menu.condition.tired") or text(setting("partner.tiredness.label", ""))
  )
  document:get("tiredness"):set_text(percent_text(value))
  document:get("tiredness-fill"):set_property("width", fill .. "%")
  document:get("status-mistakes-value"):set_text(tostring(number("partner.care_mistakes")))
  document:get("status-battles-value"):set_text(tostring(number("partner.battles")))
  local wake_hour, sleepy_hour =
    number("partner.awake.wake_hour"), number("partner.awake.sleepy_hour")
  document:get("status-awake-value"):set_text(t("partner_menu.awake.value", {
    wake = clock_time(wake_hour, number("partner.awake.wake_minute")),
    sleepy = clock_time(sleepy_hour, number("partner.awake.sleepy_minute")),
  }))
  if original then
    document:get("status-active"):set_text(string.format("%02d-%02d", wake_hour, sleepy_hour))
  end
  -- The hours since its last change of level over the hours from which its level checks for an
  -- evolution, both in hours like the lifetime ("29/72 h"); just the hours when its level does not
  -- evolve by itself.
end

-- The species' favourite food (the favorite_food option, an engine improvement on by default; the
-- original shows none): a row under the weight with the item's name, «None» for a species without.
local function draw_favorite_food(document)
  local shown = options.get("favorite_food")
  document:get("scrim"):set_class("favorite-food", shown)
  document:get("status-food-line"):set_class("hidden", not shown)
  local food = setting("partner.favorite_food", "")
  document
    :get("status-food")
    :set_text(food ~= "" and t(food) or t("partner_menu.favorite_food.none"))
end

local StatusValues = { "status-age", "status-weight" }

local function fit_status_values(document)
  for _, id in ipairs(StatusValues) do
    local value_box = document:get(id)
    local value = document:get(id .. "-text")
    fit_text.fit(value, nil, function()
      local box_left, _, box_width = value_box:rect()
      local text_left, _, text_width = value:rect()
      local before = text_left - box_left
      local after = box_left + box_width - text_left - text_width
      if after < 0 or before <= after then
        return box_width - 2 * before
      end
      return box_width - after
    end)
  end
end

local function draw_status(document)
  -- The partner's own name when the player gave one, else its species' (PARTNER_ENTITY.name); the
  -- species on its own line.
  local species = text(setting("partner.name", ""))
  local nickname = setting("partner.nickname", "")
  local shown = nickname ~= "" and nickname or species
  local name_box = document:get("status-name")
  local name_text = document:get("status-name-text")
  name_text:set_text(shown)
  -- The box holds 12 letters; a longer name (Machinedramon) widens it.
  local long = ((utf8 and utf8.len(shown)) or #shown) > 12
  name_box:set_class("long", long)
  -- Twelve wide letters (a nickname in capitals) still run past the box in the original's font:
  -- the name is squeezed into the box's inside, the room its border and padding leave on each side
  -- of the text (common/fit_text.lua).
  fit_text.fit(name_text, nil, function()
    local box_left, _, box_width = name_box:rect()
    local text_left = name_text:rect()
    return box_width - 2 * (text_left - box_left)
  end)
  document:get("scrim"):set_class("long-name", long)
  document:get("status-species"):set_text(species)
  document
    :get("status-lives")
    :set_text(t("partner_menu.lives", { lives = number("partner.lives") }))
  local original = original_menu()
  document:get("status-age-text"):set_text(
    original and tostring(number("partner.age"))
      or t("partner_menu.age.value", { days = number("partner.age") })
  )
  document:get("status-weight-text"):set_text(
    original and tostring(number("partner.weight"))
      or t("partner_menu.weight.value", { weight = number("partner.weight") })
  )
  fit_status_values(document)
  draw_favorite_food(document)
  for index = 0, 2 do
    local icon = document:get("status-special-" .. index)
    local value = math.floor(setting("partner.profile.special." .. index, -1))
    icon:set_class("hidden", value < 0 or value > 6)
    for special = 0, 6 do
      icon:set_class("profile-special-" .. special, value == special)
    end
  end
  local kind = number("partner.profile.type")
  document:get("status-type"):set_class("hidden", kind < 1 or kind > 3)
  for value = 1, 3 do
    document:get("status-type"):set_class("profile-type-" .. value, kind == value)
  end
  local pattern = math.floor(setting("partner.profile.active", -1))
  local activity = ""
  if pattern >= 0 and pattern < 5 then
    -- The original draws one 48-pixel cell of this label per pattern: the words start at the
    -- characters 1, 8, 17, 23 and 30 of each language's text (sunup, day, groggy, sleepy, sunset).
    local characters = {}
    for character in original_label("status_view_labels", 2):gmatch("[^\128-\191][\128-\191]*") do
      characters[#characters + 1] = character
    end
    local starts = { 1, 8, 17, 23, 30 }
    local first = starts[pattern + 1]
    local last = pattern < 4 and starts[pattern + 2] - 1 or #characters
    if #characters >= starts[5] then
      activity =
        table.concat(characters, "", first, math.min(last, #characters)):match("^%s*(.-)%s*$")
    end
  elseif pattern == 5 then
    activity = string.sub(original_label("status_view_labels", 1), -5)
  end
  document:get("status-active"):set_text(activity)
  local lives = math.max(0, math.min(3, number("partner.lives")))
  for index = 0, 2 do
    document:get("life-fill-" .. index):set_class("hidden", index >= lives)
  end
  local words = {}
  for word in string.gmatch(original_label("status_view_labels", 1), "%S+") do
    words[#words + 1] = word
  end
  document:get("status-life-label"):set_text(words[2] or "")
  -- HP and MP: the numbers, now and at most, and a bar of the maximum (game_menu.c:
  -- renderDigimonStatsView).
  -- skin.yaml layout: partner_menu: pool: "current" fills the bar with the amount left over the
  -- maximum instead.
  local pool_now = { number("partner.hp"), number("partner.mp") }
  local pool_current = ui.layout("pool") == "current"
  for index = 0, pool_bars - 1 do
    draw_bar(document, "pool-" .. index, "partner.pool", index)
    local maximum = number("partner.pool." .. index .. ".value")
    if pool_current then
      document
        :get("pool-" .. index .. "-fill")
        :set_property("width", percent(pool_now[index + 1], 0, maximum) .. "%")
    end
    document:get("pool-" .. index):set_text(
      original and tostring(pool_now[index + 1]) or (pool_now[index + 1] .. " / " .. maximum)
    )
    document:get("pool-" .. index .. "-max"):set_text(tostring(maximum))
  end
  for index = 0, stat_bars - 1 do
    draw_bar(document, "stat-" .. index, "partner.stat", index)
  end
  for index = 0, meters - 1 do
    draw_meter(document, index)
  end
  document:get("meter-0-label"):set_class("negative", number("partner.meter.0.value") < 0)
  document:get("meter-1-label"):set_class("low", number("partner.meter.1.value") < 50)
  -- The original's labels are English pictures: other languages write them with the font
  -- (status-text), and the condition names in full (the partner.meter labels).
  local pictures = (ui.setting("language") or "en") == "en"
  document:get("scrim"):set_class("status-text", not pictures)
  if original_menu() and pictures then
    document:get("meter-1-label"):set_text(words[1] or "")
    document:get("meter-2-label"):set_text(words[3] or "")
  end
  draw_extras(document)
  draw_carer(document)
  local count = number("partner.condition.count")
  for index = 0, max_conditions - 1 do
    local condition = document:get("condition-" .. index)
    condition:set_class("hidden", index >= count)
    if index < count then
      local key = setting("partner.condition." .. index .. ".key", "")
      condition:set_text(text(key))
      for _, name in ipairs({
        "sleepy",
        "tired",
        "hungry",
        "needs_toilet",
        "sulking",
        "injured",
        "sick",
      }) do
        condition:set_class("profile-condition-" .. name, key == "partner_menu.condition." .. name)
      end
    end
  end
  document:get("no-condition"):set_class("hidden", count > 0)
end

-- The abbreviations are read from the local disc's tables, without duplicating their texts in the
-- pack.
local function tech_value_label(field, value)
  if value <= 0 then
    return ""
  end
  if original_menu() then
    if field == "range" then
      local labels = original_label("tech_view_labels", 0)
      local entries = {}
      for label in string.gmatch(labels, "%S+") do
        entries[#entries + 1] = label
      end
      if #entries == 4 and entries[value] ~= nil then
        return entries[value]
      end
    elseif field == "effect" then
      local labels = original_label("status_view_labels", 6)
      if #labels == 16 then
        return string.sub(labels, (value - 1) * 4 + 1, value * 4)
      end
    end
  end
  return t("partner_menu.tech." .. field .. "." .. value)
end

local function draw_tech(document)
  for index = 0, 3 do
    local base = "partner.technique." .. index .. "."
    local filled = not setting(base .. "empty", true)
    local name_box = document:get("tech-name-" .. index)
    local name_text = document:get("tech-name-text-" .. index)
    name_text:set_text(filled and text(setting(base .. "name", "")) or "")
    fit_text.fit(name_text, nil, function()
      local box_left, _, box_width = name_box:rect()
      return box_width - (name_text:rect() - box_left)
    end)
    local boosted = filled and setting(base .. "boosted", false)
    for _, field in ipairs({ "power", "mp" }) do
      local value = document:get("tech-" .. field .. "-" .. index)
      value:set_text(filled and tostring(number(base .. field)) or "")
      value:set_class("boosted", boosted)
    end
    for _, field in ipairs({ "range", "effect" }) do
      local value = number(base .. field)
      -- renderDigimonMovesView names the final's range from a part of the text area that holds
      -- nothing: the original's Final row shows no range, whatever the technique's (measured with
      -- ranges 1, 2 and 3).
      local shown = filled
        and value > 0
        and not (index == 3 and field == "range" and original_menu())
      document
        :get("tech-" .. field .. "-" .. index)
        :set_text(shown and tech_value_label(field, value) or "")
    end
    for effect = 1, 4 do
      document
        :get("tech-effect-" .. index)
        :set_class("effect-" .. effect, filled and number(base .. "effect") == effect)
    end
  end
end

-- game_menu.c: renderDigimonMovesSelected: the focused technique's panel sits on the right while
-- the cursor is in the grid's first three columns, on the left otherwise.
local function draw_tech_info(document)
  for index = 0, 55 do
    if document:get("tech-choice-" .. index):has_focus() then
      local revision = ui.setting("partner.revision")
      if tech_info_focus == index and tech_info_revision == revision then
        return
      end
      tech_info_focus, tech_info_revision = index, revision
      local base = "partner.technique.choice." .. index .. "."
      local known = setting(base .. "known", false)
      document:get("tech-info"):set_class("info-right", index % 8 <= 2)
      local name_box = document:get("tech-info-name")
      local name_text = document:get("tech-info-name-text")
      name_text:set_text(known and text(setting(base .. "name", "")) or "")
      -- A long name (a translation's, most of all) is squeezed into the box's inside rather than
      -- run past it, as on the sheet's name box (draw_status).
      fit_text.fit(name_text, nil, function()
        local box_left, _, box_width = name_box:rect()
        local text_left = name_text:rect()
        return box_width - 2 * (text_left - box_left)
      end)
      for _, field in ipairs({ "power", "mp", "range", "effect" }) do
        local value = number(base .. field)
        local label = ""
        if known then
          if field == "power" or field == "mp" then
            label = tostring(value)
          elseif value > 0 then
            label = tech_value_label(field, value)
          end
        end
        local info_value = document:get("tech-info-" .. field)
        info_value:set_text(label)
        info_value:set_class(
          "boosted",
          known and (field == "power" or field == "mp") and setting(base .. "boosted", false)
        )
      end
      return
    end
  end
end

local function draw_tech_choices(document)
  for index = 0, 55 do
    local base = "partner.technique.choice." .. index .. "."
    local button = document:get("tech-choice-" .. index)
    local label = text(setting(base .. "name", ""))
    document:get("tech-cell-" .. index):set_text(label ~= "" and label or "-")
    button:set_class("known", setting(base .. "known", false))
    button:set_class("compatible", number(base .. "slot") >= 0)
    button:set_class("equipped", setting(base .. "equipped", false))
    for special = 0, 6 do
      button:set_class("special-" .. special, number(base .. "special") == special)
    end
    button:set_class("unavailable", not setting(base .. "available", false))
    button:set_class("boosted", setting(base .. "boosted", false))
  end
end

-- The change view's help page (game_menu.c: renderDigimonMovesView, MENU_STATE 8): the original's
-- heading and legend (main.tech_view_labels 3 to 8, Unusable twice) and two hints whose button is
-- the key of the device in use.
local function draw_tech_help(document)
  document:get("tech-help-title"):set_text(original_label("tech_view_labels", 3))
  for row, label in ipairs({ 4, 5, 6, 7, 7, 8 }) do
    document
      :get("tech-help-legend-label-" .. (row - 1))
      :set_text(original_label("tech_view_labels", label))
  end
end

local function show_tech_help(document, open)
  tech_help_open = open
  document:get("scrim"):set_class("tech-help", open)
end

local function finish_tech_edit(document)
  if not setting("partner.technique.can_finish", false) then
    document:get("tech-message"):set_text(t("partner_menu.tech.need_attack"))
    return
  end
  editing_tech = false
  document:get("tech-info"):set_class("hidden", true)
  document:get("scrim"):set_class("tech-editing", false)
  document:get("tech-picker"):set_class("hidden", true)
  document:get("tech-message"):set_text("")
  document:get("tech-change"):focus()
end

function close_or_finish_tech_edit(document)
  if editing_tech then
    finish_tech_edit(document)
  else
    close_menu(document)
  end
end

function start_tech_edit(document)
  local available = false
  for slot = 0, 55 do
    available = available or setting("partner.technique.choice." .. slot .. ".available", false)
  end
  if not available then
    document:get("tech-message"):set_text(t("partner_menu.tech.unavailable"))
    return
  end
  editing_tech = true
  tech_info_focus, tech_info_revision = nil, nil
  document:get("tech-info"):set_class("hidden", false)
  document:get("scrim"):set_class("tech-editing", true)
  document:get("tech-picker"):set_class("hidden", false)
  document:get("tech-message"):set_text("")
  draw_tech_choices(document)
  for slot = 0, 55 do
    if setting("partner.technique.choice." .. slot .. ".available", false) then
      document:get("tech-choice-" .. slot):focus()
      draw_tech_info(document)
      break
    end
  end
end

local function assign_technique(document, slot)
  if slot == nil or not setting("partner.technique.choice." .. slot .. ".available", false) then
    document:get("tech-message"):set_text(t("partner_menu.tech.unavailable"))
    return
  end
  document:get("tech-message"):set_text("")
  ui.send("partner_toggle_technique", number("partner.technique.choice." .. slot .. ".slot"))
end

function toggle_technique(document, slot)
  if compact_menu() and editing_tech then
    document:get("tech-choice-" .. slot):focus()
    draw_tech_info(document)
  end
  assign_technique(document, slot)
end
-- The slot the boxes over the bag are open on keeps its cursor under them (inventory.c:
-- renderInventoryTop draws it in every state).
local function mark_picked(document)
  for index = 0, max_slots - 1 do
    document:get("slot-" .. index):set_class("picked", box ~= nil and picked == index)
  end
end

local function draw_bag(document)
  local count = shown_slot_count()
  local original = original_menu()
  local rows = count > 10 and 9 or 5
  row_offset = math.max(0, math.min(row_offset, math.ceil(count / 2) - rows))
  local total_rows = math.ceil(count / 2)
  local scrollbar = document:get("bag-scrollbar")
  scrollbar:set_class("hidden", not original or total_rows <= rows)
  if original and total_rows > rows then
    local track_height = 182 - 25
    local thumb_height = math.floor(track_height * rows / total_rows)
    local thumb_top = math.floor((track_height - thumb_height) * row_offset / (total_rows - rows))
    document:get("bag-scroll-thumb"):set_property("height", ((thumb_height + 1) * 3) .. "dp")
    document:get("bag-scroll-thumb"):set_property("top", (thumb_top * 3) .. "dp")
  end
  for index = 0, max_slots - 1 do
    local slot = document:get("slot-" .. index)
    slot:set_class(
      "hidden",
      index >= count or (original and (index < row_offset * 2 or index >= (row_offset + rows) * 2))
    )
    if index < count then
      bag_slot.draw(
        document,
        "slot-" .. index,
        index,
        not original_menu() and t("partner_menu.bag.empty") or ""
      )
      slot:set_class("moving", moving == index)
    end
  end
  mark_picked(document)
  document:get("bag-money"):set_text(t(bits_label_key) .. " " .. number("bag.money"))
  local result = setting("bag.result", "")
  document:get("bag-result"):set_text(text(result, { name = text(setting("bag.result_item", "")) }))
end

local function focus_slot(document, index)
  if original_menu() then
    local row = math.floor(index / 2)
    local rows = shown_slot_count() > 10 and 9 or 5
    if row < row_offset then
      row_offset = row
    elseif row >= row_offset + rows then
      row_offset = row - rows + 1
    end
    draw_bag(document)
  end
  document:get("slot-" .. index):focus()
end

-- The description of the focused item, below the list; none for an empty slot (inventory.c:
-- renderInventoryBottom, which redraws it with updateItemDescription when the cursor moves). The
-- original keeps showing the description of the slot under the cursor while an item moves (state 4
-- draws only the red outline round the item that moves); the modern look asks where to put the item
-- instead.
local function draw_description(document)
  local description = ""
  if moving ~= nil and not original_menu() then
    description =
      t("partner_menu.bag.move_prompt", { name = text(setting(slot_setting(moving, "name"), "")) })
  elseif box ~= nil and picked ~= nil then
    -- A box over the bag keeps the description of the item it was opened on, as the original's
    -- options box does.
    description = bag_slot.description(picked)
  else
    local index = focused_slot(document)
    if index ~= nil then
      description = bag_slot.description(index)
    end
  end
  document:get("bag-description"):set_text(description)
end

local function draw_care(document)
  document:get("care-result"):set_text(text(setting("partner.care_result", "")))
end

local function draw_boxes(document)
  for index, name in ipairs(option_names) do
    document:get("opt-" .. name):set_text(original_label("item_menu_labels", index - 1))
  end
  for index = 0, sort_orders - 1 do
    document:get("sort-" .. index):set_text(original_label("inventory_sort_labels", index))
  end
  document:get("confirm-text"):set_text(original_label("inventory_confirm_labels", 0))
  document:get("confirm-yes"):set_text(original_label("inventory_confirm_labels", 1))
  document:get("confirm-no"):set_text(original_label("inventory_confirm_labels", 2))
end

local function draw_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
  -- The tech page's Change Techniques and Cancel name the key of the device in use (a PC game: the
  -- keyboard's keys first, a pad's buttons when a pad plays), where the original draws its pad
  -- glyphs (game_menu.c: drawDigimonMovesText).
  document:get("tech-change-icon"):set_prompt("confirm")
  document:get("tech-cancel-icon"):set_prompt("cancel")
  document:get("tech-help-key"):set_prompt("extra")
  document:get("tech-help-cancel-key"):set_prompt("confirm")
  document:get("throw-previous-key"):set_prompt("tab_previous")
  document:get("throw-next-key"):set_prompt("tab_next")
end

-- A co-op guest's battle bag: Q and E pick the partner its item flies to (bag.throw_pick).
local function draw_throw_hint(document)
  document
    :get("throw-hint")
    :set_class("hidden", not (in_battle() and setting("bag.throw_pick", false)))
end

local function draw(document)
  draw_status(document)
  draw_tech(document)
  draw_tech_choices(document)
  draw_bag(document)
  draw_throw_hint(document)
  draw_description(document)
  draw_care(document)
end

local function close_box(document, focus)
  if box ~= nil then
    document:get(box):set_class("hidden", true)
    box = nil
  end
  if box_parent ~= nil then
    document:get(box_parent):set_class("hidden", true)
    box_parent = nil
  end
  document:get("scrim"):set_class("sub-box-open", false)
  for _, name in ipairs(option_names) do
    document:get("opt-" .. name):set_class("active-option", false)
  end
  mark_picked(document)
  if focus ~= nil then
    document:get(focus):focus()
  end
end

local function back_box(document)
  if box_parent ~= nil then
    local child = box
    document:get(child):set_class("hidden", true)
    box = box_parent
    box_parent = nil
    document:get("scrim"):set_class("sub-box-open", false)
    for _, name in ipairs(option_names) do
      document:get("opt-" .. name):set_class("active-option", false)
    end
    document:get(child == "sort-box" and "opt-sort" or "opt-drop"):focus()
  else
    close_box(document, "slot-" .. picked)
  end
end

local function open_box(document, name)
  if name == "options" then
    local filled = picked ~= nil and slot_filled(picked)
    document
      :get("opt-use")
      :set_class("unavailable", not filled or not setting(slot_setting(picked, "usable"), false))
    document
      :get("opt-drop")
      :set_class(
        "unavailable",
        not filled or not setting(slot_setting(picked, "discardable"), false)
      )
  end
  local parent = original_menu() and box == "options" and name ~= "options" and "options" or nil
  if parent == nil then
    close_box(document)
  else
    for _, option in ipairs(option_names) do
      local element = document:get("opt-" .. option)
      element:set_class("active-option", element:has_focus())
    end
  end
  box_parent = parent
  document:get("scrim"):set_class("sub-box-open", parent ~= nil)
  box = name
  document:get(name):set_class("hidden", false)
  mark_picked(document)
  document:get(box_entries[name][1]):focus()
  -- createItemOption: the options grow from the slot's row.
  if name == "options" and parent == nil and picked ~= nil then
    original_box.open(document, "options", original_box.rect(document, "slot-" .. picked))
  end
end

local function show_page(document, name, focus)
  -- The compact menu shows the techniques on the status page.
  if compact_menu() and name == "tech" then
    name = "status"
  end
  local compact_partner = compact_menu() and name == "status" and not in_battle()
  close_box(document)
  moving = nil
  row_offset = 0
  current = name
  -- State class: the compact status page, techniques beside it, is showing (layout pages: compact).
  document:get("scrim"):set_class("compact-partner", compact_partner)
  for _, page in ipairs(pages) do
    local visible = page == name or (compact_partner and page == "tech")
    document:get("page-" .. page):set_class("hidden", not visible)
    document:get("tab-" .. page):set_class("selected", page == name)
  end
  document:get("scrim"):set_class("tech-editing", false)
  document
    :get("scrim")
    :set_class("digimon-screen", (name == "status" or name == "tech") and original_pages())
  document:get("scrim"):set_class("item-screen", name == "items" and original_pages())
  document:get("scrim"):set_class("battle-bag", in_battle())
  document:get("scrim"):set_class("large-bag", number("bag.slot.count") > 10)
  draw(document)
  local default_focus = first_entry[name]
  -- The compact menu has no tab row: the status page starts on its Change button.
  if compact_menu() and default_focus == "tab-status" then
    default_focus = "tech-change"
  end
  document:get(focus or default_focus):focus()
end

-- The compact menu names its pages Partner and Bag; the others keep the tabs' own words. Written
-- as the menu shows and on a change of language.
local function draw_navigation(document)
  local compact = compact_menu()
  document
    :get("tab-status-label")
    :set_text(t(compact and "partner_menu.nav.partner" or "partner_menu.tab.status"))
  document
    :get("tab-items")
    :set_text(t(compact and "partner_menu.nav.bag" or "partner_menu.tab.items"))
end

function open_page(document, name)
  if editing_tech or (in_battle() and name ~= "items") then
    return
  end
  show_page(document, name)
end

function pick_slot(document, index)
  -- inventory.c: selectRegularInventory in a move: moveItem swaps the two slots (the same slot
  -- swaps with itself) and the cursor stays on the destination.
  if moving ~= nil then
    local from = moving
    moving = nil
    if from ~= index then
      ui.send("bag_move", from .. " " .. index)
    end
    draw_bag(document)
    return
  end
  if not slot_filled(index) and not original_menu() then
    return
  end
  picked = index
  document:get("scrim"):set_class("item-column-right", index % 2 == 1)
  for row = 0, 8 do
    document:get("scrim"):set_class("option-row-" .. row, math.floor(index / 2) - row_offset == row)
  end
  open_box(document, "options")
end

function choose_option(document, name)
  if (name == "use" or name == "drop") and not slot_filled(picked) then
    return
  end
  if name == "use" and not setting(slot_setting(picked, "usable"), false) then
    return
  end
  if name == "drop" and not setting(slot_setting(picked, "discardable"), false) then
    return
  end
  local slot = "slot-" .. picked
  if name == "use" and in_battle() then
    -- tickInventoryUI's case 5: the options shrink back into the slot (removeUIBox2), the bag's
    -- boxes close (closeInventoryBoxes2) and only then the item flies (startThrowingItem).
    local thrown = picked
    original_box.close(document, "options", original_box.rect(document, slot), function()
      close_box(document, slot)
      close_menu(document, function()
        ui.send("bag_use", thrown)
      end)
    end)
  elseif name == "use" then
    close_box(document, slot)
    ui.send("bag_use", picked)
  elseif name == "move" then
    moving = picked
    close_box(document, slot)
    draw_bag(document)
  elseif name == "sort" then
    -- createSortOption: Battle, Raise and Basic, the cursor on the first (SORT_SELECTED 0).
    open_box(document, "sort-box")
  elseif name == "drop" then
    -- createDropItemConfirmBox: "Are you sure?" with the cursor on No (DROP_ITEM_SELECTED_OPTION
    -- 1).
    open_box(document, "confirm-box")
    document:get("confirm-no"):focus()
  end
end

-- inventory.c: selectSorting sorts with the order under the cursor (sortItems) and both boxes close
-- (tickInventoryUI, cases 11 to 13); the bag's cursor stays on its slot, whatever lands there.
-- Measured in the original: the cursor on slot 3 stayed on 3 after Battle.
function choose_sort(document, mode)
  local slot = picked or 0
  close_box(document)
  focus_slot(document, slot)
  ui.send("bag_sort", mode)
end

-- inventory.c: selectDropItem: Yes throws the item away (tickInventoryUI, case 7: removeItem with
-- the slot's count) once the boxes have closed; No closes only the question, back to the options.
function confirm_drop(document, yes)
  if not yes then
    back_box(document)
    return
  end
  close_box(document, "slot-" .. picked)
  if yes then
    ui.send("bag_drop", picked)
  end
end

-- The original's boxes (ui/common/original_box.lua): the bag and the partner's page grow from the
-- player and shrink back into it (inventory.c: createInventoryView; game_menu.c: createMenuBox);
-- the bag's description box grows from its first slot once the bag is in place (16 x 16 pixels at
-- 8, 14 of the bag) and closes first, into the slot under the cursor (inventory.c:
-- closeInventoryBoxes).
local function main_box()
  return current == "items" and "bag-grid" or "page-" .. current
end

local function slot_start(document, index)
  local left, top = document:get("bag-grid"):rect()
  if index ~= nil then
    local slot = document:get("slot-" .. index)
    if slot ~= nil and slot:valid() then
      left, top = slot:rect()
      return { left, top, 48, 48 }
    end
  end
  return { left + 24, top + 42, 48, 48 }
end

-- Closing the menu shrinks the page it was on, which keeps the class box-closed until it opens
-- again (original_box.close), and the menu opens on its start page only: a page closed last time,
-- the Tech page say, would stay invisible when the tabs reach it. A menu that opens starts with
-- every page's box open; open_boxes then grows the start page's.
local function reopen_pages(document)
  for _, id in ipairs({ "page-status", "page-tech", "page-care", "bag-grid", "bag-description" }) do
    document:get(id):set_class("box-closed", false)
  end
end

local function open_boxes(document)
  reopen_pages(document)
  if current ~= "items" then
    original_box.open(document, main_box(), original_box.player_rect(document))
    return
  end
  document:get("bag-description"):set_class("box-closed", original_box.enabled())
  original_box.open(document, "bag-grid", original_box.player_rect(document), function()
    original_box.open(document, "bag-description", slot_start(document))
  end)
end

-- Back: out of a box, out of a move, from a page to its tab, from the tabs out of the menu. The
-- field's menu goes back to the pause menu in the original look, the battle's bag to the fight;
-- `after` runs once the menu has gone.
function close_menu(document, after)
  local function leave()
    ui.hide(document_name)
    if
      (original_menu() or compact_menu())
      and not in_battle()
      and ui.setting(context_setting) ~= shortcut_context
    then
      ui.show("pause_menu", true, { entry = opened_on })
    end
    if after ~= nil then
      after()
    end
  end
  if document == nil or not original_box.enabled() then
    leave()
    return
  end
  local function close_main()
    original_box.close(document, main_box(), original_box.player_rect(document), leave)
  end
  if current == "items" then
    local slot = focused_slot(document) or picked or 0
    original_box.close(document, "bag-description", slot_start(document, slot), close_main)
  else
    close_main()
  end
end

local function back(document)
  if editing_tech then
    finish_tech_edit(document)
  elseif box ~= nil then
    back_box(document)
  elseif moving ~= nil then
    local index = moving
    moving = nil
    focus_slot(document, index)
  elseif original_menu() or compact_menu() or in_battle() then
    -- The compact menu has no tab row to go back to.
    close_menu(document)
  elseif not document:get("tab-" .. current):has_focus() then
    document:get("tab-" .. current):focus()
  else
    close_menu(document)
  end
end

-- Up and down go through the entries of an open box only. The original look stops at the ends
-- (inventory.c: tickInventoryOptionSelector, for the options in tickItemOption and the orders in
-- tickSortOption); the modern look goes round.
local function step_box(document, step)
  local entries = box_entries[box]
  local at = 1
  for index, id in ipairs(entries) do
    if document:get(id):has_focus() then
      at = index
    end
  end
  local next_index = original_menu() and math.max(1, math.min(#entries, at + step))
    or ((at - 1 + step) % #entries) + 1
  document:get(entries[next_index]):focus()
end

-- Keeps the menu whole inside the window when the UI scale makes it taller than the window holds
-- (common/screen_fit.lua): the original look's stage of 960 x 720dp, with the bag's boxes beside
-- its panel and the prompts under it, is drawn smaller as one, round the panel and its prompts;
-- the modern look's panel on its own, its boxes being centred dialogs. At the default scale
-- nothing moves.
local function fit_to_window(document)
  local scrim = document:get("scrim")
  local panel = document:get("panel")
  if original_menu() then
    screen_fit.clear(panel)
    local left, top, width, height = panel:rect()
    local right, bottom = left + width, top + height
    local prompts_left, prompts_top, prompts_width, prompts_height = document:get("prompts"):rect()
    -- The battle's bag shows no prompts, whose box keeps its last place while hidden.
    if prompts_width > 0 and prompts_height > 0 and not in_battle() then
      left, top = math.min(left, prompts_left), math.min(top, prompts_top)
      right = math.max(right, prompts_left + prompts_width)
      bottom = math.max(bottom, prompts_top + prompts_height)
    end
    screen_fit.apply_around(document, scrim, left, top, right - left, bottom - top)
  else
    screen_fit.clear(scrim)
    screen_fit.apply(document, panel)
  end
end

-- inventory.c: initializeInventoryUI: the bag opens with no box and no move under way.
-- The happiness label's picture from where the word is in the texture, instead of the original's
-- columns, which cut its last letter and show a stray mark.
local function draw_happiness_label(document)
  document:get("status-happiness-name"):set_class("fixed", true)
end

local TimerLabels = { "status-lifetime-label", "status-evolution-label" }

local function fit_timer_labels(document)
  for _, id in ipairs(TimerLabels) do
    local column = document:get(id)
    fit_text.fit(document:get(id .. "-text"), nil, function()
      local _, _, width = column:rect()
      return width
    end, "50% 50%")
  end
end

function on_show(document)
  draw_navigation(document)
  draw_happiness_label(document)
  panel_enter.start(document)
  fit_timer_labels(document)
  status_condition_bob = nil
  document:get("conditions"):remove_property("top")
  tech_info_focus = nil
  editing_tech = false
  show_tech_help(document, false)
  document:get("tech-info"):set_class("hidden", true)
  document:get("scrim"):set_class("tech-editing", false)
  document:get("tech-picker"):set_class("hidden", true)
  document:get("tech-message"):set_text("")
  box = nil
  box_parent = nil
  document:get("scrim"):set_class("sub-box-open", false)
  moving = nil
  for name, _ in pairs(box_entries) do
    document:get(name):set_class("hidden", true)
  end
  draw_boxes(document)
  draw_tech_help(document)
  draw_prompts(document)
  opened_on = ui.setting("partner_menu.start_page") == "items" and "items" or "partner"
  show_page(document, opened_on == "items" and "items" or "status")
  open_boxes(document)
  fit_to_window(document)
end

-- Tells the game whether to draw the partner's 3D portrait over the status page
-- (partner_menu.portrait).
local function send_portrait(document)
  ui.report("partner_menu.portrait", not document:get("page-status"):has_class("hidden"))
end

function on_hide(document)
  original_box.cancel(document)
  -- None while the menu is away, so it does not show for a frame on the next opening's page.
  ui.report("partner_menu.portrait", false)
end

function on_setting(document, name)
  if name == "poop_care.revision" or name == "poop_care.on" then
    draw_carer(document)
    return
  end
  -- tickDigimonMenu: the square opens the help page from the change view, with playSound(0, 3).
  if name == "partner_menu.extra_presses" then
    if editing_tech and not tech_help_open and original_menu() and not original_box.busy() then
      show_tech_help(document, true)
      ui.cue("confirm")
    end
    return
  end
  if
    name == "partner.revision"
    or name == "status_extras"
    or name == "evolution_timer_info"
    or name == "favorite_food"
    or name == "bag.revision"
    or name == "bag.result"
    or name == "bag.throw_pick"
    or name == "partner.care_result"
    or name == "partner.technique.result"
  then
    draw(document)
    if editing_tech then
      document:get("tech-message"):set_text(text(setting("partner.technique.result", "")))
    end
  end
end

function on_tick(document, seconds)
  send_portrait(document)
  fit_text.tick()
  original_box.tick(document, seconds)
  panel_enter.tick(document)
  fit_to_window(document)
  tech_icon_time = tech_icon_time + seconds
  if current == "status" and original_menu() then
    document:get("scrim"):set_class("status-alternate", math.floor(tech_icon_time * 20) % 10 >= 5)
    local phase = math.floor(tech_icon_time * 20) % 16
    local bob = (phase < 3 or phase >= 13) and 130
      or (phase < 5 or phase >= 11) and 128
      or (phase < 7 or phase >= 9) and 125
      or 121
    if status_condition_bob ~= bob then
      status_condition_bob = bob
      document:get("conditions"):set_property("top", ((bob - 32) * 3) .. "dp")
    end
  elseif status_condition_bob ~= nil then
    -- Off the original's status page (another page, or a skin switched to another layout) the
    -- conditions go back where the style sheet puts them.
    status_condition_bob = nil
    document:get("conditions"):remove_property("top")
  end
  if editing_tech then
    draw_tech_info(document)
    document:get("tech-picker"):set_class("alternate", math.floor(tech_icon_time * 20) % 20 >= 10)
  end
  if current == "items" then
    draw_description(document)
  end
end

function on_device(document)
  draw_prompts(document)
end

function on_language(document)
  tech_info_focus = nil
  draw_navigation(document)
  draw_boxes(document)
  draw_tech_help(document)
  draw(document)
  draw_prompts(document)
  fit_timer_labels(document)
end

function on_action(document, action)
  -- tickUIBox: a box takes no input until it is in place.
  if original_box.busy() then
    return true
  end
  if
    action == "tab_next"
    and current == "status"
    and box == nil
    and not editing_tech
    and carer.state() ~= nil
    and carer.state().kit
  then
    ui.show("care_achievements", true)
    return true
  end
  -- tickDigimonMenu: on the help page only cancel works, back to the change view (MENU_STATE 9).
  if tech_help_open then
    if action == "cancel" then
      show_tech_help(document, false)
    end
    return true
  end
  if action == "cancel" then
    back(document)
    return true
  end
  if action == "menu" then
    if editing_tech then
      finish_tech_edit(document)
      return true
    end
    ui.hide(document_name)
    return true
  end
  if box ~= nil then
    -- tickDropItemConfirmBox: left and right go between Yes and No, without going round.
    if box == "confirm-box" and original_menu() then
      if action == "left" then
        document:get("confirm-yes"):focus()
        return true
      end
      if action == "right" then
        document:get("confirm-no"):focus()
        return true
      end
      if action == "up" or action == "down" then
        return true
      end
    end
    if action == "up" or action == "down" then
      step_box(document, action == "up" and -1 or 1)
      return true
    end
    return action == "left" or action == "right"
  end
  if editing_tech then
    local close = document:get("close")
    if close:has_focus() then
      if action == "confirm" then
        close_or_finish_tech_edit(document)
        return true
      elseif
        (action == "left" or action == "up" or action == "down") and tech_info_focus ~= nil
      then
        document:get("tech-choice-" .. tech_info_focus):focus()
        return true
      end
      return action == "left" or action == "right" or action == "up" or action == "down"
    end
    for index = 0, 55 do
      if document:get("tech-choice-" .. index):has_focus() then
        if action == "confirm" then
          assign_technique(document, index)
          return true
        end
        local target = index
        if action == "left" and index % 8 > 0 then
          target = index - 1
        elseif action == "right" and index % 8 < 7 then
          target = index + 1
        elseif action == "up" and index >= 8 then
          target = index - 8
        elseif action == "down" and index < 48 then
          target = index + 8
        end
        if action == "right" and index % 8 == 7 then
          close:focus()
          return true
        end
        if action == "down" and index >= 48 then
          close:focus()
          return true
        end
        if target ~= index then
          document:get("tech-choice-" .. target):focus()
        end
        if action == "left" or action == "right" or action == "up" or action == "down" then
          return true
        end
      end
    end
    return false
  end
  if (current == "status" or current == "tech") and original_menu() then
    if action == "right" then
      show_page(document, "tech")
      return true
    end
    if action == "left" then
      show_page(document, "status")
      return true
    end
    if action == "up" or action == "down" then
      return true
    end
  end
  -- The modern look's tabs: left and right on a tab open the page of the next one, as the original
  -- look's status and tech pages do, and the focus stays on the tabs. Right from the last page's
  -- tab goes on to Back, and left from Back opens the last page again.
  if
    (action == "left" or action == "right")
    and not original_menu()
    and not compact_menu()
    and not in_battle()
  then
    local step = action == "left" and -1 or 1
    local at = document:get("close"):has_focus() and #pages + 1 or nil
    for index, page in ipairs(pages) do
      if document:get("tab-" .. page):has_focus() then
        at = index
      end
    end
    local next_page = at ~= nil and pages[at + step] or nil
    if next_page ~= nil then
      show_page(document, next_page, "tab-" .. next_page)
      return true
    end
  end
  if
    current == "items"
    and original_menu()
    and (action == "up" or action == "down" or action == "left" or action == "right")
  then
    -- inventory.c: tickInventoryTop: up and down by a row within the bag, left and right within
    -- the row, without going round; the rows scroll with the cursor.
    for index = 0, slot_count() - 1 do
      if document:get("slot-" .. index):has_focus() then
        local next_index = index
        if action == "up" and index >= 2 then
          next_index = index - 2
        elseif action == "down" and index < shown_slot_count() - 2 then
          next_index = index + 2
        elseif action == "left" and index % 2 == 1 then
          next_index = index - 1
        elseif action == "right" and index % 2 == 0 and index + 1 < shown_slot_count() then
          next_index = index + 1
        end
        focus_slot(document, next_index)
        return true
      end
    end
    return true
  end
  return false
end
