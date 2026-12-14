-- The care alerts in the partner's bubble (care_bubbles, an improvement;
-- apps/docs/guides/quality-of-life.md), drawn on the bubble's need icons.

hud_alerts = {}

-- A care alert on a bubble icon: the class "alert" and the alert's id, the item icon it carries
-- (#field-partner-bubble-alert-<i>), or the mark "!" without one.
function hud_alerts.draw(document, icon, index, alert)
  for id in pairs(hud.bubble_alerts) do
    icon:set_class(id, alert ~= nil and alert.id == id)
  end
  icon:set_class("alert", alert ~= nil)
  local image = document:get("field-partner-bubble-alert-" .. index)
  local has_image = alert ~= nil and alert.icon ~= ""
  if has_image then
    image:set_attribute("src", alert.icon)
    image:set_attribute("rect", alert.icon_rect)
  end
  image:set_class("hidden", not has_image)
  document:get("field-partner-bubble-mark-" .. index):set_class("hidden", alert == nil or has_image)
end
