-- The money box the story opens over its talk (script_common.c: createShopBitsBox, tickShopBitsBox,
-- renderShopBitsBox). The game (apps/game/src/money_box_screen.cpp) publishes money_box.bits_key
-- (the keeper's "Bits" line) and money_box.money (the money when the story wrote it), and counts
-- up money_box.revision; the box takes no input.

local function refresh(document)
  local money = game_menu.number("money_box.money")
  game_menu.draw_bits(document, money, ui.setting("money_box.bits_key") or "")
end

function on_show(document)
  refresh(document)
end

function on_language(document)
  refresh(document)
end

function on_setting(document, name)
  if name == "money_box.revision" then
    refresh(document)
  end
end
