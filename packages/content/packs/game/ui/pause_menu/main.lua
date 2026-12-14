-- The pause menu: main, player, minimap and options. The menu never changes a setting itself: it
-- sends a command to the game with ui.send and shows what the game reports back through ui.setting,
-- so the labels always tell the truth. Every text the player sees comes from the texts in the
-- player's language: t(key) here, text-key in the document.
--
-- Loaded last: the entry points the markup, the engine and the tests call by name, over the modules
-- of the scripts before it (state.lua, options.lua, tabs.lua, clock.lua, chart/, player.lua,
-- city.lua, perks.lua, actions.lua).

local state = pause_state
local tabs = pause_tabs
local chart = pause_chart_page
local detail = pause_chart_detail
local requirements = pause_chart_requirements
local player_page = pause_player
local city = pause_city
local directions = { up = true, down = true, left = true, right = true }

-- The field menu's entries, whose words are squeezed into the room between their neighbours. A word
-- wider than its box runs on from the box's left edge, so it is squeezed from there and fills it.
local field_entries =
  { "open-items", "open-partner", "open-player", "praise", "scold", "sleep", "fish" }

local function refresh(document)
  player_page.refresh_medals(document)
  player_page.draw_tab_labels(document)
  player_page.refresh_cards(document)
  chart.refresh(document)
  city.refresh(document)
  pause_perks.refresh(document)
  pause_clock.draw(document)
  local original = state.original_menu()
  document:get("panel"):set_class("use-menu-art", (ui.setting("language") or "en") == "en")
  for _, id in ipairs(field_entries) do
    fit_text.fit(document:get(id .. "-label"), { document:get(id .. "-text") })
  end
  document:get("sleep"):set_class("unavailable", not state.can_sleep())
  document:get("praise"):set_class("unavailable", not state.can_praise())
  document:get("scold"):set_class("unavailable", not state.can_praise())
  document:get("panel"):set_class("has-fishing", original and state.fishing() ~= 0)
  document:get("sleep"):set_class("hidden", false)
  document:get("fish"):set_class("hidden", state.fishing() == 0)
  document:get("fish"):set_class("unavailable", state.fishing() ~= 2)
  local mode = pause_options.minimap_value("minimap-mode")
  document:get("minimap-mode-value"):set_text(t("pause_menu.minimap_mode." .. mode))
  local size = pause_options.minimap_value("minimap-size")
  document:get("minimap-size-value"):set_text(t("pause_menu.minimap_size." .. size))
  tabs.refresh_rows(document)
  player_page.refresh_profile(document)
  pause_vitals.draw(document)
end

local function refresh_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
  -- The player page's prompts name the key of the device in use (a PC game: the keyboard's keys
  -- first, a pad's buttons when a pad plays), not the disc's fixed pad glyphs.
  for _, page in ipairs({ "chart", "medals", "cards", "city" }) do
    document:get(page .. "-confirm-key"):set_prompt("confirm")
    document:get(page .. "-cancel-key"):set_prompt("cancel")
  end
  document:get("medals-collections-key"):set_prompt("tab_next")
  fit_text.fit(document:get("chart-prompts"), nil, chart.prompts_room(document), "100% 50%")
  tabs.refresh_hints(document)
end

local function mark_page(document, name, tools)
  local panel = document:get("panel")
  player_page.mark_panel(document, name == "player" and state.player_tab)
  state.player_tools_open = tools == true
  panel:set_class("player-tools-open", state.player_tools_open)
  panel:set_class("on-player", name == "player" and state.original_menu())
  document
    :get("title")
    :set_text(
      t(state.player_tools_open and "pause_menu.title.tools" or "pause_menu.title." .. name)
    )
  -- The original's menu box heads its icons with the date (game_menu.c: renderGameMenu); a skin
  -- shows it on the main page through the panel's class "on-main".
  panel:set_class("on-main", name == "main")
  -- The settings pages: a skin may give their label-and-value rows a wider box.
  panel:set_class("on-settings", name == "options" or name == "minimap")
  panel:set_class("on-options", name == "options")
end

