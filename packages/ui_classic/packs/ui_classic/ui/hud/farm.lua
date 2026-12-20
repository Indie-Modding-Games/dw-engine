-- The farm bubble (farm_bubble, an improvement; apps/docs/guides/quality-of-life.md): a still
-- bubble with Meat over the meat farmer while a harvest waits, where the game places it.

hud_farm = {}

function hud_farm.draw(document)
  local bubble = field.farm_bubble()
  local element = document:get("field-farm-bubble")
  element:set_class("shown", bubble ~= nil)
  if bubble == nil then
    return
  end
  element:set_property("left", string.format("%.1f%%", bubble.x))
  element:set_property("top", string.format("%.1f%%", bubble.y))
  local icon = document:get("field-farm-bubble-icon")
  if bubble.icon ~= "" then
    icon:set_attribute("src", bubble.icon)
    icon:set_attribute("rect", bubble.icon_rect)
  end
  icon:set_class("hidden", bubble.icon == "")
end

hooks.on("field.farm", function(_, document)
  if ui.is_visible(document_name) then
    hud_farm.draw(document)
  end
end)
