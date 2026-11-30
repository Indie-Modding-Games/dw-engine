-- The Android DS panel's settings (opened from the digibuddy home): the Select menu and the
-- developer menu. Closing it goes back to the home.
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
