-- The touch layout editor's bar (apps/docs/modules/engine/input_touch.md, «Layout editor»): the
-- game moves the control under the finger; these buttons size, split, reset and keep the layout.

function done()
  ui.send(commands.TouchLayoutDone)
end

function on_action(_document, action)
  if action == "cancel" or action == "confirm" then
    done()
    return true
  end
  return false
end
