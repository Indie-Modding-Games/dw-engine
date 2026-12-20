-- A list chosen from a page at a time, turned with left and right or the page buttons
-- (destination_choice, fishing_bait, save_slots). The document holds a row per item of a page,
-- <id>-1 to <id>-<size>, and the page buttons previous and next with the page line page. It links
-- this script and keeps the list paged_list.new(size, count) gives, count being a function that
-- returns how many items there are; the items are numbered from 0.

paged_list = {}

local List = {}
List.__index = List

function paged_list.new(size, count)
  return setmetatable({ size = size, count = count, page = 1 }, List)
end

function List:pages()
  return math.max(1, math.ceil(self.count() / self.size))
end

-- The item of a row of the current page, or nil when the row is empty.
function List:item_of(row)
  local item = (self.page - 1) * self.size + row - 1
  if item < self.count() then
    return item
  end
  return nil
end

-- Turns step pages, going round past either end.
function List:turn(step)
  self.page = ((self.page - 1 + step) % self:pages()) + 1
end

-- Hides the empty rows; draw(element, item, row) fills each other one.
function List:draw_rows(document, id, draw)
  for row = 1, self.size do
    local item = self:item_of(row)
    local element = document:get(id .. "-" .. row)
    element:set_class("hidden", item == nil)
    if item ~= nil then
      draw(element, item, row)
    end
  end
end

-- The page buttons and the page line show only when there are several pages.
function List:draw_turns(document)
  local several = self:pages() > 1
  document:get("previous"):set_class("hidden", not several)
  document:get("next"):set_class("hidden", not several)
  document:get("page"):set_class("hidden", not several)
  document:get("page"):set_text(t("exploration.page", { page = self.page, pages = self:pages() }))
end

-- The page step left or right turn, 0 for another action or a single page.
function List:turn_step(action)
  if (action == "left" or action == "right") and self:pages() > 1 then
    return action == "left" and -1 or 1
  end
  return 0
end

-- The actions of a list with a way out: cancel and menu call leave(), left and right turn the page
-- with turn(step). Whether the action was one of them.
function List:act(action, leave, turn)
  if action == "cancel" or action == "menu" then
    leave()
    return true
  end
  local step = self:turn_step(action)
  if step ~= 0 then
    turn(step)
  end
  return step ~= 0
end