local function first_focus(name)
  local original = state.original_menu()
  if name == "main" and original then
    return state.fishing() ~= 0 and "fish" or "open-items"
  end
  if name == "player" and original then
    return state.player_tools_open and "player-minimap" or "player-tab-" .. state.player_tab
  end
  return name == "options" and tabs.first_row() or state.first_entry[name]
end

local function show_page(document, name, focus, tools)
  if name == "options" and state.current ~= "options" then
    tabs.open(document)
  end
  for _, page in ipairs(state.pages) do
    document:get("page-" .. page):set_class("hidden", page ~= name)
  end
  if name == "player" and state.current == "main" then
    player_page.enter(document)
  end
  state.current = name
  mark_page(document, name, tools)
  document:get(focus or first_focus(name)):focus()
end

-- The player page's tools (the original look's Tab), opened or put away.
local function set_tools(document, open)
  state.player_tools_open = open
  document:get("panel"):set_class("player-tools-open", open)
  document:get("title"):set_text(t(open and "pause_menu.title.tools" or "pause_menu.title.player"))
  document:get(open and "player-minimap" or "player-tab-" .. state.player_tab):focus()
end

function open_page(document, name)
  state.parents[name] = state.current
  show_page(document, name)
end

-- The original's boxes (ui/common/original_box.lua): the menu box grows from the player and shrinks
-- back into it (game_menu.c: createMenuBox, closeUIBoxIfOpen); going to a page closes it first and
-- opens the page's box from the player then, ten frames in all (measured: the outline's frames
-- 4..0, then 0..4).
local function close_menu_box(document, done)
  original_box.close(document, "panel", original_box.player_rect(document), done)
end

local function open_menu_box(document)
  local from = original_box.player_rect(document)
  if state.at_title then
    -- No player over the title: the box grows from the middle of the screen.
    local _, _, width, height = document:rect()
    from = { width / 2 - 15, height / 2 - 15, 30, 30 }
  end
  original_box.open(document, "panel", from)
end

-- Closes the menu at once; over the title, the title's menu comes back (TitleScreen).
local function leave()
  ui.hide(document_name)
  if state.at_title then
    ui.send(commands.TitleOptionsBack)
  end
end

function open_player(document)
  if state.current ~= "main" or not original_box.enabled() then
    open_page(document, "player")
    return
  end
  close_menu_box(document, function()
    open_page(document, "player")
    open_menu_box(document)
  end)
end

-- game_menu.c: tickGameMenu's cancel calls closeTriangleMenu (the menu box shrinks into the player)
-- and gives the field and the game time back (tamerSetState(0), startGameTime); the game does the
-- latter when the document hides.
local function close_menu(document)
  close_menu_box(document, function()
    ui.hide(document_name)
  end)
end

-- The modern look's City entry on the player page: the view takes the page until Back.
function open_city(document)
  player_page.show_tab(document, "city")
  document:get("title"):set_text(t("pause_menu.player_tab_city"))
  city.pick(document, city.index)
end

-- The modern look's Perks entry: the same, a view with no cursor.
function open_perks(document)
  player_page.show_tab(document, "perks")
  document:get("title"):set_text(t("pause_menu.player_tab_perks"))
end

local function close_view(document, tab)
  player_page.show_tab(document, "player")
  document:get("title"):set_text(t("pause_menu.title.player"))
  document:get("player-" .. tab):focus()
end

function back(document)
  local current = state.current
  local tab = state.player_tab
  if current == "player" and (tab == "city" or tab == "perks") and not state.original_menu() then
    close_view(document, tab)
    return
  end
  if current == "player" and state.player_tools_open then
    set_tools(document, false)
    return
  end
  if current == "options" and state.options_direct then
    leave()
  elseif current == "main" then
    close_menu(document)
  elseif current == "player" and original_box.enabled() then
    close_menu_box(document, function()
      show_page(document, "main", state.opener.player)
      open_menu_box(document)
    end)
  else
    local parent = state.parents[current] or "main"
    local focus = parent == "player" and "player-" .. current or state.opener[current]
    show_page(document, parent, focus, parent == "player" and state.original_menu())
  end
end

