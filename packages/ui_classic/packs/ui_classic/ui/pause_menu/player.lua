-- The PLAYER page: its profile, its tabs (the chart, the medals, the cards and the city) and the
-- medals' and cards' cursors.

pause_player = {
  tool_page = 0,
  medals_selecting = false,
  medal_index = 0,
  cards_selecting = false,
  card_index = 0,
  card_open = false,
  card_palettes = {},
}

local player_page = pause_player
local tab_names = { "player", "chart", "medals", "card", "city", "perks" }
-- The panel's class while a tab shows, for the tabs that have one.
local tab_classes = {
  chart = "player-chart",
  medals = "player-medals",
  card = "player-cards",
  city = "player-city",
  perks = "player-perks",
}
-- The card list (game_menu.c: renderCardsView, tickPlayerMenu): 11 by 6 slots of 18 x 18 at 24
-- pixels from (19, 25) of the page; the cursor's 24 x 20 frame from (17, 24).
local card_columns = 11
local card_slots = 66

function pause_player.medals_cursor(document)
  local cursor = document:get("medals-cursor")
  local index = player_page.medal_index
  cursor:set_class("hidden", not player_page.medals_selecting)
  cursor:set_property("left", ((23 + (index % 5) * 38) * 3) .. "dp")
  cursor:set_property("top", ((27 + math.floor(index / 5) * 24) * 3) .. "dp")
end

-- skin.yaml layout: pause_menu: medals: "profile" shows the shelf in an inset box of the profile,
-- five cells wide by three high, instead of the original's page of medals.
local function place_medal(cell, i)
  if ui.layout("medals") == "profile" then
    cell:set_property("left", (34 + (i % 5) * 72) .. "dp")
    cell:set_property("top", (42 + math.floor(i / 5) * 72) .. "dp")
  else
    cell:set_property("left", ((25 + (i % 5) * 38) * 3) .. "dp")
    cell:set_property("top", ((27 + math.floor(i / 5) * 24) * 3) .. "dp")
  end
end

-- renderMedalView: a medal the player holds shows without its dark cover, and the one under the
-- selector (held) shows its name and its three lines below the medals, and turns in the right box
-- (renderDigiviceMedals): its cell is marked `showing` for the game, which draws it into
-- #medal-figure.
function pause_player.refresh_medals(document)
  local held = lists.number_list("player.medals.held")
  local index = player_page.medal_index
  local shown = (held[index] or 0) ~= 0
  for i = 0, 14 do
    local cell = document:get("medal-" .. i)
    place_medal(cell, i)
    cell:set_class("held", (held[i] or 0) ~= 0)
    cell:set_class("showing", shown and i == index)
  end
  document:get("medal-figure"):set_class("hidden", not shown)
  local base = string.format("player.medal.%d.", index)
  document:get("medal-name"):set_text(shown and t(ui.setting(base .. "name") or "") or "")
  for line = 0, 2 do
    document
      :get("medal-line-" .. line)
      :set_text(shown and t(ui.setting(base .. "line." .. line) or "") or "")
  end
  pause_player.medals_cursor(document)
end

function pause_player.medal_pick(document, index)
  player_page.medal_index = math.max(0, math.min(14, index))
  player_page.medals_selecting = true
  pause_player.refresh_medals(document)
  document:get("medal-" .. player_page.medal_index):focus()
end

function pause_player.cards_cursor(document)
  local cursor = document:get("cards-cursor")
  local index = player_page.card_index
  cursor:set_class("hidden", not player_page.cards_selecting)
  cursor:set_property("left", ((17 + (index % card_columns) * 24) * 3) .. "dp")
  cursor:set_property("top", ((24 + math.floor(index / card_columns) * 24) * 3) .. "dp")
end

-- renderCardsView: a card the player holds shows its 16 x 16 icon of SBOY, in its own palette.
function pause_player.refresh_cards(document)
  local copies = lists.number_list("player.cards.copies")
  local palettes = player_page.card_palettes
  for i = 0, card_slots - 1 do
    local cell = document:get("card-" .. i)
    cell:set_property("left", ((19 + (i % card_columns) * 24) * 3) .. "dp")
    cell:set_property("top", ((25 + math.floor(i / card_columns) * 24) * 3) .. "dp")
    local icon = document:get("card-icon-" .. i)
    local held = (copies[i] or 0) > 0
    icon:set_class("hidden", not held)
    local palette =
      math.floor(tonumber(ui.setting(string.format("player.card.%d.palette", i))) or 0)
    local own = ui.setting(string.format("player.card.%d.icon", i)) or ""
    local shown = own ~= "" and own or palette
    if held and palettes[i] ~= shown then
      palettes[i] = shown
      if own ~= "" then
        icon:set_attribute("src", own)
        icon:set_attribute("rect", "")
      else
        icon:set_attribute("src", "/texture/etcdat/sboy?palette=" .. palette)
      end
    end
  end
  pause_player.cards_cursor(document)
