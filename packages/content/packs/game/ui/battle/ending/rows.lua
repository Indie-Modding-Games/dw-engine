-- The end box's text as rows (battle_hud.c: BTL_initializeBattleEndText): each line's text, its
-- rows of one colour run each, joined in a wider look than the original's.

battle_end_rows = {
  -- The runs of one colour a row holds, and the colour of the names.
  runs = 5,
  yellow = 7,
}

local max_end_lines = 10
local end_white = 1

-- The marks of the original's text (battle_hud.c: '#C' colour, '#R' row, '#W' row and wait) as
-- t() fills them in: the colours the box uses, a row and a row that waits.
local mark_colour = "\31"
local mark_row = "\30"
local mark_wait = "\29"
local all_marks = mark_colour .. mark_row .. mark_wait
local end_marks = {
  ["color:1"] = mark_colour .. "1" .. mark_colour,
  ["color:7"] = mark_colour .. "7" .. mark_colour,
  br = mark_row,
  wait = mark_wait,
}

-- The rows a wider look than the original's joins, in glyphs.
local end_wide_glyphs = 30

local text = battle_state.text

-- A line's text: its parts (battle_view.hpp: EndLine) joined, the keys looked up with the line's
-- values and the marks, a part that starts with a brace taken as marks itself.
local function line_text(line)
  local arguments = {
    name = text(line.name_key),
    subject = text(line.subject_key),
    amount = tostring(line.amount),
  }
  for mark, value in pairs(end_marks) do
    arguments[mark] = value
  end
  local joined = {}
  for _, part in ipairs(line.parts) do
    if string.sub(part, 1, 1) == "{" then
      table.insert(joined, (string.gsub(part, "{([^}]*)}", function(mark)
        return arguments[mark] or ""
      end)))
    else
      table.insert(joined, text(part, arguments))
    end
  end
  return table.concat(joined)
end

local function add_piece(reader, piece)
  if piece == "" then
    return
  end
  local row = reader.row
  local last = row.runs[#row.runs]
  if last ~= nil and last.colour == reader.colour then
    last.text = last.text .. piece
  elseif #row.runs < battle_end_rows.runs then
    table.insert(row.runs, { text = piece, colour = reader.colour })
  else
    last.text = last.text .. piece
  end
  row.glyphs = row.glyphs + (utf8.len(piece) or #piece)
end

local function close_row(reader, waits)
  reader.row.waits = waits
  table.insert(reader.rows, reader.row)
  reader.row = { runs = {}, glyphs = 0 }
end

-- Where the plain text from `at` stops: at the next mark or the line's end.
local function plain_end(line, at)
  local stop = at
  while stop <= #line and not string.find(all_marks, string.sub(line, stop, stop), 1, true) do
    stop = stop + 1
  end
  return stop
end

-- A line's rows: runs of one colour each, the colour going on from row to row; a line whose text
-- does not end in a wait waits after its last row.
local function rows_of_line(line, rows)
  local reader = { colour = end_white, row = { runs = {}, glyphs = 0 }, rows = rows }
  local at = 1
  local ended = false
  while at <= #line do
    local c = string.sub(line, at, at)
    if c == mark_colour then
      local stop = string.find(line, mark_colour, at + 1, true) or #line
      reader.colour = tonumber(string.sub(line, at + 1, stop - 1)) or end_white
      at = stop + 1
    elseif c == mark_row or c == mark_wait then
      close_row(reader, c == mark_wait)
      ended = c == mark_wait
      at = at + 1
    else
      local stop = plain_end(line, at)
      add_piece(reader, string.sub(line, at, stop - 1))
      ended = false
      at = stop
    end
  end
  if not ended then
    close_row(reader, true)
  end
end

local function joins(last, row)
  local fits = last ~= nil and #last.runs > 0 and #row.runs > 0
  return fits and not last.waits and last.glyphs + 1 + row.glyphs <= end_wide_glyphs
end

local function append_row(last, row)
  local tail = last.runs[#last.runs]
  tail.text = tail.text .. " "
  for _, run in ipairs(row.runs) do
    if #last.runs < battle_end_rows.runs and run.colour ~= last.runs[#last.runs].colour then
      table.insert(last.runs, { text = run.text, colour = run.colour })
    else
      local end_run = last.runs[#last.runs]
      end_run.text = end_run.text .. run.text
    end
  end
  last.glyphs = last.glyphs + 1 + row.glyphs
  last.waits = row.waits
end

-- A row broken for the original's narrow box goes on in the next one's place in a wider look,
-- while both fit.
local function joined_rows(rows)
  local joined = {}
  for _, row in ipairs(rows) do
    local last = joined[#joined]
    if joins(last, row) then
      append_row(last, row)
    else
      joined[#joined + 1] = row
    end
  end
  return joined
end

-- Every row of the end box's lines.
function battle_end_rows.of(result)
  local rows = {}
  for index = 1, math.min(#result.lines, max_end_lines) do
    rows_of_line(line_text(result.lines[index]), rows)
  end
  if ui.layout("menu") ~= "original" then
    return joined_rows(rows)
  end
  return rows
end
