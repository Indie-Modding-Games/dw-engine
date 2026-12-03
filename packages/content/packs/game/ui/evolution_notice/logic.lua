-- The evolution notices (apps/game/src/evolution_notice.hpp): the game publishes whether the
-- prompt to hold cancel shows (evolution_notice.cancel) and how full the hold is
-- (evolution_notice.fill, 0 to 1), and whether the short-life warning shows
-- (evolution_notice.life).

local function refresh(document)
  local cancel = ui.setting("evolution_notice.cancel") == true
  document:get("cancel"):set_class("hidden", not cancel)
  if cancel then
    local fill = tonumber(ui.setting("evolution_notice.fill")) or 0
    document:get("cancel-fill"):set_property("width", math.floor(fill * 100 + 0.5) .. "%")
  end
  document:get("life"):set_class("hidden", ui.setting("evolution_notice.life") ~= true)
end

local function texts(document)
  document:get("cancel-key"):set_prompt("cancel")
  document:get("cancel-text"):set_text(t("evolution_notice.cancel"))
  document:get("life-text"):set_text(t("evolution_notice.life_short"))
end

function on_show(document)
  texts(document)
  refresh(document)
end

function on_setting(document, name)
  if string.sub(name, 1, 17) == "evolution_notice." then
    refresh(document)
  end
end

function on_language(document)
  texts(document)
end

function on_device(document)
  texts(document)
end
