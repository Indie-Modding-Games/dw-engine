-- The rows of the options and minimap pages: what each shows, how it steps and what it sends. The
-- menu never changes a setting itself: it sends a command to the game with ui.send and shows what
-- the game reports back through ui.setting, so the labels always tell the truth.

pause_options = {
  -- The options page's tabs, and the most rows one tab may list (the document's pool of rows).
  tabs = { "game", "graphics", "sound", "interface" },
  slot_count = 56,
}

local ui_scales = { 0.75, 0.9, 1.0, 1.15, 1.3, 1.5, 1.75, 2.0 }

-- The minimap page's rows: the setting each steps through its values, going round, and the value
-- it starts from when the setting holds none of them. Whether the HUD shows the round minimap: on
-- (the default, also for the old auto) or off.
pause_options.minimap_rows = {
  ["minimap-mode"] = { setting = option_ids.Minimap, values = { "on", "off" }, fallback = 1 },
  ["minimap-size"] = {
    setting = option_ids.MinimapSize,
    values = { "small", "medium", "large" },
    fallback = 2,
  },
}

function pause_options.step_minimap(id, step)
  local row = pause_options.minimap_rows[id]
  ui.send(row.setting, lists.step_round(row.values, ui.setting(row.setting), step, row.fallback))
end

-- The minimap row's value as the page names it: the setting's, or the fallback's.
function pause_options.minimap_value(id)
  local row = pause_options.minimap_rows[id]
  local value = ui.setting(row.setting)
  return lists.index_of(row.values, value) and value or row.values[row.fallback]
end

local function on_off(value)
  return t(value and "common.yes" or "common.no")
end

-- Whether the original-look text draws in a bitmap font: the proportional one or the game's own.
local function original_look()
  local font = ui.setting("text_font")
  return font == "original" or font == "classic"
end

-- The nearest UI scale step to a value, so a scale set elsewhere still cycles from the right place.
local function nearest_scale(value)
  local best = 3
  for index, scale in ipairs(ui_scales) do
    if math.abs(scale - value) < math.abs(ui_scales[best] - value) then
      best = index
    end
  end
  return best
end

-- A row whose value is a setting the game flips between true and false.
local function flip(fields, name)
  fields.value = function()
    return ui.setting(name) == true
  end
  fields.text = function()
    return on_off(ui.setting(name))
  end
  fields.change = function(_step)
    ui.send(name, not ui.setting(name))
  end
  return fields
end

-- The refresh rates the screen can be asked for; 0 lets the system choose.
local refresh_rates = { 0, 60, 120 }

