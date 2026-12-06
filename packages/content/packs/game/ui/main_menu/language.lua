-- The original layout's language box (the "language" view): one row per language the packs offer,
-- each named in its own language, with its flag when it has one.

main_menu_language = {
  entries = {
    "language-1",
    "language-2",
    "language-3",
    "language-4",
    "language-5",
    "language-6",
    "language-7",
    "language-8",
    "language-9",
    "language-done",
  },
}

local language = main_menu_language
local rows = #language.entries - 1
local CompactLanguageRows = 6

-- A language's name in that language (language.native.<code>, the same in every language's
-- texts), else its code.
local function native_name(code)
  local key = "language.native." .. code
  local name = t(key)
  return (name ~= "" and name ~= key) and name or string.upper(code)
end

-- The rows' names and flags; the rows show only while the box does.
function language.refresh(document, shown)
  local languages = ui.languages()
  for row = 1, rows do
    local button = document:get("language-" .. row)
    local code = languages[row]
    button:set_class("hidden", code == nil or not shown)
    local name = code ~= nil and ui.upper(native_name(code)) or ""
    document:get("language-name-" .. row):set_text(name)
    -- The language's flag (language.flag.<code>, an image's asset id), when it has one.
    local flag = code ~= nil and t("language.flag." .. code) or ""
    local has_flag = flag ~= "" and flag ~= "language.flag." .. code
    local image = document:get("language-flag-" .. row)
    image:set_class("hidden", not has_flag)
    if has_flag then
      image:set_attribute("src", "/" .. flag)
    end
  end
end

-- The box in the middle of the screen: its heading and START (180dp with its padding) and a row of
-- 60dp per language, 420dp at least (the skin's min-height). More than six languages take compact
-- rows of 42dp (structure.rcss), so that nine still fit the screen.
function language.lay_out(document)
  local shown_rows = math.min(#ui.languages(), rows)
  local compact = shown_rows > CompactLanguageRows
  local height = math.max(420, 180 + (compact and 42 or 60) * shown_rows)
  local box = document:get("language-box")
  box:set_class("compact", compact)
  box:set_property("top", string.format("%ddp", math.floor((720 - height) / 2)))
end

-- The row of the language in use, the first when it is not offered.
function language.current_row()
  local current = ui.setting("language")
  for index, code in ipairs(ui.languages()) do
    if code == current then
      return "language-" .. index
    end
  end
  return "language-1"
end

-- The language of a row, nil for none.
function language.at(row)
  return ui.languages()[tonumber(row)]
end
