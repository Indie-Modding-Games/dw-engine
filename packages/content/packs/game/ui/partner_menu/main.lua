-- The partner's menu: its pages (status.lua, tech.lua, slots.lua), the boxes they open and close,
-- and the document's entry points. This script draws the game's settings (state.lua) and sends the
-- player's choices with ui.send. What an item does, whether the partner takes it, how the bag
-- sorts: all of it is the game's.

local state = partner_state
local pages = { "status", "tech", "items", "care" }
local first_entry =
  { status = "tab-status", tech = "tech-change", items = "slot-0", care = "care-praise" }
local shortcut_context = "shortcut"

local function draw_care(document)
  document:get("care-result"):set_text(state.text(state.setting("partner.care_result", "")))
end

local function draw_prompts(document)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
  -- The tech page's Change Techniques and Cancel name the key of the device in use (a PC game: the
  -- keyboard's keys first, a pad's buttons when a pad plays), where the original draws its pad
  -- glyphs (game_menu.c: drawDigimonMovesText).
  document:get("tech-change-icon"):set_prompt("confirm")
  document:get("tech-cancel-icon"):set_prompt("cancel")
  document:get("tech-help-key"):set_prompt("extra")
  document:get("tech-help-cancel-key"):set_prompt("confirm")
  document:get("throw-previous-key"):set_prompt("tab_previous")
  document:get("throw-next-key"):set_prompt("tab_next")
end

local function draw(document)
  partner_status.draw(document)
  partner_tech.draw(document)
  partner_tech.draw_choices(document)
  partner_slots.draw(document)
  partner_slots.draw_throw_hint(document)
  partner_slots.draw_description(document)
  draw_care(document)
end

-- The page classes on #scrim: the original's full screens, the battle's bag, the large bag.
local function mark_page(document, name)
  local scrim = document:get("scrim")
  scrim:set_class("tech-editing", false)
  scrim:set_class("digimon-screen", (name == "status" or name == "tech") and state.original_pages())
  scrim:set_class("item-screen", name == "items" and state.original_pages())
  scrim:set_class("battle-bag", state.in_battle())
  scrim:set_class("large-bag", state.number("bag.slot.count") > 10)
end

local function show_page(document, name, focus)
  -- The compact menu shows the techniques on the status page.
  if state.compact_menu() and name == "tech" then
    name = "status"
  end
  local compact_partner = state.compact_menu() and name == "status" and not state.in_battle()
  partner_slots.close_box(document)
  state.moving = nil
  state.row_offset = 0
  state.current = name
  -- State class: the compact status page, techniques beside it, is showing (layout pages: compact).
  document:get("scrim"):set_class("compact-partner", compact_partner)
  for _, page in ipairs(pages) do
    local visible = page == name or (compact_partner and page == "tech")
    document:get("page-" .. page):set_class("hidden", not visible)
    document:get("tab-" .. page):set_class("selected", page == name)
  end
  mark_page(document, name)
  draw(document)
  local default_focus = first_entry[name]
  -- The compact menu has no tab row: the status page starts on its Change button.
  if state.compact_menu() and default_focus == "tab-status" then
    default_focus = "tech-change"
  end
  document:get(focus or default_focus):focus()
end

-- The compact menu names its pages Partner and Bag; the others keep the tabs' own words. Written
-- as the menu shows and on a change of language.
local function draw_navigation(document)
  local compact = state.compact_menu()
  document
    :get("tab-status-label")
    :set_text(t(compact and "partner_menu.nav.partner" or "partner_menu.tab.status"))
  document
    :get("tab-items")
    :set_text(t(compact and "partner_menu.nav.bag" or "partner_menu.tab.items"))
end

function close_or_finish_tech_edit(document)
  if state.editing_tech then
    partner_tech.finish_edit(document)
  else
    close_menu(document)
  end
end

function start_tech_edit(document)
  partner_tech.start_edit(document)
end

