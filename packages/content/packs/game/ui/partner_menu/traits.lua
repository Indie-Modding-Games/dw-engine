-- The traits page (apps/docs/architecture/rulesets.md, «Traits»): the partner's traits in force,
-- each with its name, description and the form it comes from. The page and its tab show only when
-- the ruleset has traits (partner.traits.on).

partner_traits = {}

local state = partner_state
local rows = 6

function partner_traits.on()
  return ui.setting("partner.traits.on") == true
end

-- A pack's text for the key, or the trait's id when no pack names it.
local function text_or(key, fallback)
  local text = state.text(key)
  if text == "" or text == key then
    return fallback
  end
  return text
end

function partner_traits.draw(document)
  local on = partner_traits.on()
  document:get("tab-traits"):set_class("hidden", not on)
  local count = on and state.number("partner.trait.count") or 0
  document:get("traits-empty"):set_class("hidden", count > 0)
  for index = 0, rows - 1 do
    local shown = index < count
    document:get("trait-row-" .. index):set_class("hidden", not shown)
    if shown then
      local base = "partner.trait." .. index .. "."
      local id = state.setting(base .. "id", "")
      local species = state.text(state.setting(base .. "species", ""))
      document:get("trait-name-" .. index):set_text(text_or(state.setting(base .. "name", ""), id))
      local desc = text_or(state.setting(base .. "description", ""), "")
      document:get("trait-desc-" .. index):set_text(desc)
      document
        :get("trait-from-" .. index)
        :set_text(species == "" and "" or t("partner_menu.traits.from", { species = species }))
    end
  end
end
