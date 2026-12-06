-- What the online screens share (online_hub, online_rooms, online_room, online_status,
-- online_profile): their texts, their boxes shown and hidden, the room a name has and the redraw
-- when the UI API's online state changes. A document that uses it links this script before its
-- logic.lua.

online_screen = {}

-- A text key's text with its {name} placeholders filled from values.
function online_screen.say(key, values)
  return (
    string.gsub(t(key), "{([%w_]+)}", function(name)
      local value = values and values[name]
      return value ~= nil and tostring(value) or ""
    end)
  )
end

function online_screen.show(document, id, visible)
  document:get(id):set_class("hidden", not visible)
end

-- The room a name has: the width of the column round it, once laid out (common/fit_text.lua).
function online_screen.column_width(column)
  return function()
    local _, _, width = column:rect()
    return width
  end
end

-- Calls refresh(document) on each online.changed while the document is shown.
function online_screen.refresh_on_change(refresh)
  hooks.on("online.changed", function(_, document)
    if ui.is_visible(document_name) then
      refresh(document)
    end
  end)
end

-- Each tick: the names squeezed into their room (common/fit_text.lua) and the frame of id fitted to
-- the window (common/screen_fit.lua).
function online_screen.tick(document, id)
  fit_text.tick()
  screen_fit.apply(document, document:get(id))
end