end

-- The card's picture and copies (tickPlayerMenu: renderCardImage, renderCardCount) open from the
-- middle of its slot: the picture 150 x 180 at (74, 5) of the page, the copies 54 x 24 at
-- (223, 157). Only a card the player holds opens.
local function card_from(document)
  local rect = original_box.rect(document, "card-" .. player_page.card_index)
  return { rect[1] + 27, rect[2] + 27, 3, 3 }
end

function pause_player.open_card(document)
  local index = player_page.card_index
  local copies = lists.number_list("player.cards.copies")[index] or 0
  if copies == 0 then
    return
  end
  player_page.card_open = true
  document:get("card-detail-image"):set_attribute("src", string.format("/card/%03d", index))
  document:get("card-count"):set_text(string.format("%d", copies))
  local from = card_from(document)
  original_box.open(document, "card-detail", from)
  original_box.open(document, "card-count-box", from)
end

function pause_player.close_card(document)
  player_page.card_open = false
  local to = card_from(document)
  -- Without the box animation (layout box other than original) close() only calls back: shut the
  -- boxes there too, or they stay up after Cancel.
  for _, id in ipairs({ "card-detail", "card-count-box" }) do
    original_box.close(document, id, to, function()
      document:get(id):set_class("box-closed", true)
    end)
  end
end

-- Picks a card of the list (tickPlayerMenu, PLAYER_MENU_STATE 3): left and right stop at the row's
-- ends, up and down at the first and last rows.
function pause_player.card_move(document, action)
  local index = player_page.card_index
  local column = index % card_columns
  if action == "left" and column ~= 0 then
    index = index - 1
  elseif action == "right" and column ~= card_columns - 1 then
    index = index + 1
  elseif action == "up" and index >= card_columns then
    index = index - card_columns
  elseif action == "down" and index < card_slots - card_columns then
    index = index + card_columns
  else
    return
  end
  player_page.card_index = index
  pause_player.cards_cursor(document)
end

-- The minimal tabs (skin.yaml layout: pause_menu: tabs) name the City tab Prosperity and put the
-- tab keys' signs beside the strip. Written on every refresh, so a change of skin or language
-- puts the right word back. The look page's button shows when the packs have parts to wear.
function pause_player.draw_tab_labels(document)
  document:get("player-look"):set_class("hidden", ui.setting("tamer_look.offered") ~= true)
  local minimal = ui.layout("tabs") == "minimal"
  document
    :get("player-tab-city-label")
    :set_text(t(minimal and "pause_menu.player_tab_prosperity" or "pause_menu.player_tab_city"))
  if minimal then
    document:get("player-tab-previous-key"):set_prompt("tab_previous")
    document:get("player-tab-next-key"):set_prompt("tab_next")
  end
end

-- The panel's class of the tab shown (false: no tab shown).
function pause_player.mark_panel(document, tab)
  for _, name in ipairs(tab_names) do
    if tab_classes[name] then
      document:get("panel"):set_class(tab_classes[name], tab == name)
    end
  end
end

-- The tab strip's mark on one tab, the card's boxes shut and no tab's cursor on.
function pause_player.reset_tabs(document, tab)
  pause_state.player_tab = tab
  pause_chart_page.selecting = false
  player_page.cards_selecting = false
  player_page.card_open = false
  document:get("card-detail"):set_class("box-closed", true)
  document:get("card-count-box"):set_class("box-closed", true)
  for _, name in ipairs(tab_names) do
    document:get("player-tab-" .. name):set_class("selected", name == tab)
  end
  pause_city.selecting = false
end

