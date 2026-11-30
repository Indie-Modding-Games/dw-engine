function close()
  ui.hide("ds_settings")
end

function on_action(_document, action)
  if action == "cancel" then
    close()
    return true
  end
  return false
end
