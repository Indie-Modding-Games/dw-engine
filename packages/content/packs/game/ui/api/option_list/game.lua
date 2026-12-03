-- The options page's game tab, in its order: descriptors of the UI API's options
-- (ui/api/options.lua says what each field holds and gathers the tabs).

option_list = option_list or {}
option_list.game = {
  -- Walk with: the keyboard and the pad (keys, the default) or the mouse, never both.
  {
    name = "walk_control",
    label = "pause_menu.walk_control",
    values = { "keys", "mouse" },
    texts = "pause_menu.walk_control",
    default = "keys",
    tab = "game",
    help = "pause_menu.help.walk_control",
    original = "keys",
  },
  -- Autosave: the game saves by itself to the adventure's own slot when the rules say (on by
  -- default; off, only the player's own saves write).
  {
    name = "autosave",
    label = "pause_menu.autosave",
    default = true,
    tab = "game",
    help = "pause_menu.help.autosave",
    original = false,
  },
  -- Island map: M (or the pad's left shoulder) opens a map of the whole island with where the
  -- player is and where his map leads (on by default; off leaves the key without a use, as the
  -- original has no such map).
  {
    name = "world_map",
    label = "pause_menu.world_map",
    default = true,
    tab = "game",
    help = "pause_menu.help.world_map",
    help_prompt = "world_map",
    original = false,
  },
  -- Items on the minimap: a green diamond for each item lying on the map's ground, where it lies
  -- (on by default; off leaves the minimap without them). It lives in this tab, by the island map,
  -- because the interface tab already fills the page at 1280x720.
  {
    name = "minimap_items",
    label = "pause_menu.minimap_items",
    default = true,
    tab = "game",
    help = "pause_menu.help.minimap_items",
    original = false,
  },
  -- Bulk trades: the item trader and the card shop's packs ask how many at once (on by default).
  {
    name = "bulk_trades",
    label = "pause_menu.bulk_trades",
    default = true,
    tab = "game",
    help = "pause_menu.help.bulk_trades",
    original = false,
  },
  -- Long names: the naming box takes names of up to twelve letters (on by default; off keeps the
  -- original's six).
  {
    name = "long_names",
    label = "pause_menu.long_names",
    default = true,
    tab = "game",
    help = "pause_menu.help.long_names",
    original = false,
  },
  -- Evolution requirements: the chart's tree tells what each target asks (on by default; off
  -- leaves the original chart).
  {
    name = "evolution_requirements",
    label = "pause_menu.evolution_requirements",
    default = true,
    tab = "game",
    help = "pause_menu.help.evolution_requirements",
    original = false,
  },
  -- Canonical stages: the chart names the stages as the series does and draws a Mega box (off by
  -- default; off leaves the original's names and boxes).
  {
    name = "canonical_stages",
    label = "pause_menu.canonical_stages",
    default = false,
    tab = "game",
    help = "pause_menu.help.canonical_stages",
    original = false,
  },
  -- Status extras: the partner's tiredness bar and care mistakes on its status page (on by
  -- default; off leaves the original page).
  {
    name = "status_extras",
    label = "pause_menu.status_extras",
    default = true,
    tab = "game",
    help = "pause_menu.help.status_extras",
    original = false,
  },
  -- Rare items: the field's random item spots may lay a rare evolution item (off by default; the
  -- ruleset's rare_items section says which, apps/docs/modules/game/evolution.md).
  {
    name = "rare_items",
    label = "pause_menu.rare_items",
    default = false,
    tab = "game",
    help = "pause_menu.help.rare_items",
    original = false,
  },
  -- Quick battles: fights at twice the speed, switched with R (the right trigger on a pad) or
  -- always (normal, the original's, by default). Every tick is the original's, so only the wait
  -- changes.
  {
    name = "battle_speed",
    label = "pause_menu.battle_speed",
    values = { "normal", "key", "fast" },
    texts = "pause_menu.battle_speed",
    default = "normal",
    tab = "game",
    help = "pause_menu.help.battle_speed",
    original = "normal",
  },
  -- Enemy life bars: a bar over every enemy still standing for the whole fight, cups too (off by
  -- default: the original's, a wild enemy's a while after it is hit and none in a cup).
  {
    name = "enemy_hp_bars",
    label = "pause_menu.enemy_hp_bars",
    default = false,
    tab = "game",
    help = "pause_menu.help.enemy_hp_bars",
    original = false,
  },
  -- Gym sessions: a course the story starts at a gym runs up to five sessions in a row, each the
  -- original's (1 by default: one session each time, as the original).
  {
    name = "gym_sessions",
    label = "pause_menu.gym_sessions",
    range = { 1, 5 },
    default = 1,
    tab = "game",
    help = "pause_menu.help.gym_sessions",
    original = 1,
  },
  -- Battles without the wait: a fight in the field starts the moment it triggers, without the
  -- original's lead-in (off by default: the original's lead-in plays).
  {
    name = "quick_battle_start",
    label = "pause_menu.quick_battle_start",
    default = false,
    tab = "game",
    help = "pause_menu.help.quick_battle_start",
    original = false,
  },
  -- Difficulty: normal is the original's; easy and hard take the ruleset's difficulty changes
  -- (rules/<id>/difficulty.yaml), so a mod tunes it.
  {
    name = "difficulty",
    label = "pause_menu.difficulty",
    values = { "normal", "easy", "hard" },
    texts = "pause_menu.difficulty",
    default = "normal",
    tab = "game",
    help = "pause_menu.help.difficulty",
    original = "normal",
  },
  -- The battle system of the game being played (apps/docs/architecture/folder-battle.md): the save
  -- keeps it and the next battle plays it; fixed unless the game's mode offers both.
  {
    name = "battle_system",
    label = "pause_menu.battle_system",
    values = { "classic", "folder" },
    texts = "pause_menu.battle_system",
    default = "classic",
    tab = "game",
    help = "pause_menu.help.battle_system",
    original = "classic",
  },
  -- The stance a Folder battle starts the partner in: aggressive (the default) or one the player
  -- picks, so a frail partner does not charge in before the first order.
  {
    name = "battle_start_stance",
    label = "pause_menu.battle_start_stance",
    values = { "aggressive", "hold", "distance", "guard" },
    texts = "battle.stance",
    default = "aggressive",
    tab = "game",
    help = "pause_menu.help.battle_start_stance",
    original = "aggressive",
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
  },
  -- Skip evolutions: confirm or cancel ends an evolution's scene at once, with the same result
  -- (off by default: the original's scene plays to the end).
  {
    name = "skip_evolution",
    label = "pause_menu.skip_evolution",
    default = false,
    tab = "game",
    help = "pause_menu.help.skip_evolution",
    original = false,
  },
  -- Hold to stop an evolution: holding cancel for a second while an evolution the hours chose
  -- starts stops it, and the partner stays as it is until it has slept (on by default; the
  -- original has no way to stop one).
  {
    name = "hold_to_cancel_evolution",
    label = "pause_menu.hold_to_cancel_evolution",
    default = true,
    tab = "game",
    help = "pause_menu.help.hold_to_cancel_evolution",
    original = false,
  },
  -- Random eligible evolution: when several targets qualify, the natural evolution draws one of
  -- them (off by default: the original keeps the best).
  {
    name = "random_eligible_evolution",
    label = "pause_menu.random_eligible_evolution",
    default = false,
    tab = "game",
    help = "pause_menu.help.random_eligible_evolution",
    original = false,
  },
  -- Evolution timer info: the partner's page shows the hours left to its evolution check and warns
  -- when its life is short, with a notice once a day (on by default; the original shows neither).
  {
    name = "evolution_timer_info",
    label = "pause_menu.evolution_timer_info",
    default = true,
    tab = "game",
    help = "pause_menu.help.evolution_timer_info",
    original = false,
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
  },
  -- Choose the egg after losing all lives: the egg box opens then too, as after a natural death
  -- (off by default: the original draws the egg at random).
  {
    name = "choose_egg_after_lives_lost",
    label = "pause_menu.choose_egg_after_lives_lost",
    default = false,
    tab = "game",
    help = "pause_menu.help.choose_egg_after_lives_lost",
    original = false,
  },
  -- Generous talk range: a confirm reaches characters a little further on every side and further
  -- ahead, and reads a sign's cell in front of the player (off by default: the original's reach).
  {
    name = "generous_talk",
    label = "pause_menu.generous_talk",
    default = false,
    tab = "game",
    help = "pause_menu.help.generous_talk",
    original = false,
  },
  -- Extra toilets: the toilet booths the game pack lists (field/extra_toilets) stand on their
  -- maps (off by default: only the original's toilets).
  {
    name = "extra_toilets",
    label = "pause_menu.extra_toilets",
    default = false,
    tab = "game",
    help = "pause_menu.help.extra_toilets",
    original = false,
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
  },
  -- Angemon's event zone: once Angemon's light is freed, his event also starts on the Ice
  -- Sanctuary ground floor's corridor, whatever way the player came in (on by default; off, as
  -- the original, only the stairs up from the trapdoor passage start it).
  {
    name = "angemon_event_zone",
    label = "pause_menu.angemon_event_zone",
    default = true,
    tab = "game",
    help = "pause_menu.help.angemon_event_zone",
    original = false,
  },
  -- Whamon in the water: before the Ogremon event, Whamon waits in the water by its confirm spot
  -- at the Secret Beach Cave (on by default; off, as the original, it stays far back out of
  -- sight while the player can already talk to it).
  {
    name = "whamon_in_water",
    label = "pause_menu.whamon_in_water",
    default = true,
    tab = "game",
    help = "pause_menu.help.whamon_in_water",
    original = false,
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
  },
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
}
