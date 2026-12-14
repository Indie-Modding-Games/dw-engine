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
    "language-10",
    "language-11",
    "language-12",
    "language-13",
    "language-14",
    "language-15",
    "language-16",
    "language-17",
    "language-18",
    "language-19",
    "language-20",
    "language-21",
    "language-22",
    "language-23",
    "language-24",
    "language-25",
    "language-26",
    "language-27",
    "language-28",
    "language-29",
    "language-done",
  },
}

local language = main_menu_language
local rows = #language.entries - 1
local CompactLanguageRows = 6
local DenseLanguageRows = 9
local SingleColumnRows = 11
language.columns = 1
language.pages = 1
language.page = 1

local function per_page()
  return SingleColumnRows * language.columns
end

local function page_of(row)
  return math.ceil(row / per_page())
end

-- The columns and pages for the languages offered; their count, at most the rows.
local function measure()
  local count = math.min(#ui.languages(), rows)
  language.columns = count > SingleColumnRows and 2 or 1
  language.pages = math.max(1, math.ceil(count / per_page()))
  return count
end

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
    button:set_class("hidden", code == nil or not shown or page_of(row) ~= language.page)
    local name = code ~= nil and ui.upper(native_name(code), code) or ""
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
  document:get("language-pages"):set_class("hidden", not shown or language.pages < 2)
  document:get("language-page"):set_text(string.format("%d/%d", language.page, language.pages))
end

-- The box in the middle of the screen: its heading and START (180dp with its padding) and a row of
-- 60dp per language, 420dp at least (the skin's min-height). More than six languages take compact
-- rows of 42dp and more than nine dense rows of 36dp (structure.rcss), so that eleven still fit the
-- screen; more than eleven go in two columns, read across, and those rows count per column. More
-- than twenty-two go on pages of twenty-two, with a line of 40dp to turn them.
function language.lay_out(document)
  local count = measure()
  language.page = math.min(language.page, language.pages)
  local column_rows = math.ceil(math.min(count, per_page()) / language.columns)
  local compact = column_rows > CompactLanguageRows
  local dense = column_rows > DenseLanguageRows
  local row = dense and 36 or (compact and 42 or 60)
  local height = math.max(420, 180 + row * column_rows + (language.pages > 1 and 40 or 0))
  local box = document:get("language-box")
  box:set_class("compact", compact)
  box:set_class("dense", dense)
  box:set_class("columns", language.columns > 1)
  box:set_property("top", string.format("%ddp", math.floor((720 - height) / 2)))
end

-- Shows another page of the box.
local function turn(document, page)
  language.page = page
  language.refresh(document, true)
end

-- Where up, down, left and right go from the shown entry at index (the entries, then the last one,
-- START, below them) in a grid of this many columns: a row down or up (START from the last row, the
-- last row from START), a column across; nil for no move. One column is a plain list.
function language.target(index, shown, action, columns)
  if index == nil then
    return 1
  end
  if action == "up" then
    return index == shown and math.max(1, shown - 1) or (index > columns and index - columns or nil)
  end
  if action == "down" then
    return index < shown and math.min(shown, index + columns) or nil
  end
  if columns == 1 or index >= shown then
    return nil
  end
  local column = (index - 1) % columns
  if action == "left" then
    return column > 0 and index - 1 or nil
  end
  return (column < columns - 1 and index + 1 < shown) and index + 1 or nil
end

-- The row of the language in use, the first when it is not offered; the box opens on its page.
function language.current_row()
  local current = ui.setting("language")
  local count = measure()
  for index, code in ipairs(ui.languages()) do
    if code == current and index <= count then
      language.page = page_of(index)
      return "language-" .. index
    end
  end
  language.page = 1
  return "language-1"
end

-- Left from the first column and right from the last go to the same row of the page before or
-- after (the last language when that page is shorter); nil for no move.
local function across_pages(index, count, action)
  local column = (index - 1) % language.columns
  if action == "left" and page_of(index) > 1 then
    return index - per_page() + language.columns - 1
  end
  if action == "right" and page_of(index) < language.pages then
    return math.min(count, index + per_page() - column)
  end
  return nil
end

-- A step through every language, page after page, then START: the page turns with the cursor.
-- False when the cursor did not move.
function language.step(document, action)
  local count = math.min(#ui.languages(), rows)
  local ids = {}
  for row = 1, count do
    ids[row] = "language-" .. row
  end
  table.insert(ids, "language-done")
  local current = nil
  for index, id in ipairs(ids) do
    if document:get(id):has_focus() then
      current = index
    end
  end
  local next = language.target(current, #ids, action, language.columns)
  local sideways = action == "left" or action == "right"
  if next == nil and current ~= nil and current <= count and sideways then
    next = across_pages(current, count, action)
  end
  if next == nil or next == current then
    return false
  end
  if next <= count and page_of(next) ~= language.page then
    turn(document, page_of(next))
  end
  document:get(ids[next]):focus()
  return true
end

-- The arrows beside the page number, for the pointer: the page before or after, on its first row.
function language_page(document, step)
  local page = math.max(1, math.min(language.pages, language.page + step))
  if page ~= language.page then
    turn(document, page)
    document:get("language-" .. ((page - 1) * per_page() + 1)):focus()
  end
end

-- The language of a row, nil for none.
function language.at(row)
  return ui.languages()[tonumber(row)]
end
