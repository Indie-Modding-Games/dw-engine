-- The end boxes (battle_ui.c: handleBattleEndBox). The stats box counts each raise up a point a
-- frame after battle.end.count_delay_frames (renderPostBattleStatsBox, tickPostBattleStatsBox);
-- then the final balance box opens and the bits move from the bits box into it, one a frame
-- (tickBitBox). A press skips the count or the bits. The boxes close by themselves once all is
-- done and the text is typed and waited; there is no button to close them. Each point and bit
-- counted asks for the count's sound, and the bits all in for the sound that ends it (tickBitBox,
-- renderPostBattleStatsBox).
--
-- The text box (battle_hud.c: BTL_initializeBattleEndText, BTL_drawBattleEndText,
-- BTL_tickBattleEndText, BTL_scrollBattleEndText, BTL_isEndBoxTextFinished) types the lines' rows
-- into two rows that scroll. As the boxes open it types two characters and waits for a press:
-- each press (confirm or cancel) types a character a frame up to the end of the line, whose last
-- row waits battle.end.wait_frames (a press cuts the wait short) and stops the typing until the
-- next press. A row break takes a frame of its own; with both rows full, the next row scrolls in
-- once no wait runs. The box opens with that wait already running, so a press then only ends it.

battle_ending = {}

local painter = battle_state.painter
local lookup, set_class = painter.lookup, painter.set_class
local stat_count = battle_state.stat_count

local end_rows_shown = 2
local bits_label_key = "common.bits"
local ending = nil

-- BTL_drawBattleEndText: one character of the row being typed, or its break: the next row starts
-- and, at the end of a line, the wait.
local function type_glyph()
  local row = ending.rows[ending.row]
  if row == nil then
    return
  end
  if ending.typed < row.glyphs then
    ending.typed = ending.typed + 1
    return
  end
  if row.waits then
    ending.wait = ending.wait_frames
  end
  ending.row = ending.row + 1
  ending.typed = 0
  ending.shown = ending.shown + 1
end

local function stats_of(result)
  local stats, gains, maxima = {}, {}, {}
  local raised = false
  for index = 0, stat_count - 1 do
    local stat = result.stats[index + 1]
    stats[index] = stat.value
    gains[index] = stat.gain
    maxima[index] = stat.max
    raised = raised or stat.gain > 0
  end
  return stats, gains, maxima, raised
end

-- fast_tallies: a fifth of the wait, five points a frame and the bits within 20 frames.
local fast_delay_divisor = 5
local fast_points = 5
local fast_bits_frames = 20

function battle_ending.start(state)
  local result = battle.result()
  local stats, gains, maxima, raised = stats_of(result)
  local fast = options.get("fast_tallies") == true
  local delay = raised and result.count_delay_frames or 0
  ending = {
    fast = fast,
    points = fast and fast_points or 1,
    bit_step = fast and math.max(1, math.ceil(result.bits / fast_bits_frames)) or 1,
    result = result,
    frame_seconds = state.frame_seconds,
    seconds = 0,
    -- Without raises nothing counts.
    delay = fast and math.floor(delay / fast_delay_divisor) or delay,
    wait_frames = result.wait_frames,
    stats = stats,
    gains = gains,
    maxima = maxima,
    bits = result.bits,
    balance = result.money - result.bits,
    balance_open = false,
    rows = battle_end_rows.of(result),
    -- The row being typed, the first row on show, the rows begun since it (BATTLE_END_ROWS_SHOWN),
    -- the characters typed of the row, whether the typing is on.
    row = 1,
    top = 1,
    shown = 0,
    typed = 0,
    -- The original stops after the first two characters until a press; dwe types on at once.
    typing = true,
    wait = 0,
    closed = false,
  }
  -- handleBattleEndBox: as the boxes open, the first two characters.
  type_glyph()
  type_glyph()
end

function battle_ending.stop()
  ending = nil
end

function battle_ending.running()
  return ending ~= nil
end

local function counting()
  for index = 0, stat_count - 1 do
    if ending.gains[index] > 0 then
      return index
    end
  end
  return nil
end

-- BTL_isEndBoxTextFinished: every row typed and no wait left.
local function text_done()
  return ending.row > #ending.rows and ending.wait <= 0
end

local function step_count()
  if ending.delay > 0 then
    ending.delay = ending.delay - 1
    return
  end
  local stat = counting()
  if stat ~= nil then
    local points = math.min(ending.points, ending.gains[stat])
    ending.stats[stat] = ending.stats[stat] + points
    ending.gains[stat] = ending.gains[stat] - points
    battle.end_count()
  elseif ending.bits > 0 then
    local bits = math.min(ending.bit_step, ending.bits)
    ending.balance_open = true
    ending.bits = ending.bits - bits
    ending.balance = ending.balance + bits
    battle.end_count()
    if ending.bits == 0 then
      battle.end_counted()
    end
  else
    ending.balance_open = true
  end
end

