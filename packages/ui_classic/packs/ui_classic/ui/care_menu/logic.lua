-- The care menu (care_menu, an improvement; apps/docs/guides/quality-of-life.md): the partner's
-- needs now as the game ranks them (partner.care), the most urgent first. Confirm on a row that an
-- item answers opens the bag on those items; on a scold that would count, scolds; on the others it
-- only explains. Cancel or the menu key closes it.

local RowCount = 9

local function rows()
  return partner.care().rows
end

local function draw(document)
  local list = rows()
  for index = 0, RowCount - 1 do
    local row = list[index + 1]
    local element = document:get("row-" .. index)
    element:set_class("hidden", row == nil)
    if row ~= nil then
      element:set_class("urgent", row.urgent)
      element:set_class("idle", row.filter == "" and row.need ~= "scold")
      document:get("row-" .. index .. "-need"):set_text(t("care_menu.need." .. row.need))
      document:get("row-" .. index .. "-mark"):set_text(row.urgent and t("care_menu.urgent") or "")
      document:get("row-" .. index .. "-help"):set_text(t("care_menu.help." .. row.need))
    end
  end
  document:get("empty"):set_class("hidden", #list > 0)
  document:get("prompt-confirm"):set_prompt("confirm")
  document:get("prompt-cancel"):set_prompt("cancel")
end

local function focus_first(document)
  if #rows() > 0 then
    document:get("row-0"):focus()
  end
end

function act(index)
  local row = rows()[index + 1]
  if row == nil then
    return
  end
  if row.filter ~= "" then
    ui.hide(document_name)
    ui.send(commands.OpenPartnerMenu, "shortcut:items:" .. row.filter)
  elseif row.need == "scold" then
    ui.hide(document_name)
    partner.scold()
  end
end

function on_show(document)
  draw(document)
  focus_first(document)
end

function on_setting(document, name)
  if name == "hud.revision" then
    draw(document)
  end
end

function on_language(document)
  draw(document)
end

function on_device(document)
  draw(document)
end

function on_action(_document, action)
  if action == "cancel" or action == "menu" then
    ui.hide(document_name)
    return true
  end
  return false
end
