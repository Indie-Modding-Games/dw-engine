-- The options page's interface tab, in its order, and the game tab's last option (space after
-- names), which the page lists after them: descriptors of the UI API's options
-- (ui/api/options.lua says what each field holds and gathers the tabs).

option_list = option_list or {}
option_list.interface = {
  -- Translated signs: the signs painted in the maps read in the player's language (on by default).
  {
    name = "translated_signs",
    label = "pause_menu.translated_signs",
    default = true,
    tab = "interface",
    help = "pause_menu.help.translated_signs",
    original = false,
  },
  -- Show minimap: the round minimap at the top right, with the map's name and the day and time
  -- (on by default, with either look; off leaves the screen as the original's). The game applies
  -- it at once and saves it with the user's settings; the minimap page of the menu changes it too.
  {
    name = "minimap",
    label = "pause_menu.minimap_mode",
    values = { "on", "off" },
    texts = "pause_menu.minimap_mode",
    default = "on",
    tab = "interface",
    help = "pause_menu.help.minimap",
    original = "off",
  },
  -- Enemies on the minimap: a red dot for each character on the map that can start a battle, where
  -- it stands (on by default; off leaves the minimap with the player and the partner only).
  {
    name = "minimap_enemies",
    label = "pause_menu.minimap_enemies",
    default = true,
    tab = "interface",
    help = "pause_menu.help.minimap_enemies",
    original = false,
  },
  -- Time in digits: the game time as HH:MM under the HUD's clock (on by default).
  {
    name = "digital_time",
    label = "pause_menu.digital_time",
    default = true,
    tab = "interface",
    help = "pause_menu.help.digital_time",
    original = false,
  },
  -- Save notice: a small figure and "Saving" in a corner while the game saves (on by default).
  {
    name = "save_notice",
    label = "pause_menu.save_notice",
    default = true,
    tab = "interface",
    help = "pause_menu.help.save_notice",
    original = false,
    developer = true,
  },
  -- Several needs: the bubble over the partner shows up to three of its needs side by side, most
  -- urgent first (on by default; off keeps the original's one at a time, the two most urgent
  -- taking turns).
  {
    name = "need_bubble_stack",
    label = "pause_menu.need_bubble_stack",
    default = true,
    tab = "interface",
    help = "pause_menu.help.need_bubble_stack",
    original = false,
    developer = true,
  },
  -- Need bubble style: how the bubble over the partner draws its needs, the same in every skin
  -- (ui/hud/need_bubble.rcss): one pill, a balloon with chips (the default) or a thought cloud;
  -- classic keeps each skin's own bubble, as the classic mode does.
  {
    name = "need_bubble_style",
    label = "pause_menu.need_bubble_style",
    values = { "classic", "tidy_pill", "balloon_chips", "thought_cloud" },
    texts = "pause_menu.need_bubble_style",
    default = "balloon_chips",
    tab = "interface",
    help = "pause_menu.help.need_bubble_style",
    original = "classic",
  },
  -- Need meters: hunger, the toilet and tiredness as bars on the field that fill as each need nears
  -- (on by default; off leaves the original's happiness and discipline bars only).
  {
    name = "need_meters",
    label = "pause_menu.need_meters",
    default = true,
    tab = "interface",
    help = "pause_menu.help.need_meters",
    original = false,
  },
  -- Danger alert: a small devil over each wild monster on the field that would crush the partner
  -- (on by default; off shows none, as the original).
  {
    name = "danger_alert",
    label = "pause_menu.danger_alert",
    default = true,
    tab = "interface",
    help = "pause_menu.help.danger_alert",
    original = false,
  },
  -- Damage arrows: beside a hit's number, an arrow up when its specialty has the advantage over the
  -- defender's and down when it has the disadvantage, two for a big one (on by default; off shows
  -- the numbers alone, as the original).
  {
    name = "damage_arrows",
    label = "pause_menu.damage_arrows",
    default = true,
    tab = "interface",
    help = "pause_menu.help.damage_arrows",
    original = false,
  },
  -- Recruit bar: while a job or a match decides whether someone joins the city, a bar shows how
  -- close the player is: the canyon shop's takings and customers, the stones game's points and
  -- throws (on by default; off leaves the original's screen).
  {
    name = "shop_job_bar",
    label = "pause_menu.shop_job_bar",
    default = true,
    tab = "interface",
    help = "pause_menu.help.shop_job_bar",
    original = false,
    developer = true,
  },
  -- Space after names: a name the texts insert gets a space when the original's text runs it into
  -- the next word (on by default; off draws them stuck, as the original).
  {
    name = "name_spacing",
    label = "pause_menu.name_spacing",
    default = true,
    tab = "game",
    help = "pause_menu.help.name_spacing",
    original = false,
    developer = true,
  },
  -- Shop extras: the focused item's description under a shop's list, how many of each the bag
  -- holds and the money a trade leaves (on by default; off, the original's shop, which shows a
  -- description only when Pause asks for it). The shop document reads the setting itself.
  {
    name = "shop_extras",
    label = "pause_menu.shop_extras",
    default = true,
    tab = "interface",
    help = "pause_menu.help.shop_extras",
    original = false,
    developer = true,
  },
  -- Remember the chart's place: the evolution chart opens again on its last tab, page and cursor,
  -- with its requirements card if it was open (on by default; off, the original's, which opens it
  -- on the partner). The pause menu reads the setting itself.
  {
    name = "remember_chart_place",
    label = "pause_menu.remember_chart_place",
    default = true,
    tab = "interface",
    help = "pause_menu.help.remember_chart_place",
    original = false,
    developer = true,
  },
  -- Animated icons: the chart's and the City's icons show their two idle frames, half a second
  -- each (on by default; off, the original's icons, still but the one under the cursor). The
  -- pause menu reads the setting itself.
  {
    name = "animated_icons",
    label = "pause_menu.animated_icons",
    default = true,
    tab = "interface",
    help = "pause_menu.help.animated_icons",
    original = false,
    developer = true,
  },
  -- Favourite food: the partner menu's status page names the partner's favourite food and the item
  -- lists (the bag, the battle's bag, a shop) mark it in gold with a heart (on by default; off, the
  -- original's look). The documents read the setting themselves.
  {
    name = "favorite_food",
    label = "pause_menu.favorite_food",
    default = true,
    tab = "interface",
    help = "pause_menu.help.favorite_food",
    original = false,
  },
  -- Reduce flashes (accessibility, off by default): the storm's lightning swells softly and the
  -- techniques' whole-screen flashes are dimmed. Drawing only: nothing else changes.
  {
    name = "reduce_flashes",
    label = "pause_menu.reduce_flashes",
    default = false,
    tab = "interface",
    help = "pause_menu.help.reduce_flashes",
    original = false,
  },
  {
    name = "reduced_motion",
    label = "pause_menu.reduced_motion",
    default = false,
    tab = "interface",
    help = "pause_menu.help.reduced_motion",
    original = false,
  },
  -- Card animations: how the cards move on the duel's table (ui/card_duel/motion): at their pace,
  -- in half the time, or not at all. Drawing only: a duel plays the same in the three.
  {
    name = "card_motion",
    label = "pause_menu.card_motion",
    values = { "normal", "fast", "off" },
    texts = "pause_menu.card_motion",
    default = "normal",
    tab = "interface",
    help = "pause_menu.help.card_motion",
  },
  -- Table creatures: whether the two on the duel's table are live or as painted.
  {
    name = "card_figures",
    label = "pause_menu.card_figures",
    values = { "live", "still" },
    texts = "pause_menu.card_figures",
    default = "live",
    tab = "interface",
    help = "pause_menu.help.card_figures",
  },
  -- Notebook design: which of its three looks the island notebook has (ui/notebook).
  {
    name = "notebook_style",
    label = "pause_menu.notebook_style",
    values = { "book", "board", "map" },
    texts = "pause_menu.notebook_style",
    default = "book",
    tab = "interface",
    help = "pause_menu.help.notebook_style",
  },
}
