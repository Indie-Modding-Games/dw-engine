-- The texts the title screen's slot list writes about a save (logic.lua): the game publishes each
-- entry's fields as save.slot.<entry>.<field> settings.

local function field(entry, name)
  return ui.setting("save.slot." .. entry .. "." .. name) or ""
end

-- A name the packs know by its key, else its ID.
local function named(entry, name)
  local key = field(entry, name .. "_key")
  return key ~= "" and t(key) or field(entry, name)
end

-- The save's game mode by its name; one no installed pack has is an unknown variant, not its id.
-- A randomized run adds its run code.
local function mode_name(entry)
  local name = named(entry, "mode")
  if field(entry, "mode_key") == "" and field(entry, "mode") ~= "" then
    name = t("modes.unknown_name")
  end
  local code = field(entry, "randomizer")
  if code ~= "" then
    local run = t("new_game_randomizer.slot", { code = code })
    name = name ~= "" and (name .. " · " .. run) or run
  end
  return name
end

-- The partner's own name and its species (main_menu.c: drawMainMenuStrings), or the species.
local function partner_of(entry)
  local species = named(entry, "species")
  local nickname = field(entry, "nickname")
  if nickname == "" or nickname == species then
    return species
  end
  return nickname .. " (" .. species .. ")"
end

local function played(entry)
  local seconds = math.floor(tonumber(field(entry, "play_seconds")) or 0)
  return string.format("%d:%02d", seconds // 3600, (seconds // 60) % 60)
end

local function label_of(entry)
  local number = math.floor(tonumber(field(entry, "number")) or 0)
  local kind = field(entry, "kind") == "autosave" and "save.slots.autosave" or "save.slots.slot"
  local parts = { t(kind, { number = number }) }
  local state = field(entry, "state")
  if state == "saved" then
    for _, part in ipairs({
      partner_of(entry),
      named(entry, "map"),
      played(entry),
      field(entry, "updated"),
      mode_name(entry),
    }) do
      if part ~= "" then
        table.insert(parts, part)
      end
    end
  else
    table.insert(parts, t("save.slots." .. state, { pack = field(entry, "pack") }))
  end
  return table.concat(parts, " · ")
end

-- The detail lines of a row with a save (one of logic.lua's rows): its partner, mode and place,
-- or what the slot is; `boxed` when the row's box names an old autosave already.
local function entry_lines(row, boxed)
  local state = field(row.entry, "state")
  if state == "empty" then
    return { t("save.slots.empty"), "" }
  elseif state ~= "saved" then
    return { t("save.slots." .. state, { pack = field(row.entry, "pack") }), "" }
  end
  local parts = {}
  local place = { named(row.entry, "map"), played(row.entry), field(row.entry, "updated") }
  for _, part in ipairs(place) do
    if part ~= "" then
      table.insert(parts, part)
    end
  end
  local lines = { partner_of(row.entry), table.concat(parts, "  ") }
  local variant = mode_name(row.entry)
  if variant ~= "" then
    lines[1] = lines[1] .. "  -  " .. variant
  end
  -- An old autosave's short row label ("CONTINUE OLD 1") is named in full here; its box names it.
  if row.kind == "autosave" and not boxed then
    lines[1] = t("save.slots.autosave", { number = row.number }) .. "  " .. lines[1]
  end
  return lines
end

slot_texts = {
  field = field,
  named = named,
  mode_name = mode_name,
  partner_of = partner_of,
  played = played,
  label_of = label_of,
  entry_lines = entry_lines,
}
