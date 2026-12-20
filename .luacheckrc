-- luacheck's settings for the engine's own Lua (packages/tooling/dev.sh lint): the interface scripts of the
-- packs and the sample game script. The globals below are the engine's Lua API; any other global is
-- an error.
std = "lua54"
max_line_length = 100
-- An argument a callback's signature needs but its body does not use starts with an underscore.
ignore = { "212/_.*" }

-- An interface document runs in an environment of its own (packages/engine/ui/src/scripting.cpp). The game
-- gives it the ui table, t() and document_name, and calls the functions it defines at the top:
-- on_show, on_action, on_tick and the rest, and the handlers its markup names, so a function it
-- defines at the top is not unused.
files["packages/content/packs/*/ui/**/*.lua"] = {
  allow_defined_top = true,
  ignore = { "131" },
  read_globals = {
    "ui", "t", "document_name", "skin_choice", "original_box", "bag_slot", "game_options",
    "panel_enter", "fit_text", "screen_fit", "title_picture", "touch_input", "hud_digits", "hud",
    "hooks",
    "clock", "field", "partner", "bag", "player", "options", "battle", "versus", "story", "dialog",
    "naming", "online", "talk_wait", "carer", "text_field_prompts", "commands", "option_ids",
    "lists", "battle_widgets", "game_menu", "paged_list", "value_line", "online_screen", "tournament_screen", "coop_screen",
    "carer_level", "weather", "stages",
  },
}

-- The example addons (packages/content/examples/ui-addons/, apps/docs/modding/ui-addons.md): documents like the packs',
-- with the UI API only, none of the game's helper scripts.
files["packages/content/examples/ui-addons/**/*.lua"] = {
  allow_defined_top = true,
  ignore = { "131" },
  read_globals = {
    "ui", "t", "document_name", "hooks", "clock", "field", "partner", "bag", "player", "options",
    "battle", "versus", "story", "dialog", "naming", "commands", "option_ids", "weather",
  },
}

-- The UI API's adapters (ui/api/*.lua), which the engine runs once in the globals every document
-- copies, before any document; while they load, event_source(setting, event) says which settings
-- fire which event (apps/docs/modding/ui-api.md).
files["packages/content/packs/*/ui/api/*.lua"] = {
  read_globals = { "event_source" },
  globals = {
    "clock", "field", "partner", "bag", "player", "options", "battle", "versus", "story", "dialog",
    "naming", "online", "talk_wait", "carer", "commands", "option_ids", "weather",
  },
}

-- The screens' own helpers and their globals are the classic UI's (dw-ui-classic's .luacheckrc).

-- The game's sample script: the game calls tick(dt), and marker keeps its state across reloads.
files["apps/game/scripts/main.lua"] = {
  read_globals = { "input" },
  globals = { "tick", "marker" },
}

-- Story patches: the story loader gives each patch the `story` API (apps/docs/reference/shop-job.md).
files["packages/content/packs/*/story/patches/*.lua"] = {
  read_globals = { "story" },
}
