-- The pages' own navigation steps, before the menu's (on_action): true for a step handled here,
-- nil for one the menu goes on with.

pause_actions = {}

local state = pause_state
local chart = pause_chart_page
local detail = pause_chart_detail
local player_page = pause_player
local city = pause_city
local directions = { up = true, down = true, left = true, right = true }

local function detail_action(document, action)
  if action == "cancel" then
    detail.begin_transition(document, true)
  elseif directions[action] then
    pause_chart_requirements.move(document, action)
  end
  return true
end

-- The modern look's City view: the arrows walk its cells.
local function city_view_action(document, action)
  if directions[action] then
    city.move(document, action)
    return true
  end
  if action == "confirm" then
    return true
  end
  return nil
end

local function city_action(document, action)
  if action == "cancel" then
    city.selecting = false
    city.cursor(document)
    document:get("player-tab-city"):focus()
  elseif directions[action] then
    city.move(document, action)
  end
  return true
end

-- The collections screen: every medal as a grid, packs' ones too, and the cups.
function open_collections()
  ui.show("collections", true, { page = "medals" })
end

local function medals_action(document, action)
  local index = player_page.medal_index
  if action == "tab_next" then
    open_collections()
  elseif action == "cancel" then
    player_page.medals_selecting = false
    player_page.medals_cursor(document)
    document:get("player-tab-medals"):focus()
  elseif action == "left" and index % 5 > 0 then
    player_page.medal_pick(document, index - 1)
  elseif action == "right" and index % 5 < 4 then
    player_page.medal_pick(document, index + 1)
  elseif action == "up" and index >= 5 then
    player_page.medal_pick(document, index - 5)
  elseif action == "down" and index < 10 then
    player_page.medal_pick(document, index + 5)
  end
  return true
end

local function cards_action(document, action)
  if action == "confirm" then
    player_page.open_card(document)
  elseif action == "cancel" then
    player_page.cards_selecting = false
    player_page.cards_cursor(document)
    document:get("player-tab-card"):focus()
  elseif directions[action] then
    player_page.card_move(document, action)
  end
  return true
end

local function chart_action(document, action)
  if action == "cancel" then
    chart.selecting = false
    chart.cursor(document)
    document:get("player-tab-chart"):focus()
    return true
  end
  if directions[action] then
    -- Down past a column's last cell turns to the next page, up past its first to the previous.
    if not chart.move(document, action) and (action == "down" or action == "up") then
      chart.turn(document, chart.page + (action == "down" and 1 or -1))
    end
    return true
  end
  if action == "confirm" then
    detail.show(document)
    return true
  end
  return nil
end

-- A tab with no cursor in it: left and right step the tabs, confirm puts the tab's cursor on.
local function tab_action(document, action)
  local tab = state.player_tab
  if action == "right" or action == "left" then
    player_page.step_tab(document, action == "left" and -1 or 1)
    return true
  end
  if action == "confirm" and tab == "city" then
    city.pick(document, city.index)
    return true
  end
  if action == "confirm" and tab == "card" then
    player_page.card_index = 0
    player_page.cards_selecting = true
    player_page.cards_cursor(document)
    return true
  end
  if action == "confirm" and tab == "medals" then
    -- tickPlayerMenu: Cross starts the selector on the first medal.
    player_page.medal_pick(document, 0)
    return true
  end
  if action == "confirm" and tab == "chart" then
    chart.pick(document, chart.index)
    return true
  end
  -- Up and down on the player's tab turn the tool slots' page while there are more than four tools.
  if tab == "player" and (action == "down" or action == "up") then
    return player_page.step_tools(document, action == "down" and 1 or -1) or nil
  end
  -- Up and down on the chart's tab turn its page while it has more than one.
  if tab == "chart" and (action == "down" or action == "up") then
    return chart.turn(document, chart.page + (action == "down" and 1 or -1)) or nil
  end
  return nil
end

-- The original look's player page.
local function player_action(document, action)
  -- The minimal tabs: the tab keys walk them from anywhere on the page, so the arrows stay free
  -- for the page's own content.
  if (action == "tab_next" or action == "tab_previous") and ui.layout("tabs") == "minimal" then
    player_page.step_tab(document, action == "tab_next" and 1 or -1)
    return true
  end
  local tab = state.player_tab
  if
    tab == "player"
    and (action == "tab_next" or action == "tab_previous")
    and player_page.step_tools(document, action == "tab_next" and 1 or -1)
  then
    return true
  end
  if tab == "city" and city.selecting then
    return city_action(document, action)
  end
  if tab == "medals" and player_page.medals_selecting then
    return medals_action(document, action)
  end
  if tab == "card" and player_page.card_open then
    if action == "cancel" then
      player_page.close_card(document)
    end
    return true
  end
  if tab == "card" and player_page.cards_selecting then
    return cards_action(document, action)
  end
  if tab == "chart" and chart.selecting then
    return chart_action(document, action)
  end
  return tab_action(document, action)
end

function pause_actions.page(document, action)
  local current = state.current
  if current == "options" then
    local handled = pause_tabs.action(document, action)
    if handled ~= nil then
      return handled
    end
  end
  if detail.open then
    return detail_action(document, action)
  end
  local original = state.original_menu()
  if current == "player" and state.player_tab == "city" and not original then
    local handled = city_view_action(document, action)
    if handled ~= nil then
      return handled
    end
  end
  -- The modern look's player page: left and right turn the tool strip's page.
  if current == "player" and not original and state.player_tab == "player" then
    if
      (action == "left" or action == "right")
      and player_page.step_tools(document, action == "left" and -1 or 1)
    then
      return true
    end
  end
  if current == "player" and not state.player_tools_open and original then
    return player_action(document, action)
  end
  return nil
end

-- game_menu.c: tickGameMenu: rows of three; left and right go round the whole list, up and down by
-- a row, round from the first row to the last one that has the column.
local function grid_step(index, count, action)
  if action == "left" or action == "right" then
    return (index - 1 + (action == "left" and -1 or 1)) % count + 1
  end
  local rows = math.floor((count + 2) / 3) * 3
  if action == "up" then
    local target = index - 3
    target = target < 1 and target + rows or target
    return target > count and target - 3 or target
  end
  local target = index + 3
  target = target > count and target - rows or target
  return target < 1 and target + 3 or target
end

-- The original look's main page: the arrows walk its grid of entries.
function pause_actions.grid(document, action)
  local grid = { "open-items", "open-partner", "open-player", "praise", "scold", "sleep" }
  for _, id in ipairs(pause_entries.top_row()) do
    grid[#grid + 1] = id
  end
  for index, id in ipairs(grid) do
    if document:get(id):has_focus() then
      document:get(grid[grid_step(index, #grid, action)]):focus()
      return true
    end
  end
  return false
end

-- Left and right on a minimap row step its value.
function pause_actions.minimap(document, action)
  for id in pairs(pause_options.minimap_rows) do
    local entry = document:get(id)
    if entry ~= nil and entry:has_focus() then
      pause_options.step_minimap(id, action == "left" and -1 or 1)
      return true
    end
  end
  return false
end
