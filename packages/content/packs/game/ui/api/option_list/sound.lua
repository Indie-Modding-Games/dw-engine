-- The options page's sound tab, in its order: descriptors of the UI API's options
-- (ui/api/options.lua says what each field holds and gathers the tabs).

option_list = option_list or {}
option_list.sound = {
  -- Music volume and effects volume: a step from 0 (silent) to 10 (the original's level, the
  -- default). The game applies them at once to the music (with the movies' sound) and to the
  -- effects and the menus' sounds, and saves them (an engine addition: the original has no sound
  -- option).
  {
    name = "music_volume",
    label = "pause_menu.music_volume",
    range = { 0, 10 },
    default = 10,
    tab = "sound",
    help = "pause_menu.help.music_volume",
  },
  {
    name = "effects_volume",
    label = "pause_menu.effects_volume",
    range = { 0, 10 },
    default = 10,
    tab = "sound",
    help = "pause_menu.help.effects_volume",
  },
  -- Nature volume: the field's ambience (birds, water, wind; apps/docs/modules/game/ambience.md),
  -- the same steps, 7 by default so it stays under the music.
  {
    name = "nature_volume",
    label = "pause_menu.nature_volume",
    range = { 0, 10 },
    default = 7,
    tab = "sound",
    help = "pause_menu.help.nature_volume",
  },
  -- Continuous music: a map whose song is the one playing lets it go on (on by default; off plays
  -- every map's song from its start, as the original).
  {
    name = "continuous_music",
    label = "pause_menu.continuous_music",
    default = true,
    tab = "sound",
    help = "pause_menu.help.continuous_music",
    original = false,
    developer = true,
  },
  -- Reverb: the sound chip's reverb on the tones that ask for it, as the original sets it at boot
  -- (on by default; off plays every sound dry).
  {
    name = "reverb",
    label = "pause_menu.reverb",
    default = true,
    tab = "sound",
    help = "pause_menu.help.reverb",
    original = true,
    developer = true,
  },
}
