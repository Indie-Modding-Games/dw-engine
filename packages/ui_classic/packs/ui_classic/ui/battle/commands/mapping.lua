-- The battle's commands: the ids the game's command entries carry (BattleState's Command enum),
-- named once, and the maps the other scripts read. The one place a command's number, its place in
-- the bar and its key meet, so they never disagree (apps/docs/architecture/controls.md and the
-- proposal 26's §7).
battle_commands = {
  ids = {
    flee = 1,
    attack = 2,
    your_call = 3,
    moderate = 4,
    distance = 5,
    defend = 6,
    change = 7,
    technique1 = 8,
    technique2 = 9,
    technique3 = 10,
    technique4 = 11,
    finisher = 12,
  },
}

local ids = battle_commands.ids

-- The stances in the cross's walking order: Aggressive above, Hold to its left, Distance to its
-- right, Guard on the foot.
battle_commands.stances = { ids.attack, ids.moderate, ids.distance, ids.defend }
battle_commands.is_stance = {}
for _, command in ipairs(battle_commands.stances) do
  battle_commands.is_stance[command] = true
end

-- The input action each command's button names (the key it shows), by command id.
battle_commands.quick_actions = {
  [ids.attack] = "battle_stance_aggressive",
  [ids.moderate] = "battle_stance_hold",
  [ids.distance] = "battle_stance_distance",
  [ids.defend] = "battle_stance_defend",
  [ids.change] = "battle_target",
  [ids.technique1] = "battle_slot_1",
  [ids.technique2] = "battle_slot_2",
  [ids.technique3] = "battle_slot_3",
  [ids.technique4] = "battle_slot_4",
}

-- The inverse, for the document's on_action: the input action's command.
battle_commands.actions = {}
for command, action in pairs(battle_commands.quick_actions) do
  battle_commands.actions[action] = command
end
