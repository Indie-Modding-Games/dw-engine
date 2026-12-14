-- The cups page: every cup of data/tournaments, the base ones and the ones packs add, eight rows at
-- a time. A star marks a cup won; today and tomorrow mark when it is held. The card beside the
-- list shows the cup's rules: banner, who may enter, the curling match, and whether the partner
-- may enter now. Left and right change the filter; the game lists the cups again for it.

collection_cups = { index = 0, top = 0, counter = false, seen_notice = 0 }

local Rows = 8
local Filters = { "all", "today", "not_won", "added", "curling" }

local function setting(at, field)
  return ui.setting(string.format("collections.cup.%d.%s", at, field))
end

local function count()
  return math.floor(ui.setting("collections.cups.count") or 0)
end

local function day_of(at)
  if setting(at, "today") then
    return t("collections.today")
  end
  return setting(at, "tomorrow") and t("collections.tomorrow") or ""
end

local function fill_row(document, row, at)
  local element = document:get("cup-row-" .. row)
  element:set_class("hidden", at >= count())
  if at >= count() then
    return
  end
  element:set_class("cursor", at == collection_cups.index)
  element:set_class("added", setting(at, "added") == true)
  document:get("cup-star-" .. row):set_text(setting(at, "won") and "*" or "")
  document:get("cup-name-" .. row):set_text(t(setting(at, "name") or ""))
  document:get("cup-grade-" .. row):set_text(setting(at, "grade") or "")
  document:get("cup-day-" .. row):set_text(day_of(at))
end

-- The names the data uses, in the words other screens already show for them.
local Stages = { in_training = 2, rookie = 3, champion = 4, ultimate = 5, mega = 6 }
local Specialties = { fire = 0, battle = 1, air = 2, earth = 3, ice = 4, mech = 5, filth = 6 }

local function word(field, name)
  if field == "stages" and Stages[name] then
    return t("pause_menu.chart_level." .. Stages[name])
  elseif field == "specialties" and Specialties[name] then
    return t("partner_menu.tech.category." .. Specialties[name])
  end
  return t("collections.attribute." .. name)
end

local function names(field, text)
  local shown = {}
  for _, name in ipairs(lists.split(text or "", ",")) do
    shown[#shown + 1] = word(field, name)
  end
  return table.concat(shown, ", ")
end

local function entry_rules(at)
  local rules = {}
  if not setting(at, "entry") then
    return { t(setting(at, "added") and "collections.entry_open" or "collections.entry_counter") }
  end
  for _, field in ipairs({ "stages", "attributes", "specialties" }) do
    local text = names(field, setting(at, field))
    if text ~= "" then
      rules[#rules + 1] = t("collections.rule." .. field) .. " " .. text
    end
  end
  local species = math.floor(setting(at, "species") or 0)
  if species > 0 then
    rules[#rules + 1] = t("collections.rule.species", { count = species })
  end
  if #rules == 0 then
    rules[1] = t("collections.entry_open")
  end
  return rules
end

local function rules_of(at)
  local rules = entry_rules(at)
  if setting(at, "curling") then
    local name = setting(at, "mode")
    local mode = t("collections.mode." .. ((name == nil or name == "") and "singles" or name))
    local teams = math.floor(setting(at, "teams") or 2)
    rules[#rules + 1] = t("collections.rule.curling", { mode = mode, teams = teams })
  end
  return rules
end

local function detail(document)
  local at = collection_cups.index
  local banner = setting(at, "banner") or ""
  local image = document:get("cup-banner")
  image:set_class("hidden", banner == "")
  if banner ~= "" then
    image:set_attribute("src", banner)
  end
  document:get("cup-title"):set_text(t(setting(at, "name") or ""))
  local held = document:get("cup-held")
  held:set_text(t(setting(at, "won") and "collections.won" or "collections.not_won"))
  held:set_class("locked", not setting(at, "won"))
  local rules = rules_of(at)
  for line = 0, 3 do
    document:get("cup-rule-" .. line):set_text(rules[line + 1] or "")
  end
  local admits = document:get("cup-admits")
  admits:set_class("hidden", not setting(at, "entry") and not setting(at, "added"))
  admits:set_text(t(setting(at, "admits") and "collections.admits" or "collections.not_admits"))
  admits:set_class("locked", not setting(at, "admits"))
  local notice = document:get("cup-notice")
  local count_now = ui.setting("collections.notice_count") or 0
  local text = ui.setting("collections.notice") or ""
  notice:set_class("hidden", text == "" or count_now == collection_cups.seen_notice)
  notice:set_text(text ~= "" and t(text) or "")
  local added = setting(at, "added")
  document:get("cup-origin"):set_text(t(added and "collections.added" or "collections.classic"))
end

function collection_cups.refresh(document)
  local total = count()
  collection_cups.index = math.max(0, math.min(collection_cups.index, total - 1))
  for row = 0, Rows - 1 do
    fill_row(document, row, collection_cups.top + row)
  end
  local filter = ui.setting("collections.cups.filter") or Filters[1]
  document:get("filter-name"):set_text(t("collections.filter." .. filter))
  document:get("cup-empty"):set_class("hidden", total > 0)
  document:get("cup-detail"):set_class("hidden", total == 0)
  if total > 0 then
    detail(document)
  end
  local won = 0
  for at = 0, total - 1 do
    won = won + (setting(at, "won") and 1 or 0)
  end
  document:get("count"):set_text(string.format("%d / %d", won, total))
end

function collection_cups.pick(document, row)
  if collection_cups.top + row < count() then
    collection_cups.index = collection_cups.top + row
    collection_cups.refresh(document)
  end
end

local function step_filter(step)
  local next_filter = lists.step_round(Filters, ui.setting("collections.cups.filter"), step)
  collection_cups.index = 0
  collection_cups.top = 0
  ui.report("collections.cup_filter", next_filter)
end

-- The counter takes the cup or leaves its line; moving on hides the line.
function collection_cups.enter()
  local id = setting(collection_cups.index, "id")
  if id ~= nil and id ~= "" then
    ui.send(commands.CollectionsEnterCup, id)
  end
end

function collection_cups.move(document, action)
  collection_cups.seen_notice = ui.setting("collections.notice_count") or 0
  if action == "left" or action == "right" then
    step_filter(action == "left" and -1 or 1)
    return
  end
  local at = collection_cups.index + (action == "up" and -1 or 1)
  if at < 0 or at >= count() then
    return
  end
  collection_cups.index = at
  if at < collection_cups.top then
    collection_cups.top = at
  elseif at >= collection_cups.top + Rows then
    collection_cups.top = at - Rows + 1
  end
  collection_cups.refresh(document)
end

function collection_cups.handles(action)
  return action == "up" or action == "down" or action == "left" or action == "right"
end
