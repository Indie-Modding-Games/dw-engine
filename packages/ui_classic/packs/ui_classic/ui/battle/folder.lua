-- A Folder battle's panel (battle.folder()): the stance's bar, the message, the active move and its
-- target, the steps of the move under way and the queued moves.

battle_folder = {}

local painter = battle_state.painter
local lookup, set_class, set_property = painter.lookup, painter.set_class, painter.set_property
local text = battle_state.text

local folder_steps = { "processing", "positioning", "preparing", "executing", "recovering" }

local function foe_name(key, tag)
  local name = text(key)
  if name ~= "" and tag ~= nil and tag ~= "" then
    name = name .. " " .. tag
  end
  return name
end

local function notice_text(notice)
  local said = text(notice.key)
  local replaced = notice.key == "battle.folder.end.replaced" and notice.by_key ~= ""
  if replaced then
    said = t("battle.folder.end.replaced_by", { move = text(notice.by_key) })
  end
  if notice.move_key ~= "" and not replaced then
    said = text(notice.move_key) .. ": " .. said
  end
  if notice.reason_key ~= "" then
    said = said .. " (" .. text(notice.reason_key) .. ")"
  end
  return said
end

local function draw_stance(document, folder)
  set_property(
    document,
    "folder-bar-fill",
    "width",
    battle_state.percent(folder.bar, folder.bar_max) .. "%"
  )
  set_class(document, "folder-bar-fill", "broken", folder.broken)
  local stance = folder.stance ~= "" and text("battle.stance." .. folder.stance) or ""
  if folder.broken and stance ~= "" then
    stance = stance .. " · " .. text("battle.folder.forced")
    if folder.broken_seconds > 0 then
      stance = stance .. " " .. t("battle.folder.seconds", { seconds = folder.broken_seconds })
    end
  elseif folder.stance_delay_seconds > 0 and stance ~= "" then
    stance = stance
      .. " · "
      .. t("battle.folder.seconds", { seconds = folder.stance_delay_seconds })
  end
  painter.set_text(document, "folder-stance", stance)
  set_class(document, "folder-stance", "forced", folder.broken)
end

local function draw_message(document, folder)
  local partner = battle_state.fighters[1]
  local status = partner ~= nil and partner.status_key ~= "" and text(partner.status_key) or ""
  local notice = folder.notice ~= nil and notice_text(folder.notice) or ""
  local message, kind = status, "status"
  if folder.broken then
    message, kind = text("battle.folder.broken"), "broken"
  elseif notice ~= "" then
    message, kind = notice, "notice"
  end
  -- The band above the panel carries it while there is something to say, and goes when there is
  -- not, so it never holds a row of its own for nothing.
  set_class(document, "folder-notice", "hidden", message == "")
  painter.set_text(document, "folder-message", message)
  for _, each in ipairs({ "broken", "notice", "status" }) do
    set_class(document, "folder-message", each, kind == each)
  end
end

local function active_text(folder)
  local target = foe_name(folder.target_key, folder.target_tag)
  local active = target ~= "" and (text("battle.folder.target") .. ": " .. target) or ""
  if folder.move_key ~= "" then
    active = text(folder.move_key)
    local foe = folder.active_tag ~= "" and folder.active_tag or text(folder.active_target_key)
    if foe ~= "" then
      active = active .. " > " .. foe
    end
  end
  return active
end

-- A long target is drawn narrower rather than losing its letter at the plate's edge; the queue's
-- chips share the row when they wait, so the active text keeps clear of them too.
local function draw_active(document, folder)
  local active = active_text(folder)
  local alone = folder.phase == ""
  set_class(document, "folder-active", "alone", alone)
  if painter.set_text(document, "folder-active-text", active) then
    local room = function()
      local _, _, row = lookup(document, "folder-order"):rect()
      local _, _, chips = lookup(document, "folder-queue"):rect()
      return row * (alone and 1 or 0.56) - (chips > 0 and chips or 0)
    end
    fit_text.fit(
      lookup(document, "folder-active"),
      { lookup(document, "folder-active-text") },
      room
    )
  end
  set_class(document, "folder-phase", "hidden", alone)
end

local function draw_steps(document, folder)
  local now = 0
  for index, name in ipairs(folder_steps) do
    if name == folder.phase then
      now = index
    end
  end
  for index = 1, #folder_steps do
    local id = "folder-step-" .. (index - 1)
    set_class(document, id, "done", index < now)
    set_class(document, id, "now", index == now)
  end
end

local function chip_text(folder, index, key)
  local foe = folder.queue_tags[index] or ""
  if foe == "" then
    local other = folder.queue_targets[index] or ""
    foe = other ~= folder.target_key and text(other) or ""
  end
  local chip = index .. " " .. text(key)
  if foe ~= "" then
    chip = chip .. " > " .. foe
  end
  return chip
end

local function draw_queue(document, folder)
  for index = 1, 2 do
    local id = "folder-chip-" .. (index - 1)
    local key = folder.queue[index]
    set_class(document, id, "hidden", key == nil)
    if key ~= nil then
      painter.set_text(document, id, chip_text(folder, index, key))
    end
  end
end

function battle_folder.draw(document)
  local folder = battle_state.folder
  set_class(document, "folder-panel", "hidden", not folder.active)
  lookup(document, "fight"):set_class("folder", folder.active)
  if not folder.active then
    return
  end
  draw_stance(document, folder)
  draw_message(document, folder)
  draw_active(document, folder)
  draw_steps(document, folder)
  set_class(document, "folder-lock", "locked", folder.committed)
  draw_queue(document, folder)
end