function pause_player.show_tab(document, tab)
  pause_chart_detail.drop(document)
  player_page.medals_selecting = false
  pause_player.medals_cursor(document)
  pause_player.reset_tabs(document, tab)
  pause_player.cards_cursor(document)
  pause_player.mark_panel(document, tab)
  if tab == "city" then
    pause_city.refresh(document)
  end
  pause_city.cursor(document)
  -- The chart opens on the partner's cell, or on page 1 when the chart has none for it.
  local chart = pause_chart_page
  local partner = chart.partner and chart.cells[chart.partner + 1]
  if chart.go_back(document) then
    chart.selecting = tab == "chart" and pause_chart_detail.reopen
  elseif partner then
    chart.go_page(document, partner.page, chart.partner, true)
  else
    chart.go_page(document, 1, chart.index_on(1), true)
  end
  if tab == "chart" then
    chart.visited = true
  end
  document:get("player-tab-" .. tab):focus()
  if tab == "chart" and pause_chart_detail.reopen then
    pause_chart_detail.reopen = false
    pause_chart_detail.show(document)
  end
end

-- The minimal tabs' keys (Q/E, a pad's shoulders) and the signs beside the strip: the next or the
-- previous tab, without going round. A page the tabs do not offer (after a change of skin) steps
-- from the first one.
function pause_player.step_tab(document, step)
  local tabs = pause_state.player_tabs()
  pause_player.show_tab(document, lists.step_clamped(tabs, pause_state.player_tab, step))
end

local function whole(value)
  return type(value) == "number" and string.format("%d", value) or ""
end

-- The rank's title of a level, or "" for a level without one.
local function rank_of(level)
  if type(level) ~= "number" or level < 0 or level % 1 ~= 0 then
    return ""
  end
  local key = string.format("main.game_menu_level_titles.%04d", level)
  local label = t(key)
  return label ~= key and label or ""
end

local tools_per_page = 4

-- The tool slots' pages: four tools a page.
function pause_player.tool_pages(count)
  return math.max(1, math.ceil(count / tools_per_page))
end

-- The tools as the game publishes them (player.tools); a game that publishes none shows the
-- original's four boxes from the items held (renderPlayerInfoView: the rods and two more).
local function tool_list(profile)
  local tools = player.tools()
  if #tools > 0 then
    return tools
  end
  for slot = 0, 3 do
    tools[slot + 1] = {
      owned = ((profile.items or {})[slot] or 0) ~= 0,
      sprite = "player-item-" .. slot,
      icon = "",
      icon_rect = "",
      gauge = "",
    }
  end
  return tools
end

local function draw_native_slot(document, slot, tool)
  local sprite = document:get("player-item-" .. slot)
  local image = document:get("player-tool-img-" .. slot)
  local owned = tool ~= nil and tool.owned
  local by_sprite = owned and tool.sprite ~= ""
  sprite:set_class("hidden", not by_sprite)
  if by_sprite then
    sprite:set_property("decorator", "image(" .. tool.sprite .. ")")
  end
  local by_icon = owned and not by_sprite and tool.icon ~= ""
  image:set_class("hidden", not by_icon)
  if by_icon then
    image:set_attribute("src", tool.icon)
    image:set_attribute("rect", tool.icon_rect)
  end
  local gauge = document:get("player-tool-gauge-" .. slot)
  local text = tool ~= nil and tool.gauge or ""
  gauge:set_class("hidden", text == "")
  gauge:set_class("full", tool ~= nil and tool.gauge_full == true)
  gauge:set_text(text)
end

local function draw_mini_slot(document, slot, tool)
  local box = document:get("player-tool-mini-" .. slot)
  box:set_class("hidden", tool == nil)
  if tool == nil then
    return
  end
  local image = document:get("player-tool-mini-img-" .. slot)
  local shown = tool.owned and tool.icon ~= ""
  box:set_class("missing", not tool.owned)
  image:set_class("hidden", not shown)
  if shown then
    image:set_attribute("src", tool.icon)
    image:set_attribute("rect", tool.icon_rect)
  end
  local gauge = document:get("player-tool-mini-gauge-" .. slot)
  gauge:set_text(tool.gauge or "")
  gauge:set_class("hidden", (tool.gauge or "") == "")
  gauge:set_class("full", tool.gauge_full == true)
end

