-- The poop cleanup's HUD (apps/game/src/field_care.hpp; the carer namespace of the UI API). The
-- game publishes poop_care.prompt ("scoop", "throw" or empty) next to a pile or a bin, the bag and
-- the score (poop_care.bag, .capacity, .score, .level, .progress), the last points won or lost
-- (poop_care.popup, counted by poop_care.popup_revision) and one notice at a time
-- (poop_care.toast.key with .name, .thing and .number, shown while poop_care.toast.shown). The bag
-- and the bar show for a few seconds after the points change, and while the prompt is up; the bag
-- pops when a pile goes in, and the box hides with the field's panels (field.panels_shown), so a
-- message or a medal notice never sits under it. With no prompt up, an arrow around the player
-- points toward the next pile or bin (poop_care.hint, .hint_x, .hint_y, .hint_angle): #hint-arrow
-- turns, and a skin draws #hint-glyph pointing right.

local SHOW_SECONDS = 4
local POP_SECONDS = 0.35
local shown_for = 0
local popped_for = 0
local last_popup = nil
local last_bag = nil

local function prompt_key(kind)
  if kind == "scoop" then
    return "poop_care.prompt.scoop"
  elseif kind == "throw" then
    return "poop_care.prompt.throw"
  end
  return nil
end

local function draw_prompt(document)
  local state = carer.state()
  local key = state and prompt_key(state.prompt)
  local prompt = document:get("prompt")
  prompt:set_class("hidden", key == nil)
  local x, y = state and state.prompt_x or -1, state and state.prompt_y or -1
  local at_pile = x >= 0 and x <= 1 and y >= 0 and y <= 1
  prompt:set_class("at-pile", at_pile)
  if at_pile then
    prompt:set_property("left", string.format("%.3f%%", x * 100))
    prompt:set_property("top", string.format("%.3f%%", y * 100))
  else
    prompt:remove_property("left")
    prompt:remove_property("top")
  end
  if key ~= nil then
    document:get("prompt-key"):set_prompt("scoop", true)
    document:get("prompt-text"):set_text(t(key))
  end
end

local function draw_hint(document)
  local state = carer.state()
  local hint = document:get("hint")
  local kind = state and state.hint or ""
  local x, y = state and state.hint_x or -1, state and state.hint_y or -1
  local shown = kind ~= "" and x >= 0 and x <= 1 and y >= 0 and y <= 1
  hint:set_class("hidden", not shown)
  hint:set_class("to-bin", kind == "bin")
  if shown then
    hint:set_property("left", string.format("%.3f%%", x * 100))
    hint:set_property("top", string.format("%.3f%%", y * 100))
    document
      :get("hint-arrow")
      :set_property("transform", string.format("rotate(%ddeg)", state.hint_angle))
  end
end

local function pop_bag(document, state)
  if state ~= nil and last_bag ~= nil and state.bag > last_bag then
    popped_for = POP_SECONDS
    document:get("carer"):set_class("pop", true)
  end
  last_bag = state and state.bag or nil
end

local function draw_carer(document)
  local state = carer.state()
  local box = document:get("carer")
  if state == nil then
    box:set_class("hidden", true)
    return
  end
  document
    :get("bag-text")
    :set_text(t("poop_care.bag", { count = state.bag, capacity = state.capacity }))
  carer_level.draw(document, state)
  pop_bag(document, state)
  local waiting = shown_for <= 0 and state.prompt == ""
  box:set_class("hidden", not state.kit or not field.panels_shown() or waiting)
end

local function draw_popup(document)
  local state = carer.state()
  local popup = document:get("popup")
  if state == nil or state.popup == 0 then
    popup:set_class("hidden", true)
    return
  end
  popup:set_text(state.popup > 0 and ("+" .. state.popup) or tostring(state.popup))
  popup:set_class("lost", state.popup < 0)
  popup:set_class("hidden", false)
end

local function draw_toast(document)
  local toast = carer.notice()
  local box = document:get("toast")
  box:set_class("hidden", toast == nil)
  if toast == nil then
    return
  end
  local args = {
    name = toast.name_key ~= "" and t(toast.name_key) or "",
    thing = toast.thing_key ~= "" and t(toast.thing_key) or "",
    number = toast.number,
  }
  document:get("toast-text"):set_text(t(toast.key, args))
end

local function redraw(document)
  draw_prompt(document)
  draw_hint(document)
  draw_carer(document)
  draw_popup(document)
  draw_toast(document)
end

function on_show(document)
  redraw(document)
end

function on_setting(document, name)
  if name == "poop_care.popup_revision" then
    local state = carer.state()
    local revision = state and state.popup_revision
    if revision ~= last_popup then
      last_popup = revision
      shown_for = SHOW_SECONDS
      draw_popup(document)
    end
  elseif name == "poop_care.toast.revision" or name == "poop_care.toast.shown" then
    draw_toast(document)
  elseif string.find(name, "^poop_care%.prompt") then
    draw_prompt(document)
  elseif string.find(name, "^poop_care%.hint") then
    draw_hint(document)
    return
  end
  draw_carer(document)
end

function on_device(document)
  draw_prompt(document)
end

function on_language(document)
  redraw(document)
end

function on_tick(document, seconds)
  if popped_for > 0 then
    popped_for = popped_for - seconds
    if popped_for <= 0 then
      document:get("carer"):set_class("pop", false)
    end
  end
  if shown_for > 0 then
    shown_for = shown_for - seconds
    if shown_for <= 0 then
      document:get("popup"):set_class("hidden", true)
      draw_carer(document)
    end
  end
end