function open_partner(page)
  close_menu_box(state.shown_document, function()
    ui.send(commands.OpenPartnerMenu, page)
  end)
end

-- The game closes the menu and puts the partner to bed (apps/docs/architecture/save-and-load.md,
-- 3.6).
function sleep()
  if state.can_sleep() then
    ui.send(commands.Sleep)
  end
end

-- The game closes the menu and the player takes out the rod (game_menu.c: initializeFishing).
function fish()
  if state.fishing() == 2 then
    ui.send(commands.Fish)
  end
end

function resume()
  ui.hide(document_name)
end

-- An entry of the minimap page, or a row of the options page by its option's id, confirmed (step 1)
-- or moved left and right.
function adjust(_document, id, step)
  if pause_options.minimap_rows[id] ~= nil then
    pause_options.step_minimap(id, tonumber(step) or 1)
    return
  end
  local entry = pause_options.entry_by_id(id)
  if entry ~= nil then
    pause_options.change(entry, tonumber(step) or 1, false)
  end
end

function medal_pick(document, index)
  player_page.medal_pick(document, index)
end

function city_pick(document, index)
  city.pick(document, index)
end

function show_player_tab(document, tab)
  player_page.show_tab(document, tab)
end

function player_step_tab(document, step)
  player_page.step_tab(document, step)
end

function chart_pick(document, index)
  chart.pick(document, index)
end

function chart_wheel(document, event)
  chart.wheel(document, event)
end

function chart_more(document)
  chart.arrow(document, 1)
end

function chart_less(document)
  chart.arrow(document, -1)
end

function show_tab(document, tab)
  if type(document) == "string" then
    document = state.shown_document
  end
  tabs.show(document, tab)
end

function step_tab(document, step)
  tabs.step(document, step)
end

function row_confirm(_document, slot)
  tabs.confirm_row(slot)
end

function row_arrow(document, event, slot, step)
  tabs.arrow(document, event, slot, step)
end

function row_focus(document, slot)
  tabs.focus_info(document, tonumber(slot))
end

function action_focus(document, name)
  tabs.focus_info(document, name)
end

function ask_reset(document)
  tabs.ask_reset(document)
end

function close_reset(document)
  tabs.close_reset(document)
end

function confirm_reset(document)
  tabs.confirm_reset(document)
end

-- The page the menu opens on: Esc / F10 (Select on a pad) open it straight on its options page
-- (pause_menu.start_page, «Opciones en partida»), and going back from there closes the menu.
local function show_first_page(document, entry, was_at_title)
  if state.options_direct then
    -- From the title to a game or back the page's actions change: lay it out again, as it opens.
    if state.at_title ~= was_at_title then
      tabs.open(document)
    end
    show_page(document, "options")
    -- The menu's box was closed the last time it went away (Ctrl, Tab, another menu): open it
    -- again, or the options page would be there but its box would stay hidden.
    open_menu_box(document)
  elseif ui.setting("pause_menu.preview_player") == true then
    state.parents.player = "main"
    show_page(document, "player")
    if ui.setting("player.chart.preview") == true then
      player_page.show_tab(document, "chart")
    end
  else
    show_page(document, "main", entry)
    open_menu_box(document)
  end
end

function on_show(document, args)
  panel_enter.start(document)
  state.shown_document = document
  chart.show(document)
  state.parents = {}
  state.icon_time = 0
  refresh(document)
  state.return_entry = state.return_entries[args.entry] or state.return_entry
  local entry = state.original_menu() and state.return_entry or nil
  local was_at_title = state.at_title
  state.at_title = ui.setting("pause_menu.at_title") == true
  state.options_direct = state.at_title or ui.setting("pause_menu.start_page") == "options"
  document:get("panel"):set_class("at-title", state.at_title)
  -- The reset's question does not outlive the menu: it opens again without it.
  if tabs.reset_open then
    tabs.close_reset(document)
  end
  show_first_page(document, entry, was_at_title)
  refresh_prompts(document)
end

function on_hide(document)
  original_box.cancel(document)
  -- None while the menu is away, so they do not show for a frame on the next opening's page.
  ui.report("pause_menu.portrait", false)
  ui.report("pause_menu.medal", -1)
