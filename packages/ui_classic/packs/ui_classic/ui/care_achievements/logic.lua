-- The carer's achievements (the carer namespace of the UI API; apps/docs/reference/poop-care.md):
-- the level and its bar over a list of one section at a time (the player's, the partner's of its
-- current life and the ones earlier partners kept) beside the card of the row under the cursor, as
-- the collections screen's cups page; the first section, the carer's, lists the level, the next
-- level's reward and the clean streak the same way (carer_overview.lua). Up and down move, the tab
-- keys change the section, cancel or the menu key closes it. Opened from the pause menu's Carer
-- entry and from the partner page (its "Achievements" key).

local Rows = 8
local Sections = { "carer", "player", "partner", "legacy" }
local TabKeys = {
  carer = "poop_care.screen.carer",
  player = "poop_care.screen.player",
  partner = "poop_care.screen.partner",
  legacy = "poop_care.screen.tab_legacy",
}
local Units = {
  hands_on = "piles",
  sweeper = "piles",
  cleanup_hero = "piles",
  always_clean = "piles",
  clean_city = "times",
  tidy_digimon = "days",
}

local view = { section = "carer", index = 0, top = 0 }

local function legacy_entries()
  local list = {}
  for _, entry in ipairs(carer.legacy()) do
    list[#list + 1] = {
      id = entry.id,
      name_key = entry.name_key,
      description_key = "poop_care.achievement." .. entry.id .. ".desc",
      held = true,
      species_key = entry.species_key,
      life = entry.life,
    }
  end
  return list
end

