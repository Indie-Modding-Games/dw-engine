-- What the battle's files share: the painter of its document, the battle as the last draw read it
-- and the strip's commands.

battle_state = {
  painter = battle_widgets.painter(),
  -- The Folder strip's commands at most: the finisher, the flee, the change, the four stances, the
  -- four techniques and the call of one's own.
  max_commands = 13,
  stat_count = 6,
  -- The original's labels (main.stat_labels: HP, MP, offense, defense, speed, brain).
  stat_label_keys = {},
  phase = "fight",
  bag_open = false,
  -- The fighters and the strip as the last draw read them (battle.fighters(), battle.commands()):
  -- the game bumps the battle's revision on any change of them, and each frame's cursor reads them
  -- here.
  fighters = {},
  commands = {},
  -- The Folder battle's state (battle.folder()) as the last draw read it.
  folder = { active = false },
  intro_step = "done",
  -- Where the world bars went on their last draw, for the numbers and the charge gauge to keep off.
  bar_boxes = {},
}

for index = 0, battle_state.stat_count - 1 do
  battle_state.stat_label_keys[index] = string.format("main.stat_labels.%04d", index)
end

-- The strip's commands, no more than the document has (command-0..12).
function battle_state.command_count()
  return math.min(#battle_state.commands, battle_state.max_commands)
end

-- A command of the strip by its place from 0, or nil past its end.
function battle_state.command(index)
  return battle_state.commands[index + 1]
end

-- A Folder battle's opening takes a stance (an engine improvement): left and right go along the
-- stances and confirm picks one, so the partner can be held back before it charges.
function battle_state.picking_stance()
  return battle_state.phase == "intro"
    and battle_state.folder.active
    and battle_state.intro_step ~= "anger"
end

-- A key's text, or nothing for an empty key.
function battle_state.text(key, arguments)
  if key == nil or key == "" then
    return ""
  end
  return t(key, arguments)
end

function battle_state.percent(value, maximum)
  if maximum <= 0 then
    return 0
  end
  return math.max(0, math.min(100, value * 100 / maximum))
end
