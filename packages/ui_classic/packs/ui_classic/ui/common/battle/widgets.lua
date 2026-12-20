-- What the battle and the versus HUD draw alike (ui/battle, ui/versus): a painter that sets a
-- property, class or text only when it changes, the banner's pieces, the HUD's digits, the strip's
-- frame pieces and the finisher's word.

battle_widgets = {}

-- The setters of a painter, over its lookup and what it kept.
local function add_setters(painter)
  function painter.set_property(document, id, property, value)
    if painter.changed(id .. " " .. property, value) then
      painter.lookup(document, id):set_property(property, value)
    end
  end

  function painter.set_class(document, id, class, on)
    if painter.changed(id .. " ." .. class, on) then
      painter.lookup(document, id):set_class(class, on)
    end
  end

  -- Returns whether the text changed.
  function painter.set_text(document, id, value)
    if not painter.changed(id .. " text", value) then
      return false
    end
    painter.lookup(document, id):set_text(value)
    return true
  end

  -- A command's icon class, or "no-icon"; an image (a pack's added specialty) draws over it.
  function painter.set_icon(document, id, icon, image)
    local element = painter.lookup(document, id)
    element:set_class("no-icon", icon == "")
    painter.swap_class(document, id, "icon", icon ~= "" and ("icon-" .. icon) or nil)
    if not painter.changed(id .. " image", image or "") then
      return
    end
    if (image or "") ~= "" then
      element:set_property("decorator", "image(" .. image .. " scale-none center center)")
    else
      element:remove_property("decorator")
    end
  end

  -- Puts one class of a set on an element and takes the set's others off.
  function painter.swap_class(document, id, set, class)
    local key = id .. " set " .. set
    local old = painter.kept(key)
    if not painter.changed(key, class) then
      return
    end
    if old ~= nil then
      painter.lookup(document, id):set_class(old, false)
    end
    if class ~= nil then
      painter.lookup(document, id):set_class(class, true)
    end
  end
end

-- A painter for one document. Elements are looked up once: a lookup walks the whole document, and
-- the opening moves over a hundred banner pieces each frame. What was set is kept by "id property",
-- "id .class", "id text" and "id set name": setting a property parses its value again even when it
-- is the same. The banner's pieces keep what each one shows (draw_banner).
function battle_widgets.painter()
  local painter = {}
  local elements = {}
  local applied = {}

  local function forget()
    applied = {}
    painter.pieces = { shown = {}, size = {}, texture = {}, trail = {} }
  end
  forget()

  function painter.lookup(document, id)
    local found = elements[id]
    if found == nil or not found:valid() then
      if found ~= nil then
        -- The document was loaded again (hot reload): none of what was set holds.
        forget()
      end
      found = document:get(id)
      elements[id] = found
    end
    return found
  end

  function painter.kept(key)
    return applied[key]
  end

  -- Keeps a value under a key: true when it is not the one kept already.
  function painter.changed(key, value)
    if applied[key] == value then
      return false
    end
    applied[key] = value
    return true
  end

  function painter.forget(key)
    applied[key] = nil
  end

  add_setters(painter)
  return painter
end

-- One digit of the HUD's numbers: hidden for "", else its sprite class d-<digit> and the digit as
-- text for the skins that draw text.
function battle_widgets.draw_digit(painter, document, id, digit)
  painter.set_class(document, id, "hidden", digit == "")
  for glyph = 0, 9 do
    painter.set_class(document, id, "d-" .. glyph, digit == tostring(glyph))
  end
  if digit ~= "" then
    painter.set_text(document, id, digit)
  end
end

-- The strip's frame behind the icons, one piece per command (command_menu.c, vs_hud.c): the left
-- end, the middle pieces in turn, and the right end that matches the last middle one.
function battle_widgets.frame_kind(index, count)
  if index == 0 then
    return "frame-left"
  end
  if index == count - 1 then
    return count % 2 == 1 and "frame-right-odd" or "frame-right-even"
  end
  return index % 2 == 1 and "frame-odd" or "frame-even"