end

function on_tick(document, seconds)
  player_page.send_portraits(document)
  tabs.align_values()
  fit_text.tick()
  original_box.tick(document, seconds)
  panel_enter.tick(document)
  if screen_fit.in_panel(document) then
    screen_fit.apply(document, document:get("panel"), 1)
  end
  chart.slide_tick(document, seconds)
  detail.tick(document, seconds)
  if state.current == "player" then
    player_page.tick_icons(document, seconds)
  end
  if state.current ~= "main" or not state.original_menu() then
    return
  end
  state.icon_time = state.icon_time + seconds
  local flash = math.floor(state.icon_time * 20) % 10 < 5
  if flash ~= state.icon_flash then
    state.icon_flash = flash
    document:get("panel"):set_class("icon-flash", flash)
  end
end

-- A setting changed: only what reads it is drawn again. The game publishes the PLAYER page's
-- values one by one and the HUD's each frame it changes, and a whole refresh for each of them made
-- opening the menu stall; any other setting refreshes the whole menu.
function on_setting(document, name)
  if name:sub(1, 15) == "save_indicator." then
    -- The save indicator's own (ui/save_indicator), which change every frame while it fades.
    return
  elseif name:sub(1, 4) == "hud." then
    if name == "hud.clock.year" or name == "hud.clock.day" then
      pause_clock.draw_date(document)
    elseif name:sub(1, 9) == "hud.pool." then
      pause_vitals.draw(document)
    end
  elseif name:sub(1, 7) == "evoreq." then
    -- The game sets evoreq.version last, once the rest of a change is in.
    if name == "evoreq.version" or name == "evoreq.ready" then
      requirements.refresh(document)
    end
  elseif name:sub(1, 13) == "partner_menu." then
    -- The partner menu's, set as it opens over this one: nothing to draw again (a whole refresh
    -- here cost two of them per opening, #221).
    return
  elseif name == "pause_menu.start_page" then
    -- Esc pressed with the menu already open: switch it to the options page in place, without
    -- closing its box (which would leave it minimized on the player page).
    if ui.setting(name) == "options" then
      state.options_direct = true
      detail.drop(document)
      show_page(document, "options")
    end
  elseif name == "evolution_requirements" then
    refresh(document)
    requirements.refresh(document)
  elseif name:sub(1, 12) == "player.chart" then
    chart.refresh(document)
    city.refresh(document)
  elseif name:sub(1, 11) == "player.city" then
    city.refresh(document)
  elseif name:sub(1, 12) == "player.medal" then
    player_page.refresh_medals(document)
    player_page.refresh_profile(document)
  elseif name:sub(1, 11) == "player.card" then
    player_page.refresh_cards(document)
  elseif name:sub(1, 7) == "player." then
    player_page.refresh_profile(document)
    pause_perks.refresh(document)
  else
    refresh(document)
  end
end

function on_device(document)
  refresh_prompts(document)
  player_page.draw_tab_labels(document)
end

-- The language changed: the elements with a text-key are already in the new one; the rest are
-- written here.
function on_language(document)
  document:get("title"):set_text(t("pause_menu.title." .. state.current))
  refresh(document)
  refresh_prompts(document)
end

-- Navigation steps arrive here first. Returning true means the step was handled here and suppresses
-- the default (moving the focus, confirming, closing); returning false lets the default run.
function on_action(document, action)
  -- tickUIBox: a box takes no input until it is in place.
  if detail.transition or chart.slide or original_box.busy() then
    return true
  end
  local handled = pause_actions.page(document, action)
  if handled ~= nil then
    return handled
  end
  if action == "cancel" then
    back(document)
    return true
  end
  if action == "menu" and state.current == "player" and state.original_menu() then
    set_tools(document, not state.player_tools_open)
    return true
  end
  if action == "menu" then
    if state.current == "main" then
      close_menu(document)
    else
      leave()
    end
    return true
  end
  if state.current == "main" and state.original_menu() and directions[action] then
    if pause_actions.grid(document, action) then
      return true
    end
  end
  return (action == "left" or action == "right") and pause_actions.minimap(document, action)
end
