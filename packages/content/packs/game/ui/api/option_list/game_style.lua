-- The options page's game tab, the style group at its top: every option with a classic and a retail
-- side, each side's value in `styles` (the engine runs the API's files in the order of their names,
-- so this follows game.lua; ui/api/options.lua says what each field holds).

option_list = option_list or {}
for position, option in ipairs({
  -- Island maps: the original's backgrounds (by default until every map has new art) or those of
  -- the map_art packs, map by map. Without such a pack the row is not there.
  {
    name = "map_art",
    label = "pause_menu.map_art",
    values = { "classic", "retail" },
    texts = "pause_menu.style",
    default = "classic",
    tab = "game",
    help = "pause_menu.help.map_art",
    original = "classic",
    styles = { classic = "classic", retail = "retail" },
  },
  -- Item icons: the bag's icons as the original draws them or drawn again (by default), in the
  -- skins that have both (a UI backend without skin layouts draws them itself).
  {
    name = "item_art",
    label = "pause_menu.item_art",
    values = { "classic", "retail" },
    texts = "pause_menu.style",
    default = "retail",
    tab = "game",
    help = "pause_menu.help.item_art",
    original = "classic",
    styles = { classic = "classic", retail = "retail" },
    applies = function()
      return ui.layout == nil or ui.layout("icons", "pause_menu") ~= "original"
    end,
  },
  -- Island sounds: the original's maps have nature sound too (on by default; off, they sound as the
  -- original's; the new maps keep theirs).
  {
    name = "island_nature",
    label = "pause_menu.island_nature",
    default = true,
    tab = "game",
    help = "pause_menu.help.island_nature",
    original = false,
    styles = { classic = false, retail = true },
  },
  -- Weather effects: the field's weather changes battles, care, fishing, crops and spawns (on by
  -- default; off, the weather is only a look, as the original has none).
  {
    name = "weather_effects",
    label = "pause_menu.weather_effects",
    default = true,
    tab = "game",
    help = "pause_menu.help.weather_effects",
    original = false,
    styles = { classic = false, retail = true },
  },
  -- Card packs: with the card game's pack, the card shops sell packs of duel cards (on by default;
  -- off, they are the original's). Without that pack the row is not there.
  {
    name = "card_shop",
    label = "pause_menu.card_shop",
    default = true,
    tab = "game",
    help = "pause_menu.help.card_shop",
    original = false,
    styles = { classic = false, retail = true },
  },
  -- Boosted techniques: each species has one technique it is better at; once the partner knows it,
  -- it hits 25% harder and costs 25% less MP (on by default; off, as the original, every technique
  -- is the table's).
  {
    name = "boosted_techniques",
    label = "pause_menu.boosted_techniques",
    default = true,
    tab = "game",
    help = "pause_menu.help.boosted_techniques",
    original = false,
    styles = { classic = false, retail = true },
  },
  -- Poop cleanup: the bag and scoop, the bins of field/trash_bins and the carer score with its
  -- prizes and achievements (on by default; off, as the original, nobody picks up the poop).
  {
    name = "poop_cleanup",
    label = "pause_menu.poop_cleanup",
    default = true,
    tab = "game",
    help = "pause_menu.help.poop_cleanup",
    original = false,
    styles = { classic = false, retail = true },
  },
  -- The canyon shop's job: improved (the default) plays a fair line of customers and a haggle
  -- screen with the odds in sight; original plays the original's price menus.
  {
    name = "shop_job_mode",
    label = "pause_menu.shop_job_mode",
    values = { "improved", "original" },
    texts = "pause_menu.shop_job_mode",
    default = "improved",
    tab = "game",
    help = "pause_menu.help.shop_job_mode",
    original = "original",
    styles = { classic = "original", retail = "improved" },
  },
  -- Battle bits: a won battle's bits, after the ruleset's won_bits, times x1, x2, x3 or x5 (x3 by
  -- default; x1 is the original's amount).
  {
    name = "battle_bits",
    label = "pause_menu.battle_bits",
    values = { "x1", "x2", "x3", "x5" },
    texts = "pause_menu.battle_bits",
    default = "x3",
    tab = "game",
    help = "pause_menu.help.battle_bits",
    original = "x1",
    styles = { classic = "x1", retail = "x3" },
  },
  -- Roaming rares' chance: how often a map entry places a roaming rare, the same single roll (10%
  -- by default; original, the original's 3%).
  {
    name = "roaming_rare_chance",
    label = "pause_menu.roaming_rare_chance",
    values = { "original", "percent_5", "percent_10", "percent_25", "percent_50" },
    texts = "pause_menu.roaming_rare_chance",
    default = "percent_10",
    tab = "game",
    help = "pause_menu.help.roaming_rare_chance",
    original = "original",
    styles = { classic = "original", retail = "percent_10" },
  },
}) do
  table.insert(option_list.game, position, option)
end