function toggle_technique(document, slot)
  if state.compact_menu() and state.editing_tech then
    document:get("tech-choice-" .. slot):focus()
    partner_tech.draw_info(document)
  end
  partner_tech.assign(document, slot)
end

function open_page(document, name)
  if state.editing_tech or (state.in_battle() and name ~= "items") then
    return
  end
  show_page(document, name)
end

function pick_slot(document, index)
  partner_slots.pick(document, index)
end

function choose_option(document, name)
  partner_slots.choose(document, name, close_menu)
end

-- inventory.c: selectSorting sorts with the order under the cursor (sortItems) and both boxes close
-- (tickInventoryUI, cases 11 to 13); the bag's cursor stays on its slot, whatever lands there.
-- Measured in the original: the cursor on slot 3 stayed on 3 after Battle.
function choose_sort(document, mode)
  local slot = state.picked or 0
  partner_slots.close_box(document)
  partner_slots.focus(document, slot)
  ui.send(commands.BagSort, mode)
end

-- inventory.c: selectDropItem: Yes throws the item away (tickInventoryUI, case 7: removeItem with
-- the slot's count) once the boxes have closed; No closes only the question, back to the options.
function confirm_drop(document, yes)
  if not yes then
    partner_slots.back_box(document)
    return
  end
  partner_slots.close_box(document, "slot-" .. state.picked)
  ui.send(commands.BagDrop, state.picked)
end

-- The original's boxes (ui/common/original_box.lua): the bag and the partner's page grow from the
-- player and shrink back into it (inventory.c: createInventoryView; game_menu.c: createMenuBox);
-- the bag's description box grows from its first slot once the bag is in place and closes first,
-- into the slot under the cursor (inventory.c: closeInventoryBoxes).
local function main_box()
  return state.current == "items" and "bag-grid" or "page-" .. state.current
end

-- Closing the menu shrinks the page it was on, which keeps the class box-closed until it opens
-- again (original_box.close), and the menu opens on its start page only: a page closed last time,
-- the Tech page say, would stay invisible when the tabs reach it. A menu that opens starts with
-- every page's box open; open_boxes then grows the start page's.
local function reopen_pages(document)
  for _, id in ipairs({ "page-status", "page-tech", "page-care", "bag-grid", "bag-description" }) do
    document:get(id):set_class("box-closed", false)
  end
end

local function open_boxes(document)
  reopen_pages(document)
  if state.current ~= "items" then
    original_box.open(document, main_box(), original_box.player_rect(document))
    return
  end
  document:get("bag-description"):set_class("box-closed", original_box.enabled())
  original_box.open(document, "bag-grid", original_box.player_rect(document), function()
    original_box.open(document, "bag-description", partner_slots.start_rect(document))
  end)
end

-- Back: out of a box, out of a move, from a page to its tab, from the tabs out of the menu. The
-- field's menu goes back to the pause menu in the original look, the battle's bag to the fight;
-- `after` runs once the menu has gone.
function close_menu(document, after)
  local function leave()
    ui.hide(document_name)
    if
      (state.original_menu() or state.compact_menu())
      and not state.in_battle()
      and state.context() ~= shortcut_context
    then
      ui.show("pause_menu", true, { entry = state.opened_on })
    end
    if after ~= nil then
      after()
    end
  end
  if document == nil or not original_box.enabled() then
    leave()
    return
  end
  local function close_main()
    original_box.close(document, main_box(), original_box.player_rect(document), leave)
  end
  if state.current == "items" then
    local slot = partner_slots.focused(document) or state.picked or 0
    original_box.close(
      document,
      "bag-description",
      partner_slots.start_rect(document, slot),
      close_main
    )
  else
    close_main()
  end
end

local function back(document)
  if state.editing_tech then
    partner_tech.finish_edit(document)
  elseif state.box ~= nil then
    partner_slots.back_box(document)
  elseif state.moving ~= nil then
    local index = state.moving
    state.moving = nil
    partner_slots.focus(document, index)
  elseif state.original_menu() or state.compact_menu() or state.in_battle() then
    -- The compact menu has no tab row to go back to.
    close_menu(document)
  elseif not document:get("tab-" .. state.current):has_focus() then
    document:get("tab-" .. state.current):focus()
  else
    close_menu(document)
  end
end

-- Keeps the menu whole inside the window when the UI scale makes it taller than the window holds
-- (common/screen_fit.lua): the original look's stage of 960 x 720dp, with the bag's boxes beside
-- its panel and the prompts under it, is drawn smaller as one, round the panel and its prompts;
-- the modern look's panel on its own, its boxes being centred dialogs. At the default scale
-- nothing moves.
local function fit_to_window(document)
  local scrim = document:get("scrim")
  local panel = document:get("panel")
  if not state.original_menu() then
    screen_fit.clear(scrim)
    screen_fit.apply(document, panel)
    return
  end
  screen_fit.clear(panel)
  local left, top, width, height = panel:rect()
  local right, bottom = left + width, top + height
  local prompts_left, prompts_top, prompts_width, prompts_height = document:get("prompts"):rect()
  -- The battle's bag shows no prompts, whose box keeps its last place while hidden.
  if prompts_width > 0 and prompts_height > 0 and not state.in_battle() then
    left, top = math.min(left, prompts_left), math.min(top, prompts_top)
    right = math.max(right, prompts_left + prompts_width)
    bottom = math.max(bottom, prompts_top + prompts_height)
  end
  screen_fit.apply_around(document, scrim, left, top, right - left, bottom - top)
end

-- inventory.c: initializeInventoryUI: the bag opens with no box and no move under way.
local function reset(document)
  state.status_condition_bob = nil
  document:get("conditions"):remove_property("top")
  state.tech_info_focus = nil
  state.editing_tech = false
  partner_tech.show_help(document, false)
  partner_tech.reset_edit(document)
  state.box = nil
  state.box_parent = nil
  document:get("scrim"):set_class("sub-box-open", false)
  state.moving = nil
  for name, _ in pairs(partner_slots.box_entries) do
    document:get(name):set_class("hidden", true)
  end
end

function on_show(document)
  draw_navigation(document)
  partner_status.draw_happiness_label(document)
  panel_enter.start(document)
  partner_status.fit_timer_labels(document)
  reset(document)
  partner_slots.draw_boxes(document)
  partner_tech.draw_help(document)
  draw_prompts(document)
  state.opened_on = ui.setting("partner_menu.start_page") == "items" and "items" or "partner"
  show_page(document, state.opened_on == "items" and "items" or "status")
  open_boxes(document)
  fit_to_window(document)
end

-- Tells the game whether to draw the partner's 3D portrait over the status page
-- (partner_menu.portrait).
local function send_portrait(document)
  ui.report("partner_menu.portrait", not document:get("page-status"):has_class("hidden"))
end

function on_hide(document)
  original_box.cancel(document)
  -- None while the menu is away, so it does not show for a frame on the next opening's page.
  ui.report("partner_menu.portrait", false)
end

-- The settings whose change redraws the menu.
local redrawn_by = {
  ["partner.revision"] = true,
  status_extras = true,
  evolution_timer_info = true,
  favorite_food = true,
  ["bag.revision"] = true,
  ["bag.result"] = true,
  ["bag.throw_pick"] = true,
  ["partner.care_result"] = true,
  ["partner.technique.result"] = true,
}

function on_setting(document, name)
  if name == "poop_care.revision" or name == "poop_care.on" then
    partner_extras.draw_carer(document)
    return
  end
  -- tickDigimonMenu: the square opens the help page from the change view, with playSound(0, 3).
  if name == "partner_menu.extra_presses" then
    local editing = state.editing_tech and not state.tech_help_open
    if editing and state.original_menu() and not original_box.busy() then
      partner_tech.show_help(document, true)
      ui.cue("confirm")
    end
    return
  end
  if redrawn_by[name] then
    draw(document)
    if state.editing_tech then
      local result = state.setting("partner.technique.result", "")
      document:get("tech-message"):set_text(state.text(result))
    end
  end
end

function on_tick(document, seconds)
  send_portrait(document)
  fit_text.tick()
  original_box.tick(document, seconds)
  panel_enter.tick(document)
  fit_to_window(document)
  state.tech_icon_time = state.tech_icon_time + seconds
  partner_status.tick(document)
  if state.editing_tech then
    partner_tech.draw_info(document)
    local alternate = math.floor(state.tech_icon_time * 20) % 20 >= 10
    document:get("tech-picker"):set_class("alternate", alternate)
  end
  if state.current == "items" then
    partner_slots.draw_description(document)
  end
end

function on_device(document)
  draw_prompts(document)
end

function on_language(document)
  state.tech_info_focus = nil
  draw_navigation(document)
  partner_slots.draw_boxes(document)
  partner_tech.draw_help(document)
  draw(document)
  draw_prompts(document)
  partner_status.fit_timer_labels(document)
end

-- The menu's keys, in order: each handler returns true or false when the key is its own (handled
-- or not), nil to leave it to the next.
local function busy_action()
  -- tickUIBox: a box takes no input until it is in place.
  if original_box.busy() then
    return true
  end
