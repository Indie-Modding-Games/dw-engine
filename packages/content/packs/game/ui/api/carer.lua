-- The UI API's carer (apps/docs/modding/ui-api.md, namespace carer): the poop cleanup and the carer
-- score as the game publishes them (apps/docs/reference/poop-care.md). The game decides every rule;
-- these only read. Every function returns a fresh table; changing it changes nothing in the game.

carer = {}

local function whole(name)
  local value = ui.setting(name)
  if type(value) ~= "number" then
    return 0
  end
  return math.floor(value)
end

local function number(name)
  local value = ui.setting(name)
  if type(value) ~= "number" then
    return -1
  end
  return value
end

local function counter(name)
  local value = ui.setting(name)
  if type(value) ~= "number" or value < 0 then
    return nil
  end
  return math.floor(value)
end

local function key(name)
  local value = ui.setting(name)
  if type(value) ~= "string" then
    return ""
  end
  return value
end

-- The score, the level and the bag, or nil while the poop cleanup is off.
function carer.state()
  if ui.setting("poop_care.on") ~= true then
    return nil
  end
  return {
    kit = ui.setting("poop_care.kit") == true,
    prompt = key("poop_care.prompt"),
    prompt_x = number("poop_care.prompt_x"),
    prompt_y = number("poop_care.prompt_y"),
    bag = whole("poop_care.bag"),
    capacity = whole("poop_care.capacity"),
    score = whole("poop_care.score"),
    level = whole("poop_care.level_index"),
    level_key = key("poop_care.level"),
    level_from = whole("poop_care.level_from"),
    next = whole("poop_care.level_next"),
    progress = whole("poop_care.progress"),
    title = ui.setting("poop_care.title") == true,
    popup = whole("poop_care.popup"),
    popup_revision = whole("poop_care.popup_revision"),
  }
end

-- The notice shown now (a level, a prize, an achievement, a praise...), or nil.
function carer.notice()
  if ui.setting("poop_care.on") ~= true or ui.setting("poop_care.toast.shown") ~= true then
    return nil
  end
  return {
    key = key("poop_care.toast.key"),
    name_key = key("poop_care.toast.name"),
    thing_key = key("poop_care.toast.thing"),
    number = whole("poop_care.toast.number"),
  }
end

-- The achievements in order: id, name_key, description_key, held, partner (the partner's own, of
-- its current life), and progress and goal for the ones that count something (nil otherwise).
function carer.achievements()
  local list = {}
  for index = 0, whole("poop_care.achievement.count") - 1 do
    local base = "poop_care.achievement." .. index .. "."
    local id = key(base .. "id")
    list[#list + 1] = {
      id = id,
      name_key = "poop_care.achievement." .. id .. ".name",
      description_key = "poop_care.achievement." .. id .. ".desc",
      held = ui.setting(base .. "held") == true,
      partner = ui.setting(base .. "partner") == true,
      progress = counter(base .. "progress"),
      goal = counter(base .. "goal"),
    }
  end
  return list
end

-- The achievements earlier partners kept: species_key, life and the achievement's id and name_key.
function carer.legacy()
  local list = {}
  for index = 0, whole("poop_care.legacy.count") - 1 do
    local base = "poop_care.legacy." .. index .. "."
    local id = key(base .. "id")
    list[#list + 1] = {
      species_key = key(base .. "species"),
      life = whole(base .. "life"),
      id = id,
      name_key = "poop_care.achievement." .. id .. ".name",
    }
  end
  return list
end

-- carer.changed: the score, the bag or the achievements changed; carer.notice: a new notice.
event_source("poop_care.revision", "carer.changed")
event_source("poop_care.toast.revision", "carer.notice")