-- The tool slots of the page shown, with the arrows and the page's number when there are more
-- than four tools (the original look's boxes and the modern look's strip).
function pause_player.draw_tools(document, profile)
  local tools = tool_list(profile or player.profile())
  local pages = pause_player.tool_pages(#tools)
  player_page.tool_page = math.max(0, math.min(player_page.tool_page, pages - 1))
  local first = player_page.tool_page * tools_per_page
  for slot = 0, tools_per_page - 1 do
    local tool = tools[first + slot + 1]
    draw_native_slot(document, slot, tool)
    draw_mini_slot(document, slot, tool)
  end
  local paged = pages > 1
  local label = string.format("%d/%d", player_page.tool_page + 1, pages)
  for _, id in ipairs({ "player-tools-prev", "player-tools-next", "player-tools-page" }) do
    document:get(id):set_class("hidden", not paged)
  end
  for _, id in ipairs({
    "player-tools-mini-prev",
    "player-tools-mini-next",
    "player-tools-mini-page",
  }) do
    document:get(id):set_class("hidden", not paged)
  end
  document:get("player-tools-prev"):set_class("unavailable", player_page.tool_page == 0)
  document:get("player-tools-next"):set_class("unavailable", player_page.tool_page == pages - 1)
  document:get("player-tools-mini-prev"):set_class("unavailable", player_page.tool_page == 0)
  document
    :get("player-tools-mini-next")
    :set_class("unavailable", player_page.tool_page == pages - 1)
  document:get("player-tools-page"):set_text(label)
  document:get("player-tools-mini-page"):set_text(label)
end

-- The next or the previous page of tools, without going round: true when the page changed.
function pause_player.step_tools(document, step)
  local pages = pause_player.tool_pages(#tool_list(player.profile()))
  local page = math.max(0, math.min(player_page.tool_page + step, pages - 1))
  if page == player_page.tool_page then
    return false
  end
  player_page.tool_page = page
  pause_player.draw_tools(document)
  return true
end

-- The PLAYER page's own fields: its name, level, rank, bits, counts, items and play time.
function pause_player.refresh_profile(document)
  local profile = player.profile()
  local name = profile.name
  document:get("player-name"):set_text(name)
  -- A name longer than the original's six letters (the engine's long names) widens its box.
  document:get("panel"):set_class("long-player-name", ((utf8 and utf8.len(name)) or #name) > 6)
  document:get("player-level"):set_text(whole(profile.level))
  document:get("player-rank"):set_text(rank_of(profile.level))
  document:get("player-bits"):set_text(whole(profile.bits))
  for _, field in ipairs({ "raised", "medals" }) do
    document:get("player-" .. field):set_text(whole(profile[field]))
  end
  pause_player.draw_tools(document, profile)
  local seconds = profile.seconds
  document:get("player-time"):set_text(
    type(seconds) == "number"
        and string.format(
          pause_state.original_menu() and "%d : %d" or "%d:%02d",
          math.floor(seconds / 3600),
          math.floor(seconds / 60) % 60
        )
      or ""
  )
end

-- Tells the game what to draw in 3D over the player page (pause_menu.portrait and
-- pause_menu.medal): the player while the page shows it, the medal held up on the medals page.
function pause_player.send_portraits(document)
  local panel = document:get("panel")
  local tools = panel:has_class("player-tools-open")
  ui.report(
    "pause_menu.portrait",
    panel:has_class("on-player") and not tools and not panel:has_class("player-chart")
  )
  local medal = -1
  if panel:has_class("player-medals") and not tools then
    for i = 0, 14 do
      if document:get("medal-" .. i):has_class("showing") then
        medal = i
        break
      end
    end
  end
  ui.report("pause_menu.medal", medal)
end

-- The page entered from the main page: on its first tab, or on the last one with the
-- remember_chart_place option.
function pause_player.enter(document)
  pause_player.tool_page = 0
  local last_tab = pause_chart_page.remembers() and pause_state.player_tab or "player"
  pause_player.reset_tabs(document, "player")
  pause_chart_page.cursor(document)
  pause_city.cursor(document)
  if last_tab ~= "player" then
    pause_player.show_tab(document, last_tab)
  end
end

-- The icons of the tab shown, the chart's or the City's, while the tools are put away.
function pause_player.tick_icons(document, seconds)
  if pause_state.player_tools_open then
    return
  elseif pause_state.player_tab == "chart" then
    pause_chart_page.tick_icons(document, seconds)
  elseif pause_state.player_tab == "city" then
    pause_city.tick_icons(document, seconds)
  end
end