-- BTL_tickBattleEndText.
local function step_text()
  if ending.wait > 0 then
    ending.wait = ending.wait - 1
  end
  if #ending.rows == 0 then
    return
  end
  -- Unlike the original, the text goes on by itself once a wait ends; a press only hurries it.
  if not ending.typing and ending.wait == 0 and ending.row <= #ending.rows then
    ending.typing = true
  end
  if ending.shown == end_rows_shown then
    if ending.wait == 0 then
      ending.top = ending.top + 1
      ending.shown = ending.shown - 1
    end
  elseif ending.typing then
    type_glyph()
    if ending.wait > 0 then
      ending.typing = false
    end
  end
end

-- A press skips the count or the bits, and the text box takes it too: it ends the wait, or with no
-- wait sets the typing on (BTL_tickBattleEndText).
function battle_ending.press()
  if ending == nil then
    return
  end
  if counting() ~= nil then
    for index = 0, stat_count - 1 do
      ending.stats[index] =
        math.min(ending.stats[index] + ending.gains[index], ending.maxima[index])
      ending.gains[index] = 0
    end
    ending.delay = 0
  elseif ending.bits > 0 then
    ending.balance_open = true
    ending.balance = ending.balance + ending.bits
    ending.bits = 0
    battle.end_counted()
  end
  if ending.wait > 0 then
    ending.wait = 0
  else
    ending.typing = true
  end
end

-- What a run shows of the `left` characters typed, and what is left of them after it.
local function typed_part(piece, left)
  if piece == nil or left <= 0 then
    return "", left
  end
  local length = utf8.len(piece.text) or #piece.text
  if left >= length then
    return piece.text, left - length
  end
  local stop = utf8.offset(piece.text, left + 1) or (#piece.text + 1)
  return string.sub(piece.text, 1, stop - 1), left - length
end

-- The two rows on show from the first: those typed whole, the one being typed cut where the typing
-- is, each run in its colour.
local function draw_rows(document)
  local yellow = battle_end_rows.yellow
  for slot = 0, end_rows_shown - 1 do
    local index = ending.top + slot
    local row = ending.rows[index]
    local left = 0
    if row ~= nil and index <= ending.row then
      left = index < ending.row and row.glyphs or ending.typed
    end
    for run = 1, battle_end_rows.runs do
      local id = "end-row-" .. slot .. "-" .. (run - 1)
      local piece = row ~= nil and row.runs[run] or nil
      local shown
      shown, left = typed_part(piece, left)
      set_class(document, id, "end-name", piece ~= nil and piece.colour == yellow)
      set_class(document, id, "end-plain", piece == nil or piece.colour ~= yellow)
      lookup(document, id):set_text(shown)
    end
  end
end

local function draw_stats(document)
  for index = 0, stat_count - 1 do
    local gain = ending.gains[index]
    local stat_id = "stat-" .. index
    lookup(document, "gain-" .. index .. "-label"):set_text(t(battle_state.stat_label_keys[index]))
    lookup(document, stat_id):set_text(tostring(ending.stats[index]))
    local width = battle_state.percent(ending.stats[index], ending.maxima[index]) .. "%"
    document:get(stat_id .. "-fill"):set_property("width", width)
    document:get(stat_id .. "-bar"):set_class("raised", ending.result.stats[index + 1].gain > 0)
    lookup(document, "gain-" .. index .. "-arrow"):set_class("hidden", gain <= 0)
    lookup(document, "gain-" .. index):set_text(gain > 0 and tostring(gain) or "")
  end
end

function battle_ending.draw(document)
  lookup(document, "end-title"):set_text(battle_state.text(ending.result.outcome_key))
  draw_stats(document)
  lookup(document, "bits-label"):set_text(t(bits_label_key))
  lookup(document, "bits-value"):set_text(tostring(ending.bits))
  lookup(document, "balance"):set_class("hidden", not ending.balance_open)
  lookup(document, "balance-label"):set_text(t("battle.outcome.total"))
  lookup(document, "balance-value"):set_text(tostring(ending.balance))
  lookup(document, "end-boxes"):set_class("with-text", #ending.rows > 0)
  lookup(document, "end-boxes"):set_class("with-balance", ending.balance_open)
  local waiting = ending.row <= #ending.rows and not ending.typing
  set_class(document, "end-more", "hidden", not waiting)
  lookup(document, "end-more"):set_prompt("confirm")
  local skipping = ending.fast and (counting() ~= nil or ending.bits > 0)
  set_class(document, "end-skip", "hidden", not skipping)
  set_class(document, "end-boxes", "with-skip", skipping)
  set_class(document, "end-skip", "after-text", #ending.rows > 0)
  set_class(document, "end-skip", "after-balance", ending.balance_open)
  lookup(document, "end-skip"):set_prompt_text(
    t("common.skip_count", { skip = "{prompt:confirm}" })
  )
  draw_rows(document)
end

-- The boxes close by themselves once all is counted and the text is done.
function battle_ending.tick(document, seconds)
  ending.seconds = ending.seconds + seconds
  while ending.seconds >= ending.frame_seconds and not ending.closed do
    ending.seconds = ending.seconds - ending.frame_seconds
    step_count()
    step_text()
    if counting() == nil and ending.bits <= 0 and text_done() then
      ending.closed = true
      battle.close()
    end
  end
  battle_ending.draw(document)
end