local function entries(section)
  if section == "legacy" then
    return legacy_entries()
  elseif section == "carer" then
    return carer_overview.entries()
  end
  local list = {}
  for _, entry in ipairs(carer.achievements()) do
    if entry.partner == (section == "partner") then
      list[#list + 1] = entry
    end
  end
  return list
end

local function count_text(entry)
  if entry.count_text ~= nil then
    return entry.count_text
  end
  if entry.life ~= nil then
    return t("poop_care.screen.life", { life = entry.life })
  end
  if entry.goal == nil then
    return ""
  end
  local unit = Units[entry.id] or "piles"
  return t("poop_care.screen.count." .. unit, { progress = entry.progress, goal = entry.goal })
end

local function row_count(entry)
  if entry.row_count ~= nil then
    return entry.row_count
  end
  if entry.life ~= nil then
    return t(entry.species_key)
  end
  return entry.goal ~= nil and string.format("%d/%d", entry.progress, entry.goal) or ""
end

local function set_bar(document, bar, fill, entry, shown)
  shown = shown and entry.goal ~= nil and entry.goal > 0
  document:get(bar):set_class("hidden", not shown)
  if shown then
    local percent = math.floor(100 * entry.progress / entry.goal)
    document:get(fill):set_property("width", string.format("%d%%", percent))
  end
end

local function set_mark(document, ribbon, shadow, held)
  document:get(ribbon):set_class("hidden", not held)
  document:get(shadow):set_class("hidden", held)
end

local function fill_row(document, row, list)
  local at = view.top + row
  local entry = list[at + 1]
  local element = document:get("ach-row-" .. row)
  element:set_class("hidden", entry == nil)
  if entry == nil then
    return
  end
  element:set_class("cursor", at == view.index)
  element:set_class("held", entry.held)
  element:set_class("locked", not (entry.held or entry.info))
  set_mark(document, "ach-ribbon-" .. row, "ach-shadow-" .. row, entry.held)
  document:get("ach-name-" .. row):set_text(entry.name or t(entry.name_key))
  document:get("ach-count-" .. row):set_text(row_count(entry))
  set_bar(document, "ach-bar-" .. row, "ach-fill-" .. row, entry, not entry.held)
end

local function detail(document, entry)
  set_mark(document, "detail-ribbon", "detail-shadow", entry.held)
  document:get("detail-name"):set_text(entry.name or t(entry.name_key))
  local state = document:get("detail-state")
  state:set_text(
    entry.state or t(entry.held and "poop_care.screen.held" or "poop_care.screen.locked")
  )
  state:set_class("locked", not (entry.held or entry.info))
  document:get("detail-desc"):set_text(entry.description or t(entry.description_key))
  local counted = count_text(entry)
  document:get("detail-count"):set_text(counted)
  document:get("detail-count"):set_class("hidden", counted == "")
  set_bar(document, "detail-bar", "detail-fill", entry, true)
  local origin = ""
  if entry.reward ~= nil then
    origin = t("poop_care.screen.reward", { reward = carer_overview.reward_text(entry.reward) })
  elseif entry.life ~= nil then
    origin = t("poop_care.screen.legacy_row", {
      species = t(entry.species_key),
      life = entry.life,
      name = t(entry.name_key),
    })
  end
  document:get("detail-origin"):set_text(origin)
end

local function summary(document)
  local state = carer.state()
  document:get("summary"):set_class("hidden", state == nil)
  if state == nil then
    return
  end
  carer_level.draw(document, state)
  document:get("level-next"):set_text(
    state.next >= 0 and t("poop_care.bar.next", { next = state.next }) or t("poop_care.bar.top")
  )
end

local function earned(document)
  local held, total = 0, 0
  for _, entry in ipairs(carer.achievements()) do
    total = total + 1
    held = held + (entry.held and 1 or 0)
  end
  document:get("count"):set_text(t("poop_care.screen.earned", { held = held, total = total }))
end

local function draw(document)
  summary(document)
  earned(document)
  local list = entries(view.section)
  view.index = math.max(0, math.min(view.index, #list - 1))
  for row = 0, Rows - 1 do
    fill_row(document, row, list)
  end
  document:get("ach-empty"):set_class("hidden", #list > 0)
  document:get("ach-detail"):set_class("hidden", #list == 0)
  if #list > 0 then
    detail(document, list[view.index + 1])
  end
end

local function section_after(step)
  for index, name in ipairs(Sections) do
    if name == view.section then
      return Sections[((index - 1 + step) % #Sections) + 1]
    end
  end
  return Sections[1]
end

local function prompts(document)
  document:get("prompt-up"):set_prompt("move_up", true)
  document:get("prompt-down"):set_prompt("move_down", true)
  document:get("prompt-tab"):set_prompt("tab_next", true)
  document:get("prompt-cancel"):set_prompt("cancel", true)
  document:get("prompt-tab-label"):set_text(t(TabKeys[section_after(1)]))
end

function show_section(document, name)
  view.section = name
  view.index, view.top = 0, 0
  for _, section in ipairs(Sections) do
    document:get("tab-" .. section):set_class("selected", section == name)
    document:get("panel"):set_class("on-" .. section, section == name)
  end
  prompts(document)
  draw(document)
end

function pick_row(document, row)
  if view.top + row < #entries(view.section) then
    view.index = view.top + row
    draw(document)
  end
end

local function move(document, step)
  local at = view.index + step
  if at < 0 or at >= #entries(view.section) then
    return
  end
  view.index = at
  if at < view.top then
    view.top = at
  elseif at >= view.top + Rows then
    view.top = at - Rows + 1
  end
  draw(document)
end

function on_show(document)
  show_section(document, "carer")
end

function on_setting(document, name)
  if name == "poop_care.revision" then
    draw(document)
  end
end

function on_language(document)
  prompts(document)
  draw(document)
end

function on_device(document)
  prompts(document)
end

function on_action(document, action)
  if action == "cancel" or action == "menu" then
    ui.hide(document_name)
  elseif action == "tab_next" or action == "tab_previous" then
    show_section(document, section_after(action == "tab_next" and 1 or -1))
  elseif action == "up" or action == "down" then
    move(document, action == "up" and -1 or 1)
  end
  return true
end