-- A row of a percent the game publishes (the touch buttons' size and opacity): it steps by ten and
-- stops at its ends, and shows only where the game says the run has touch buttons.
local function touch_percent(id, setting, label, lowest, highest)
  return {
    id = id,
    tab = "interface",
    setting = setting,
    label = label,
    help = "pause_menu.help." .. id:gsub("-", "_"),
    kind = "list",
    tag = false,
    default = 100,
    shown = function()
      return ui.setting("touch.available") == true
    end,
    value = function()
      return ui.setting(setting) or 100
    end,
    text = function()
      return t(
        "pause_menu.touch_percent",
        { percent = math.floor((ui.setting(setting) or 100) + 0.5) }
      )
    end,
    change = function(step)
      local value = (ui.setting(setting) or 100) + step * 10
      ui.send(setting, math.max(lowest, math.min(highest, value)))
    end,
  }
end

local function graphics_help()
  local text = t("pause_menu.help.graphics_device", { gpu = ui.setting("graphics.gpu") or "" })
  local reason = ui.setting("graphics.auto_reason") or ""
  if reason ~= "" and ui.setting("auto_quality") == true then
    text = text .. " " .. t("pause_menu.graphics_auto." .. reason)
  end
  return text
end

local function ui_addon_text()
  local id = ui.setting("ui_addon") or "default"
  if ui.setting("ui_addon.safe") == true then
    return t("pause_menu.ui_addon.safe")
  end
  if id == "default" then
    return t("pause_menu.ui_addon.default")
  end
  return ui.setting("ui_addon.name." .. id) or id
end

local function change_ui_addon(step)
  local offered = {}
  for id in string.gmatch(ui.setting("ui_addons") or "", "%S+") do
    offered[#offered + 1] = id
  end
  if #offered < 2 or ui.setting("ui_addon.safe") == true then
    return
  end
  ui.send(option_ids.UiAddon, lists.step_round(offered, ui.setting("ui_addon"), step))
end

-- The display rows of the options page: the window, the UI and the language, which the title's
-- options change too. Each has the shape of a game_options entry (ui/common/game_options.lua) and
-- its own value, text and change, as these are not plain settings; tag false: no tag, as the
-- original has nothing like them and they change no game.
pause_options.display_entries = {
  {
    -- Read-only: how the game draws and why (apps/docs/architecture/graphics-diagnosis.md).
    id = "graphics-device",
    tab = "graphics",
    label = "pause_menu.graphics_device",
    help = "pause_menu.help.graphics_device",
    kind = "info",
    tag = false,
    shown = function()
      return (ui.setting("graphics.gpu") or "") ~= ""
    end,
    value = function()
      return ui.setting("graphics.mode")
    end,
    text = function()
      return t("pause_menu.graphics_device." .. (ui.setting("graphics.mode") or "card"))
    end,
    help_text = graphics_help,
    change = function(_step) end,
  },
  {
    id = "display-mode",
    tab = "graphics",
    label = "pause_menu.display_mode",
    help = "pause_menu.help.display_mode",
    kind = "list",
    tag = false,
    value = function()
      return ui.setting("fullscreen") == true
    end,
    text = function()
      return t(
        ui.setting("fullscreen") and "pause_menu.display_mode.fullscreen"
          or "pause_menu.display_mode.window"
      )
    end,
    change = function(_step)
      ui.send(option_ids.Fullscreen, not ui.setting("fullscreen"))
    end,
  },
  flip({
    id = "vsync",
    tab = "graphics",
    setting = option_ids.Vsync,
    label = "pause_menu.vsync",
    help = "pause_menu.help.vsync",
    kind = "toggle",
    tag = false,
    default = true,
  }, option_ids.Vsync),
  {
    id = "ui-skin",
    tab = "interface",
    label = "pause_menu.ui_skin",
    help = "pause_menu.help.ui_skin",
    kind = "list",
    original = "original",
    value = function()
      return ui.setting("ui_skin")
    end,
    text = function()
      return skin_choice.name()
    end,
    change = function(step)
      skin_choice.change(step)
    end,
  },
  -- The refresh rate asked of the screen (Android): 60, 120 or the system's own choice.
  {
    id = "refresh-rate",
    tab = "graphics",
    setting = option_ids.RefreshRate,
    label = "pause_menu.refresh_rate",
    help = "pause_menu.help.refresh_rate",
    kind = "list",
    tag = false,
    default = 0,
    shown = function()
      return ui.setting("refresh_rate.available") == true
    end,
    value = function()
      return ui.setting("refresh_rate") or 0
    end,
    text = function()
      return t("pause_menu.refresh_rate." .. string.format("%d", ui.setting("refresh_rate") or 0))
    end,
    change = function(step)
      ui.send(
        option_ids.RefreshRate,
        lists.step_round(refresh_rates, ui.setting("refresh_rate") or 0, step)
      )
    end,
  },
  touch_percent("touch-scale", option_ids.TouchScale, "pause_menu.touch_scale", 70, 130),
  touch_percent("touch-opacity", option_ids.TouchOpacity, "pause_menu.touch_opacity", 30, 100),
  -- The whole UI (apps/docs/modding/ui-addons.md): the game's own or a UI addon the packs or the
  -- player's addons folder offer (ui_addons). The pick goes on as the menu closes; in safe mode
  -- only the game's own is offered. The row shows only when there is a choice, or in safe mode.
  {
    id = "ui-addon",
    tab = "interface",
    label = "pause_menu.ui_addon",
    help = "pause_menu.help.ui_addon",
    kind = "list",
    tag = false,
    shown = function()
      local offered = ui.setting("ui_addons") or ""
      return ui.setting("ui_addon.safe") == true or string.find(offered, " ") ~= nil
    end,
    value = function()
      return ui.setting("ui_addon")
    end,
    text = ui_addon_text,
    change = change_ui_addon,
  },
  -- The plugins (apps/docs/modding/ui-addons.md): documents over whichever UI is on, all on or all
  -- off. The row shows only when the packs offer one, and not in safe mode.
  flip({
    id = "ui-plugins",
    tab = "interface",
    label = "pause_menu.ui_plugins",
    help = "pause_menu.help.ui_plugins",
    kind = "toggle",
    tag = false,
    shown = function()
      return ui.setting("ui_addon.safe") ~= true and (ui.setting("ui_plugins.count") or 0) > 0
    end,
  }, option_ids.UiPlugins),
  -- The scale stops at its smallest and largest steps, whichever way it moves.
  {
    id = "ui-scale",
    tab = "interface",
    setting = option_ids.UiScale,
    label = "pause_menu.ui_scale",
    help = "pause_menu.help.ui_scale",
    kind = "list",
    tag = false,
    default = 1.0,
    value = function()
      return ui.setting("ui_scale") or 1.0
    end,
    text = function()
      local percent = math.floor((ui.setting("ui_scale") or 1.0) * 100 + 0.5)
      return t("pause_menu.ui_scale.value", { percent = percent })
    end,
    change = function(step)
      local index = nearest_scale(ui.setting("ui_scale") or 1.0)
      ui.send(option_ids.UiScale, ui_scales[math.max(1, math.min(#ui_scales, index + step))])
    end,
  },
  -- The language and the original-looking text, as on the title's options (main_menu).
  {
    id = "language",
    tab = "interface",
    label = "main_menu.language",
    help = "pause_menu.help.language",
    kind = "list",
    tag = false,
    value = function()
      return ui.setting("language")
    end,
    text = function()
      return t("language.name")
    end,
    change = function(step)
      local languages = ui.languages()
      if #languages > 0 then
        ui.send(option_ids.Language, lists.step_round(languages, ui.setting("language"), step))
      end
    end,
  },
  {
    id = "text-font",
    tab = "interface",
    label = "main_menu.text_font",
    help = "pause_menu.help.text_font",
    kind = "toggle",
    original = true,
    value = original_look,
    text = function()
      return t("main_menu.text_font." .. (original_look() and "original" or "modern"))
    end,
    change = function(_step)
      ui.send(option_ids.TextFont, original_look() and "modern" or "original")
    end,
  },
  -- Which bitmap font the original skin writes with: the proportional one or the game's own.
  {
    id = "original-font",
    tab = "interface",
    label = "main_menu.original_font",
    help = "pause_menu.help.original_font",
    kind = "toggle",
    original = true,
    shown = function()
      return ui.layout("font") == "original"
    end,
    value = function()
      return ui.setting("text_font") == "classic"
    end,
    text = function()
      local font = ui.setting("text_font") == "classic" and "classic" or "new"
      return t("main_menu.original_font." .. font)
    end,
    change = function(_step)
      ui.send(option_ids.TextFont, ui.setting("text_font") == "classic" and "original" or "classic")
    end,
  },
}

function pause_options.kind(entry)
  return entry.kind or game_options.kind(entry)
end

function pause_options.value(entry)
  if entry.value ~= nil then
    return entry.value()
  end
  return game_options.value(entry)
end

function pause_options.text(entry)
  if entry.text ~= nil then
    return entry.text()
  end
  return game_options.text(entry)
end

function pause_options.locked(entry)
  return entry.setting ~= nil and options.locked(entry.setting)
end

-- Asks the game for the entry's value step away; clamp for left and right (and the arrows), which
-- stop a number at its ends, while confirming wraps it round (game_options.change).
function pause_options.change(entry, step, clamp)
  if pause_options.locked(entry) then
    return
  end
  if entry.change ~= nil then
    entry.change(step)
  else
    game_options.change(entry, step, clamp)
  end
end

-- The tag of the description panel: "original" while the entry behaves as the original game,
-- "improvement" while it does more (or always, for an option the original has nothing like),
-- nil for the display rows, which change no game.
function pause_options.tag(entry)
  if entry.tag == false then
    return nil
  end
  if pause_options.locked(entry) then
    return "locked"
  end
  if entry.original == nil then
    return "improvement"
  end
  return pause_options.value(entry) == entry.original and "original" or "improvement"
end

local function tab_of(entry)
  return lists.index_of(pause_options.tabs, entry.tab) and entry.tab or "game"
end

local function listed(entry, tab, count)
  local shown = entry.shown == nil or entry.shown()
  return tab_of(entry) == tab and count < pause_options.slot_count and shown
end

-- The rows of a tab: the display rows, then game_options' entries of the tab, in order, the
-- locked ones last.
function pause_options.tab_entries(tab)
  local list = {}
  local locked = {}
  for _, entries in ipairs({ pause_options.display_entries, game_options }) do
    for _, entry in ipairs(entries) do
      if listed(entry, tab, #list + #locked) then
        table.insert(pause_options.locked(entry) and locked or list, entry)
      end
    end
  end
  for _, entry in ipairs(locked) do
    list[#list + 1] = entry
  end
  return list
end

-- Every entry of the page by its id: the display rows and the game's options.
function pause_options.entry_by_id(id)
  for _, entries in ipairs({ pause_options.display_entries, game_options }) do
    for _, entry in ipairs(entries) do
      if entry.id == id then
        return entry
      end
    end
  end
  return nil
end