end

local function achievements_action(_, action)
  if
    action == "tab_next"
    and state.current == "status"
    and state.box == nil
    and not state.editing_tech
    and carer.state() ~= nil
    and carer.state().kit
  then
    ui.show("care_achievements", true)
    return true
  end
end

-- tickDigimonMenu: on the help page only cancel works, back to the change view (MENU_STATE 9).
local function help_action(document, action)
  if not state.tech_help_open then
    return nil
  end
  if action == "cancel" then
    partner_tech.show_help(document, false)
  end
  return true
end

local function cancel_action(document, action)
  if action == "cancel" then
    back(document)
    return true
  end
  if action ~= "menu" then
    return nil
  end
  if state.editing_tech then
    partner_tech.finish_edit(document)
  else
    ui.hide(document_name)
  end
  return true
end

local function box_action(document, action)
  if state.box ~= nil then
    return partner_slots.box_action(document, action)
  end
end

local function tech_action(document, action)
  if state.editing_tech then
    return partner_tech.action(document, action)
  end
end

local function original_pages_action(document, action)
  if (state.current ~= "status" and state.current ~= "tech") or not state.original_menu() then
    return nil
  end
  if action == "right" or action == "left" then
    show_page(document, action == "right" and "tech" or "status")
    return true
  end
  return (action == "up" or action == "down") or nil