end

-- The finisher's word in the player's language, lit letter by gauge mark (where the original's
-- English picture is not used): its lit part and the rest.
function battle_widgets.finisher_word(lit_marks, marks)
  local word = t("battle.finisher_word")
  local letters = utf8.len(word) or #word
  local shown = math.floor(letters * lit_marks / marks)
  local stop = utf8.offset(word, shown + 1) or (#word + 1)
  return string.sub(word, 1, stop - 1), string.sub(word, stop)
end

-- The banner's pieces (battle.intro().pieces) are in the original's pixels, 3dp each: x, y, width,
-- height, texture, trail and 1 for a trail on the left.

local function hide_piece(painter, document, index)
  if painter.pieces.shown[index] == false then
    return
  end
  painter.pieces.shown[index] = false
  painter.set_class(document, "bp-" .. index, "hidden", true)
  painter.set_class(document, "bs-" .. index, "hidden", true)
end

local function size_piece(painter, index, piece, block, shadow)
  local size = piece.width .. " " .. piece.height
  if painter.pieces.size[index] == size then
    return
  end
  painter.pieces.size[index] = size
  for _, element in ipairs({ block, shadow }) do
    element:set_property("width", (piece.width * 3) .. "dp")
    element:set_property("height", (piece.height * 3) .. "dp")
  end
end

local function trail_piece(painter, document, index, piece)
  local trail_key = piece.trail .. " " .. piece.left .. " " .. piece.width
  if painter.pieces.trail[index] == trail_key then
    return
  end
  painter.pieces.trail[index] = trail_key
  local trail_element = painter.lookup(document, "bt-" .. index)
  local length = piece.trail * 3
  trail_element:set_class("hidden", length <= 0)
  trail_element:set_class("left", piece.left == 1)
  if length > 0 then
    trail_element:set_property("width", length .. "dp")
    trail_element:set_property("left", (piece.left == 1 and -length or piece.width * 3) .. "dp")
  end
end

-- A piece moves by its transform, not by left and top: the banner's hundred and more pieces fly in
-- each frame and a transform leaves the document's layout as it was. Only the transforms change
-- while a piece flies: its size, texture and trail are set again only when they change.
local function draw_piece(painter, document, index, piece)
  local block = painter.lookup(document, "bp-" .. index)
  local shadow = painter.lookup(document, "bs-" .. index)
  if not painter.pieces.shown[index] then
    painter.set_class(document, "bp-" .. index, "hidden", false)
    painter.set_class(document, "bs-" .. index, "hidden", false)
  end
  size_piece(painter, index, piece, block, shadow)
  local x, y = piece.x * 3, piece.y * 3
  block:set_property("transform", "translate(" .. x .. "dp, " .. y .. "dp)")
  -- The shadow lies 2 pixels down and right (battle_hud.c: BTL_renderBattleStartText).
  shadow:set_property("transform", "translate(" .. (x + 6) .. "dp, " .. (y + 6) .. "dp)")
  if painter.pieces.texture[index] ~= piece.texture then
    painter.pieces.texture[index] = piece.texture
    for shown = 0, 2 do
      block:set_class("texture-" .. shown, piece.texture == shown)
    end
  end
  trail_piece(painter, document, index, piece)
end

-- Only the pieces whose numbers changed since the last draw are touched: once gathered, the banner
-- stands still until it bursts. The pieces past `max_pieces` and those gone are hidden.
function battle_widgets.draw_banner(painter, document, pieces, max_pieces)
  local index = 0
  for _, piece in ipairs(pieces) do
    if index >= max_pieces then
      break
    end
    if painter.pieces.shown[index] ~= piece.key then
      draw_piece(painter, document, index, piece)
      painter.pieces.shown[index] = piece.key
    end
    index = index + 1
  end
  for rest = index, max_pieces - 1 do
    hide_piece(painter, document, rest)
  end
end
