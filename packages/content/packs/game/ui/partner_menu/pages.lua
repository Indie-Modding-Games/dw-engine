-- The partner menu's pages and how the arrows step through them: the modern look's tabs, the
-- original look's Status, Tech and Traits pages and the compact menu's Partner and Traits pages.
-- The traits page counts only when the ruleset has traits (traits.lua); main.lua sets
-- partner_pages.show, which opens a page.

partner_pages = {}

local state = partner_state

partner_pages.all = { "status", "tech", "items", "care", "traits" }

partner_pages.first_entry = {
  status = "tab-status",
  tech = "tech-change",
  items = "slot-0",
  care = "care-praise",
  traits = "tab-traits",
}

-- The pages the tabs reach.
function partner_pages.shown()
  local shown = {}
  for _, page in ipairs(partner_pages.all) do
    if page ~= "traits" or partner_traits.on() then
      shown[#shown + 1] = page
    end
  end
  return shown
end

-- The page left (-1) or right (1) of `current` in the original look or the compact menu, `current`
-- again past either end, nil when `current` is not one of those pages.
local function side_step(compact, current, step)
  local order = compact and { "status" } or { "status", "tech" }
  if partner_traits.on() then
    order[#order + 1] = "traits"
  end
  for index, page in ipairs(order) do
    if page == current then
      return order[index + step] or current
    end
  end
  return nil
end

-- The page of the tab `step` away from the focused one, Back counting as one past the last tab;
-- nil off the tabs or past the first.
local function tab_step(document, step)
  local tabs = partner_pages.shown()
  local at = document:get("close"):has_focus() and #tabs + 1 or nil
  for index, page in ipairs(tabs) do
    if document:get("tab-" .. page):has_focus() then
      at = index
    end
  end
  return at ~= nil and tabs[at + step] or nil
end

-- Left and right step through the original look's Status, Tech and Traits pages, and between the
-- compact menu's Partner and Traits pages.
function partner_pages.side_action(document, action)
  local compact = state.compact_menu() and not state.in_battle()
  if not state.original_menu() and not (compact and partner_traits.on()) then
    return nil
  end
  local step = action == "right" and 1 or -1
  local next_page = side_step(compact, state.current, step)
  if next_page == nil then
    return nil
  end
  if action == "right" or action == "left" then
    partner_pages.show(document, next_page)
    return true
  end
  if compact then
    return nil
  end
  return (action == "up" or action == "down") or nil
end

-- The modern look's tabs: left and right on a tab open the page of the next one, as the original
-- look's status and tech pages do, and the focus stays on the tabs. Right from the last page's
-- tab goes on to Back, and left from Back opens the last page again.
function partner_pages.tabs_action(document, action)
  if action ~= "left" and action ~= "right" then
    return nil
  end
  if state.original_menu() or state.compact_menu() or state.in_battle() then
    return nil
  end
  local next_page = tab_step(document, action == "left" and -1 or 1)
  if next_page ~= nil then
    partner_pages.show(document, next_page, "tab-" .. next_page)
    return true
  end
  local shown = partner_pages.shown()
  if action == "right" and document:get("tab-" .. shown[#shown]):has_focus() then
    document:get("close"):focus()
    return true
  end
end
