-- The options page's game tab, its co-op rows: they follow game.lua's (the engine runs the API's
-- files in the order of their names; ui/api/options.lua says what each field holds).

option_list = option_list or {}
for _, option in ipairs({
  -- Co-op difficulty: how a co-op battle scales its enemies by the partners that fight and the
  -- players who help (apps/docs/architecture/coop-difficulty.md). Standard by default; off keeps
  -- the original's numbers. Only the host's counts: its game runs the battles.
  {
    name = "coop_difficulty",
    label = "pause_menu.coop_difficulty",
    values = { "off", "standard", "hard" },
    texts = "pause_menu.coop_difficulty",
    default = "standard",
    tab = "game",
    help = "pause_menu.help.coop_difficulty",
    original = "off",
  },
  {
    name = "coop_open_to_join",
    label = "pause_menu.coop_open_to_join",
    default = true,
    tab = "game",
    help = "pause_menu.help.coop_open_to_join",
    original = true,
  },
  -- Where the players of a co-op room this player hosts may go: together (where the host goes) or
  -- free (each their own map; apps/docs/architecture/coop-free-roam.md). Only the host's counts.
  {
    name = "coop_roam",
    label = "pause_menu.coop_roam",
    values = { "together", "free" },
    texts = "pause_menu.coop_roam",
    default = "free",
    tab = "game",
    help = "pause_menu.help.coop_roam",
    original = "together",
  },
}) do
  option_list.game[#option_list.game + 1] = option
end
