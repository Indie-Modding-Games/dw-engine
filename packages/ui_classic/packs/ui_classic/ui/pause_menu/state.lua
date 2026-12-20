-- The pause menu's own state across its pages: the page shown, how the menu was opened and the
-- player page's tab. The pages' own state lives in their modules (chart, city, player, tabs).

pause_state = {
  pages = { "main", "minimap", "options", "player" },
  first_entry = {
    main = "continue",
    minimap = "minimap-mode",
    options = "row-1",
    player = "player-city",
  },
  -- The entry of the main page that opened each page, focused again when going back.
  opener = { minimap = "open-minimap", options = "open-options", player = "open-player" },
  current = "main",
  -- The document shown last, for the buttons' event attributes that only name the page and for the
  -- functions tests and tools call by name (ui callScript), which pass texts only.
  shown_document = nil,
  -- Whether the quick options (Esc / F10 on keys, Select on a pad) opened the menu on its options
  -- page, which then goes back straight to the game.
  options_direct = false,
  -- Whether the menu shows over the title screen, with no game (pause_menu.at_title, which the
  -- title sets with pause_menu.start_page when its Options entry opens the options page,
  -- title_options.hpp): only the options page, without the game's save and back-to-title actions;
  -- quit closes the game at once and Back goes back to the title's menu.
  at_title = false,
  parents = {},
  icon_time = 0,
  icon_flash = false,
  player_tools_open = false,
  player_tab = "player",
  -- The main page's entry the original layout focuses as the menu shows: the one the partner menu
  -- was opened from, which that menu names as it shows this one again (ui.show's args.entry). It
  -- stays until the partner menu names another, as the original's cursor does.
  return_entries = { items = "open-items", partner = "open-partner" },
  return_entry = nil,
}

-- The skin's layout of this menu (skin.yaml layout: pause_menu: menu): "original" lays it out as
-- the original game's (the icon grid, the menu box, the date header, the 3D-portrait player page
-- whose tools open with Tab), anything else as the modern look's.
function pause_state.original_menu()
  return ui.layout("menu") == "original"
end

-- The player page's tabs in the original layout (skin.yaml layout: pause_menu: tabs): "minimal"
-- offers the profile, the chart, the cards and the city, walked with the tab keys too; anything
-- else all. The Medals tab stays out: the profile itself carries the trophy shelf (medals:
-- profile). Both end with the Perks tab when the ruleset has perks.
function pause_state.player_tabs()
  local tabs = { "player", "chart", "medals", "card", "city" }
  if ui.layout("tabs") == "minimal" then
    tabs = { "player", "chart", "card", "city" }
  end
  -- tickPlayerMenu: the four pages are always there, in this order; dwe adds the City tab, and the
  -- Perks tab when the ruleset has perks.
  if pause_perks.on() then
    tabs[#tabs + 1] = "perks"
  end
  return tabs
end

function pause_state.can_sleep()
  return ui.setting("pause_menu.sleep_enabled") == true
end

-- A care-free partner takes no praise or scold; any other does.
function pause_state.can_praise()
  return ui.setting("pause_menu.praise_enabled") ~= false
end

-- main/fish.c: getFishingAvailability; 0 off a fishing map, 1 without a rod or bait, 2 ready.
function pause_state.fishing()
  return math.floor(ui.setting("pause_menu.fishing") or 0)
end
