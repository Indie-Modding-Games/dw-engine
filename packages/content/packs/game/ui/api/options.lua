-- The UI API's options (apps/docs/modding/ui-api.md, namespace options): the game's own options,
-- one descriptor each, their values as the game publishes them and the command that asks the game
-- to change one. The options page of the default UI lists them in this order (ui/common/
-- game_options.lua); a new option only needs its entry in ui/api/option_list/ and the game handling
-- its setting.
--
-- Each descriptor:
--   name     the option's name: the setting the game publishes and the command that changes it
--   label    the text key of the option's name
--   default  the value when the game has not published one yet, and what «Reset» asks for
--   values   (choices only) the values the option takes; without it the option is on or off
--   texts    (choices only) the prefix of each value's text key: texts .. "." .. value
--   range    (numbers only) { lowest, highest }: the whole numbers it takes
--   tab      the options page's tab: game, graphics, sound or interface
--   help     the text key of the one or two lines that tell what the option does
--   help_prompt  (optional) the action whose control {key} in that help names
--   original the value that behaves as the original game; without it the option has no
--            counterpart in the original and is always an improvement
--   developer  (optional) true for an option the options page does not list: it is on for everyone
--            and changes in the hidden developer menu
--   styles   (the style group only) { classic = value, retail = value }: what each style gives it.
--   applies  (optional) whether the look in use can show it: an option that changes nothing there
--            counts as not available.
--
-- Every function returns fresh tables; changing them changes nothing in the game.

options = {}

-- The descriptors, one file per tab of the options page under ui/api/option_list/: the engine runs
-- the API's files in the order of their names, so those run first and leave their lists here.
local descriptors = {}
for _, tab in ipairs({ "game", "graphics", "sound", "interface" }) do
  for _, option in ipairs(option_list[tab]) do
    descriptors[#descriptors + 1] = option
  end
end
option_list = nil

local function copy(list)
  if list == nil then
    return nil
  end
  local copied = {}
  for index, value in ipairs(list) do
    copied[index] = value
  end
  return copied
end

local function descriptor(name)
  for _, option in ipairs(descriptors) do
    if option.name == name then
      return option
    end
  end
  return nil
end

-- How an option takes its value: "toggle" (on or off), "list" (one of values) or "range" (a whole
-- number).
local function kind_of(option)
  if option.range ~= nil then
    return "range"
  end
  return option.values ~= nil and "list" or "toggle"
end

-- An option as options.list() gives it.
local function listed(option)
  return {
    name = option.name,
    kind = kind_of(option),
    label_key = option.label,
    help_key = option.help,
    help_prompt = option.help_prompt,
    tab = option.tab,
    default = option.default,
    original = option.original,
    values = copy(option.values),
    texts = option.texts,
    min = option.range and option.range[1] or nil,
    max = option.range and option.range[2] or nil,
    classic = option.styles and option.styles.classic,
    retail = option.styles and option.styles.retail,
  }
end

-- The options page's options, in its order, or with "developer" the hidden developer menu's: {name,
-- kind, label_key, help_key, help_prompt, tab, default, original, values, texts, min, max, classic,
-- retail}. Every other function takes both.
function options.list(menu)
  local list = {}
  for _, option in ipairs(descriptors) do
    if (option.developer == true) == (menu == "developer") then
      list[#list + 1] = listed(option)
    end
  end
  return list
end

-- The value an option (its name, or one of options.list()) takes for a published value, by its
-- rules (its min and max, its values or on and off, as options.list() gives them): a number rounded
-- and kept inside min and max, one of its values, or true or false; its default for any other
-- value. nil for a name the game does not have.
function options.value_of(option, value)
  if type(option) == "string" then
    local named = descriptor(option)
    if named == nil then
      return nil
    end
    option = listed(named)
  end
  if option.min ~= nil then
    if type(value) ~= "number" then
      return option.default
    end
    return math.max(option.min, math.min(option.max, math.floor(value + 0.5)))
  end
  if option.values ~= nil then
    for _, known in ipairs(option.values) do
      if known == value then
        return value
      end
    end
    return option.default
  end
  if type(value) ~= "boolean" then
    return option.default == true
  end
  return value
end

-- The option's value now: what the game published, or its default. nil for an option the game does
-- not have.
function options.get(name)
  local option = descriptor(name)
  if option == nil then
    return nil
  end
  return options.value_of(listed(option), ui.setting(option.name))
end

function options.variant()
  local key = ui.setting("options.variant")
  if type(key) ~= "string" or key == "" then
    return nil
  end
  return key
end

-- Whether the option changes something now: its content is installed and the look in use shows it.
-- Its row stays away while it does not.
function options.available(name)
  local option = descriptor(name)
  if option ~= nil and option.applies ~= nil and not option.applies() then
    return false
  end
  return ui.setting("options.available." .. tostring(name)) ~= false
end

function options.locked(name)
  return ui.setting("options.locked." .. tostring(name)) == true
end

-- Whether a guest in the co-op host's world has the option fixed at the host's value.
function options.follows_host(name)
  return options.locked(name) and ui.setting("options.host." .. tostring(name)) == true
end

-- Asks the game to give an option a value. Returns true when the request is queued, or false and
-- why; the game answers with options.changed.
function options.set(name, value)
  local option = descriptor(name)
  if option == nil then
    return false, "no option " .. tostring(name)
  end
  if options.locked(name) then
    return false, name .. " is fixed in this game"
  end
  local kind = kind_of(option)
  if kind == "range" then
    if
      type(value) ~= "number"
      or value ~= math.floor(value)
      or value < option.range[1]
      or value > option.range[2]
    then
      return false,
        string.format(
          "%s takes a whole number from %d to %d",
          name,
          option.range[1],
          option.range[2]
        )
    end
  elseif kind == "list" then
    local known = false
    for _, candidate in ipairs(option.values) do
      known = known or candidate == value
    end
    if not known then
      return false, name .. " takes one of its values"
    end
  elseif type(value) ~= "boolean" then
    return false, name .. " takes true or false"
  end
  ui.send(option.name, value)
  return true
end

-- options.changed: an option changed (name and value): the game's options and the ones the
-- options page draws itself (display, language, look).
local page_options =
  { "fullscreen", "language", "minimap_size", "text_font", "ui_scale", "ui_skin", "vsync" }
for _, option in ipairs(descriptors) do
  event_source(option.name, "options.changed")
end
for _, name in ipairs(page_options) do
  event_source(name, "options.changed")
end

-- The options a style changes now: those with both sides, their content installed and free in this
-- game.
local function in_style(option)
  return option.styles ~= nil and options.available(option.name) and not options.locked(option.name)
end

-- The style the options add up to: "classic" or "retail" when every one of the group is on that
-- side, "custom" otherwise.
function options.style()
  for _, style in ipairs({ "classic", "retail" }) do
    local whole = true
    for _, option in ipairs(descriptors) do
      whole = whole and (not in_style(option) or options.get(option.name) == option.styles[style])
    end
    if whole then
      return style
    end
  end
  return "custom"
end

-- Asks the game to put every option of the group on a style's side. Returns true, or false and why.
function options.set_style(style)
  if style ~= "classic" and style ~= "retail" then
    return false, "no style " .. tostring(style)
  end
  for _, option in ipairs(descriptors) do
    if in_style(option) and options.get(option.name) ~= option.styles[style] then
      options.set(option.name, option.styles[style])
    end
  end
  return true
end