end

-- The modern look's tabs: left and right on a tab open the page of the next one, as the original
-- look's status and tech pages do, and the focus stays on the tabs. Right from the last page's
-- tab goes on to Back, and left from Back opens the last page again.
local function tabs_action(document, action)
  if action ~= "left" and action ~= "right" then
    return nil
  end
  if state.original_menu() or state.compact_menu() or state.in_battle() then
    return nil
  end
  local at = document:get("close"):has_focus() and #pages + 1 or nil
  for index, page in ipairs(pages) do
    if document:get("tab-" .. page):has_focus() then
      at = index
    end
  end
  local next_page = at ~= nil and pages[at + (action == "left" and -1 or 1)] or nil
  if next_page ~= nil then
    show_page(document, next_page, "tab-" .. next_page)
    return true
  end
end

local function bag_action(document, action)
  local arrow = action == "up" or action == "down" or action == "left" or action == "right"
  if state.current == "items" and state.original_menu() and arrow then
    return partner_slots.arrow(document, action)
  end
end

local action_handlers = {
  busy_action,
  achievements_action,
  help_action,
  cancel_action,
  box_action,
  tech_action,
  original_pages_action,
  tabs_action,
  bag_action,
}

function on_action(document, action)
  for _, handler in ipairs(action_handlers) do
    local handled = handler(document, action)
    if handled ~= nil then
      return handled
    end
  end
  return false
end
