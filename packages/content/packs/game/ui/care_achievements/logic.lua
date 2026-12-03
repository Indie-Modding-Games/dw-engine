-- The carer's achievements (the carer namespace of the UI API): the level, the player's
-- achievements, the partner's of its current life and the ones earlier partners kept. Opened from
-- the partner page (its "Achievements" key); cancel or the menu key closes it.

-- Fixed rows: eight for the player, two for the partner, and the last eight kept by earlier
-- partners.
local SLOTS = { player = 8, partner = 2, legacy = 8 }

local function fill(document, id, name, state, description, held)
  local row = document:get(id)
  row:set_class("hidden", false)
  row:set_class("held", held)
  row:set_class("locked", not held)
  document:get(id .. "-name"):set_text(name)
  document:get(id .. "-state"):set_text(state)
  if description ~= nil then
    document:get(id .. "-desc"):set_text(description)
  end
end

local function hide_from(document, prefix, first)
  for index = first, SLOTS[prefix] - 1 do
    document:get(prefix .. "-" .. index):set_class("hidden", true)
  end
end

local function draw(document)
  local state = carer.state()
  if state ~= nil then
    document:get("level-name"):set_text(t(state.level_key))
    document:get("level-score"):set_text(t("poop_care.bar.score", { score = state.score }))
    document:get("bar-fill"):set_property("width", string.format("%d%%", state.progress))
    document:get("level-next"):set_text(
      state.next >= 0 and t("poop_care.bar.next", { next = state.next }) or t("poop_care.bar.top")
    )
  end
  local used = { player = 0, partner = 0 }
  for _, entry in ipairs(carer.achievements()) do
    local prefix = entry.partner and "partner" or "player"
    if used[prefix] < SLOTS[prefix] then
      fill(
        document,
        prefix .. "-" .. used[prefix],
        t(entry.name_key),
        entry.held and t("poop_care.screen.held") or t("poop_care.screen.locked"),
        t(entry.description_key),
        entry.held
      )
      used[prefix] = used[prefix] + 1
    end
  end
  hide_from(document, "player", used.player)
  hide_from(document, "partner", used.partner)
  local legacy = carer.legacy()
  local first = math.max(1, #legacy - SLOTS.legacy + 1)
  local shown = 0
  for index = first, #legacy do
    local entry = legacy[index]
    fill(
      document,
      "legacy-" .. shown,
      t("poop_care.screen.legacy_row", {
        species = t(entry.species_key),
        life = entry.life,
        name = t(entry.name_key),
      }),
      "",
      nil,
      true
    )
    shown = shown + 1
  end
  hide_from(document, "legacy", shown)
  document:get("legacy-none"):set_class("hidden", shown > 0)
  document:get("back-key"):set_prompt("cancel", true)
end

function on_show(document)
  draw(document)
end

function on_setting(document, name)
  if name == "poop_care.revision" then
    draw(document)
  end
end

function on_language(document)
  draw(document)
end

function on_device(document)
  document:get("back-key"):set_prompt("cancel", true)
end

function on_action(_document, action)
  if action == "cancel" or action == "menu" then
    ui.hide(document_name)
    return true
  end
  return true
end
