screen_fit = {}

local margin_dp = 6
local box_max_scale = 1
local panel_max_scale = 8
local panel_cover_width_share = 0.5
local panel_cover_height_share = 0.9
local scale_tolerance = 0.001
local shift_tolerance_dp = 0.05
local panel_attribute = "data-panel"
local panel_flag = "1"
local transform_attribute = "data-transform"
local fitted_transform = "translate(%.1fdp, %.1fdp) scale(%.4f)"

function screen_fit.fit(window_width, window_height, left, top, width, height, cap, cover)
  if window_width <= 0 or window_height <= 0 or width <= 0 or height <= 0 then
    return 1, 0, 0
  end
  local room_width = window_width - 2 * margin_dp
  local room_height = window_height - 2 * margin_dp
  local scale = math.min(cap or box_max_scale, room_width / width, room_height / height)
  if cover ~= nil then
    scale = math.min(scale, math.max(cover[1] / width, cover[2] / height))
  end
  local function shift(start, size, room)
    local half = size * scale / 2
    local centre = start + size / 2
    local wanted = math.max(margin_dp + half, math.min(centre, margin_dp + room - half))
    return wanted - centre
  end
  return scale, shift(left, width, room_width), shift(top, height, room_height)
end

local function write(element, transform, origin)
  local key = transform .. "|" .. (origin or "")
  if element:attribute(transform_attribute) ~= key then
    element:set_attribute(transform_attribute, key)
    element:set_property("transform", transform)
    if origin ~= nil then
      element:set_property("transform-origin", origin)
    end
  end
end

local function fits(fit, dx, dy)
  return math.abs(fit - 1) < scale_tolerance
    and math.abs(dx) < shift_tolerance_dp
    and math.abs(dy) < shift_tolerance_dp
end

function screen_fit.in_panel(document)
  return document:attribute(panel_attribute) == panel_flag
end

local function fit_in_document(document, left, top, width, height)
  local _, _, window_width, window_height = document:rect()
  local cap, cover = nil, nil
  if screen_fit.in_panel(document) then
    cap = panel_max_scale
    cover = { window_width * panel_cover_width_share, window_height * panel_cover_height_share }
  end
  return screen_fit.fit(window_width, window_height, left, top, width, height, cap, cover)
end

function screen_fit.apply(document, box, scale)
  local fit, dx, dy = fit_in_document(document, box:rect())
  if fits(fit, dx, dy) then
    write(box, scale ~= nil and string.format("scale(%.3f)", scale) or "none")
  else
    write(box, string.format(fitted_transform, dx, dy, fit * (scale or 1)))
  end
end

function screen_fit.apply_around(document, element, left, top, width, height)
  local fit, dx, dy = fit_in_document(document, left, top, width, height)
  if fits(fit, dx, dy) then
    write(element, "none")
    return
  end
  local element_left, element_top = element:rect()
  write(
    element,
    string.format(fitted_transform, dx, dy, fit),
    string.format(
      "%.1fdp %.1fdp 0",
      left + width / 2 - element_left,
      top + height / 2 - element_top
    )
  )
end

function screen_fit.clear(element)
  write(element, "none")
end
