-- Free exploration's chooser: the places the scripts of the cell the player stepped on lead to,
-- whatever the story (apps/docs/architecture/script-warps.md). The game publishes them as settings
-- (exploration_places, the count; exploration_story, the place the story takes now, from 0, or -1;
-- exploration_place_name.<n> and exploration_place_map.<n>, from 0) and shows this document; it
-- sends choose_destination with the place, from 0, or stay_here. Pages of eight places, turned with
-- left and right or the page buttons.

local PageSize = 8

local function count()
  return math.floor(ui.setting("exploration_places") or 0)
end

local places = paged_list.new(PageSize, count)

-- A place's name: its map's, or the map id when the map has none.
local function name_of(place)
  local key = ui.setting("exploration_place_name." .. place) or ""
  local map = ui.setting("exploration_place_map." .. place) or ""
  return key ~= "" and t(key) or map, map
end

-- Whether another place of the list has the same name (several maps share one).
local function name_shared(place, name)
  for other = 0, count() - 1 do
    if other ~= place and name_of(other) == name then
      return true
    end
  end
  return false
end

-- A place's label, and apart the story mark when the story goes on there (empty otherwise). The
-- map id follows the name only when two places share it.
local function label_of(place)
  local name, map = name_of(place)
  local story = ""
  if place == math.floor(ui.setting("exploration_story") or -1) then
    story = " · " .. t("exploration.story")
  end
  if name ~= map and name_shared(place, name) then
    return t("exploration.place", { name = name, map = map }), story
  end
  return name, story
end

local function refresh(document)
  places:draw_rows(document, "place", function(_entry, place, slot)
    local label, story = label_of(place)
    document:get("place-" .. slot .. "-name"):set_text(label)
    document:get("place-" .. slot .. "-story"):set_text(story)
  end)
  places:draw_turns(document)
  -- The prompts name the keys of the device in use.
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
end

function choose(slot)
  local place = places:item_of(slot)
  if place ~= nil then
    ui.send(commands.ChooseDestination, place)
  end
end

function stay()
  ui.send(commands.StayHere, true)
end

function turn(document, step)
  places:turn(step)
  refresh(document)
  document:get("place-1"):focus()
end

function on_show(document)
  -- The page of the story's place (the first one when the story takes none), with the focus on
  -- staying: confirming without looking never changes the map.
  local story = math.floor(ui.setting("exploration_story") or -1)
  places.page = story >= 0 and math.floor(story / PageSize) + 1 or 1
  refresh(document)
  document:get("stay"):focus()
end

function on_setting(document, _name)
  refresh(document)
end

function on_language(document)
  refresh(document)
end

function on_device(document)
  refresh(document)
end

-- Cancel and menu stay on the cell; left and right turn the page.
function on_action(document, action)
  return places:act(action, stay, function(step)
    turn(document, step)
  end)
end
