-- The status page: the partner's name, profile, lives, bars and conditions.

partner_status = {}

local state = partner_state
local number, setting, text = state.number, state.setting, state.text
local max_conditions = 7
local condition_names =
  { "sleepy", "tired", "hungry", "needs_toilet", "sulking", "injured", "sick" }

local StatusValues = { "status-age", "status-weight" }
local TimerLabels = { "status-lifetime-label", "status-evolution-label" }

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

function partner_status.fit_timer_labels(document)
  for _, id in ipairs(TimerLabels) do
    local column = document:get(id)
    fit_text.fit(document:get(id .. "-text"), nil, function()
      local _, _, width = column:rect()
      return width
    end, "50% 50%")
  end
end

-- The happiness label's picture from where the word is in the texture, instead of the original's
-- columns, which cut its last letter and show a stray mark.
function partner_status.draw_happiness_label(document)
  document:get("status-happiness-name"):set_class("fixed", true)
end

-- The partner's own name when the player gave one, else its species' (PARTNER_ENTITY.name); the
-- species on its own line.
local function draw_name(document)
  local species = text(setting("partner.name", ""))
  local nickname = setting("partner.nickname", "")
  local shown = nickname ~= "" and nickname or species
  local name_box = document:get("status-name")
  local name_text = document:get("status-name-text")
  name_text:set_text(shown)
  -- The box holds 12 letters; a longer name (Machinedramon) widens it.
  local long = ((utf8 and utf8.len(shown)) or #shown) > 12
  name_box:set_class("long", long)
  -- Twelve wide letters (a nickname in capitals) still run past the box in the original's font.
  state.fit_inside(name_box, name_text)
  document:get("scrim"):set_class("long-name", long)
  document:get("status-species"):set_text(species)
end

local function draw_age_and_weight(document)
  local original = state.original_menu()
  document:get("status-age-text"):set_text(
    original and tostring(number("partner.age"))
      or t("partner_menu.age.value", { days = number("partner.age") })
  )
  document:get("status-weight-text"):set_text(
    original and tostring(number("partner.weight"))
      or t("partner_menu.weight.value", { weight = number("partner.weight") })
  )
  fit_status_values(document)
end

local function draw_profile_icons(document)
  for index = 0, 2 do
    local icon = document:get("status-special-" .. index)
    local value = math.floor(setting("partner.profile.special." .. index, -1))
    icon:set_class("hidden", value < 0 or value > 6)
    for special = 0, 6 do
      icon:set_class("profile-special-" .. special, value == special)
    end
  end
  local level = math.floor(setting("partner.profile.level", 0))
  local stage = document:get("status-stage")
  local key = stages.key_of(level)
  stage:set_class("hidden", key == nil)
  stages.mark(stage, key)
  stage:set_text(key and t("pause_menu.chart_level." .. level) or "")
  local kind = number("partner.profile.type")
  document:get("status-type"):set_class("hidden", kind < 1 or kind > 3)
  for value = 1, 3 do
    document:get("status-type"):set_class("profile-type-" .. value, kind == value)
  end
end

-- The original draws one 48-pixel cell of this label per pattern: the words start at the
-- characters 1, 8, 17, 23 and 30 of each language's text (sunup, day, groggy, sleepy, sunset).
local function activity_text(pattern)
  if pattern == 5 then
    return string.sub(state.original_label("status_view_labels", 1), -5)
  end
  if pattern < 0 or pattern >= 5 then
    return ""
  end
  local characters = {}
  local label = state.original_label("status_view_labels", 2)
  for character in label:gmatch("[^\128-\191][\128-\191]*") do
    characters[#characters + 1] = character
  end
  local starts = { 1, 8, 17, 23, 30 }
  if #characters < starts[5] then
    return ""
  end
  local first = starts[pattern + 1]
  local last = pattern < 4 and starts[pattern + 2] - 1 or #characters
  return table.concat(characters, "", first, math.min(last, #characters)):match("^%s*(.-)%s*$")
end

-- The lives' marks and the words of the original's status labels, which name the bars.
local function draw_lives(document)
  local lives = math.max(0, math.min(3, number("partner.lives")))
  for index = 0, 2 do
    document:get("life-fill-" .. index):set_class("hidden", index >= lives)
  end
  local words = {}
  for word in string.gmatch(state.original_label("status_view_labels", 1), "%S+") do
    words[#words + 1] = word
  end
  document:get("status-life-label"):set_text(words[2] or "")
  return words
end

local function draw_conditions(document)
  local count = number("partner.condition.count")
  for index = 0, max_conditions - 1 do
    local condition = document:get("condition-" .. index)
    condition:set_class("hidden", index >= count)
    local key = index < count and setting("partner.condition." .. index .. ".key", "") or nil
    if key ~= nil then
      condition:set_text(text(key))
      for _, name in ipairs(condition_names) do
        condition:set_class("profile-condition-" .. name, key == "partner_menu.condition." .. name)
      end
    end
  end
  document:get("no-condition"):set_class("hidden", count > 0)
end

function partner_status.draw(document)
  draw_name(document)
  document
    :get("status-lives")
    :set_text(t("partner_menu.lives", { lives = number("partner.lives") }))
  draw_age_and_weight(document)
  partner_extras.draw_favorite_food(document)
  partner_extras.draw_favorite_weather(document)
  draw_profile_icons(document)
  local pattern = math.floor(setting("partner.profile.active", -1))
  document:get("status-active"):set_text(activity_text(pattern))
  partner_meters.draw(document, draw_lives(document))
  partner_extras.draw(document)
  partner_extras.draw_carer(document)
  draw_conditions(document)
end

-- The original's status page: its alternate frame and the conditions bobbing (a phase of 16 ticks
-- at 20 a second); off it the conditions go back where the style sheet puts them.
function partner_status.tick(document)
  if state.current == "status" and state.original_menu() then
    local ticks = math.floor(state.tech_icon_time * 20)
    document:get("scrim"):set_class("status-alternate", ticks % 10 >= 5)
    local phase = ticks % 16
    local bob = (phase < 3 or phase >= 13) and 130
      or (phase < 5 or phase >= 11) and 128
      or (phase < 7 or phase >= 9) and 125
      or 121
    if state.status_condition_bob ~= bob then
      state.status_condition_bob = bob
      document:get("conditions"):set_property("top", ((bob - 32) * 3) .. "dp")
    end
  elseif state.status_condition_bob ~= nil then
    state.status_condition_bob = nil
    document:get("conditions"):remove_property("top")
  end
end
