-- The collections screen (apps/docs/modding/collections.md): the medals grid and the cups list,
-- opened from the pause menu's medals page with the next-tab key. The game publishes both while it
-- shows; tab keys switch the page, cancel or the menu key closes it. Opened from the arena counter
-- (args.counter), confirm on the cups page enters the cup under the cursor.

local page = "medals"

local function prompts(document)
  document:get("prompt-tab"):set_prompt("tab_next", true)
  document:get("prompt-cancel"):set_prompt("cancel", true)
  document:get("prompt-left"):set_prompt("move_left", true)
  document:get("prompt-right"):set_prompt("move_right", true)
  document:get("prompt-confirm"):set_prompt("confirm", true)
  document:get("prompt-enter"):set_class("hidden", not (collection_cups.counter and page == "cups"))
  local other = page == "medals" and "collections.cups" or "collections.medals"
  document:get("prompt-tab-label"):set_text(t(other))
end

local function refresh(document)
  if page == "medals" then
    collection_medals.refresh(document)
  else
    collection_cups.refresh(document)
  end
end

function show_page(document, name)
  page = name == "cups" and "cups" or "medals"
  if page == "cups" then
    ui.report("collections.medal", -1)
  end
  document:get("medals-page"):set_class("hidden", page ~= "medals")
  document:get("cups-page"):set_class("hidden", page ~= "cups")
  document:get("tab-medals"):set_class("selected", page == "medals")
  document:get("tab-cups"):set_class("selected", page == "cups")
  local heading = page == "medals" and "pause_menu.medals_chart" or "collections.cups"
  document:get("sheet-title"):set_text(t(heading))
  document:get("panel"):set_class("on-medals", page == "medals")
  document:get("panel"):set_class("on-cups", page == "cups")
  prompts(document)
  refresh(document)
end

function medal_pick(document, cell)
  collection_medals.pick(document, cell)
end

function cup_pick(document, row)
  collection_cups.pick(document, row)
end

function on_show(document, args)
  collection_medals.index = 0
  collection_medals.top = 0
  collection_cups.index = 0
  collection_cups.top = 0
  collection_cups.counter = args ~= nil and args.counter == true
  collection_cups.seen_notice = ui.setting("collections.notice_count") or 0
  if collection_cups.counter then
    ui.report("collections.cup_filter", "added")
  end
  show_page(document, args ~= nil and args.page or "medals")
end

function on_tick(document, _seconds)
  refresh(document)
end

function on_language(document)
  show_page(document, page)
end

function on_device(document)
  prompts(document)
end

function on_action(document, action)
  if action == "cancel" or action == "menu" then
    ui.hide(document_name)
  elseif action == "tab_next" or action == "tab_previous" then
    show_page(document, page == "medals" and "cups" or "medals")
  elseif page == "medals" and collection_medals.handles(action) then
    collection_medals.move(document, action)
  elseif page == "cups" and collection_cups.counter and action == "confirm" then
    collection_cups.enter()
  elseif page == "cups" and collection_cups.handles(action) then
    collection_cups.move(document, action)
  end
  return true
end
