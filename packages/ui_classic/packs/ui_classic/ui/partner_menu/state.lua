-- The partner menu's state, which its files share, and the settings they read. The game publishes
-- the partner's status and the bag as settings (packages/screens: partner_status_view.hpp,
-- bag_view.hpp) and bumps partner.revision and bag.revision once per change.

partner_state = {
  max_slots = 30,
  -- The page shown: status, tech, items or care.
  current = "status",
  editing_tech = false,
  -- The change view's help page is open (game_menu.c: renderDigimonMovesView, MENU_STATE 8).
  tech_help_open = false,
  tech_icon_time = 0,
  tech_info_focus = nil,
  -- The grid's page shown: 0 the original's, the next ones the techniques packs add.
  tech_page = 0,
  tech_info_revision = nil,
  status_condition_bob = nil,
  -- The open box over the bag (options, sort-box, confirm-box) and its entries, or nil.
  box = nil,
  box_parent = nil,
  -- The slot the options are for, and the slot being moved (move picks its destination next).
  picked = nil,
  moving = nil,
  row_offset = 0,
  -- The pause menu's entry this menu was opened for, "items" or "partner": the pause menu focuses
  -- it again when Cancel goes back there (close_menu).
  opened_on = "partner",
}

local state = partner_state
local context_setting = "partner_menu.context"

function state.original_label(block, slot)
  return t(string.format("main.%s.%04d", block, slot))
end

function state.setting(name, fallback)
  local value = ui.setting(name)
  if value == nil then
    return fallback
  end
  return value
end

function state.number(name)
  return math.floor(state.setting(name, 0))
end

function state.text(key, arguments)
  if key == nil or key == "" then
    return ""
  end
  return t(key, arguments)
end

function state.percent(value, minimum, maximum)
  if maximum <= minimum then
    return 0
  end
  return math.max(0, math.min(100, (value - minimum) * 100 / (maximum - minimum)))
end

function state.context()
  return ui.setting(context_setting)
end

-- The battle opens this same bag over the fight (battle_tick.c: tamerTickBattle calls
-- addInventoryUI): only its items page, which closes back into the battle, and its Use throws the
-- item to the partner once the boxes have closed (inventory.c: tickInventoryUI,
-- startThrowingItem). What a battle can use is the game's (the slots' usable and discardable).
function state.in_battle()
  return state.context() == "battle"
end

-- The skin's layout of this menu (skin.yaml layout: partner_menu: menu): "original" lays it out as
-- the original game's (its status and tech pages, its item screen, Cancel closing it back to the
-- pause menu), anything else as the modern look's tabs.
function state.original_menu()
  return ui.layout("menu") == "original"
end

-- The skin's look of the status, tech and item pages (skin.yaml layout: partner_menu: pages):
-- "original" draws them as the original game's full screens (the page classes on #scrim).
function state.original_pages()
  return ui.layout("pages") == "original"
end

-- skin.yaml layout: partner_menu: pages: "compact" is one page for the partner, its status with
-- its techniques, no tab row, and Cancel closing the menu back to the pause menu.
function state.compact_menu()
  return ui.layout("pages") == "compact"
end

-- Whether the page shows its extras (the status_extras option, on unless turned off).
function state.extras_shown()
  return options.get("status_extras")
end

-- A long name in a box is squeezed into the box's inside, the room its border and padding leave on
-- each side of the text (common/fit_text.lua).
function state.fit_inside(name_box, name_text)
  fit_text.fit(name_text, nil, function()
    local box_left, _, box_width = name_box:rect()
    local text_left = name_text:rect()
    return box_width - 2 * (text_left - box_left)
  end)
end
