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

-- The HUD's presenter, which its view reads (ui/hud/presenter.lua, ui/hud/view.lua).
files["packages/content/packs/*/ui/hud/presenter.lua"] = {
  globals = { "hud" },
}

-- The HUD's view, which draws through the helpers its document loads before it (ui/hud/alerts.lua,
-- ui/hud/bubble.lua, ui/hud/farm.lua, ui/hud/clock.lua).
files["packages/content/packs/*/ui/hud/view.lua"] = {
  read_globals = { "hud_alerts", "hud_bubble", "hud_farm", "hud_clock" },
}

-- The partner's bubble, which draws its care alerts through ui/hud/alerts.lua.
files["packages/content/packs/*/ui/hud/bubble.lua"] = {
  read_globals = { "hud_alerts" },
}

-- The title screen's slot list, which writes a save's texts through the helper its document loads
-- before it (ui/save_slots/texts.lua).
files["packages/content/packs/*/ui/save_slots/logic.lua"] = {
  read_globals = { "slot_texts" },
}

-- The DevVago skin's need cards: the only script a skin brings, this one's own hud document links
-- it after the shared view's to draw its percentages over the panels (it wraps on_show).
files["packages/content/packs/*/ui/skins/devvago/hud/values.lua"] = {
  read_globals = { "on_show" },
}

-- The skin entry the main menu and the pause menu share, loaded into both documents.
files["packages/content/packs/*/ui/common/ui_skin_choice.lua"] = {
  globals = { "skin_choice" },
}

-- The original look's animated boxes, loaded into the menus that open and close them.
files["packages/content/packs/*/ui/common/original_box.lua"] = {
  globals = { "original_box" },
}

-- The menu panel's short fade when a document opens (only the look), loaded into the menus.
files["packages/content/packs/*/ui/common/panel_enter.lua"] = {
  globals = { "panel_enter" },
}

-- The game options the menus share, loaded into the documents that show them.
files["packages/content/packs/*/ui/common/game_options.lua"] = {
  globals = { "game_options" },
}

-- The text that shrinks to fit its room, loaded into the documents that need it.
files["packages/content/packs/*/ui/common/fit_text.lua"] = {
  globals = { "fit_text" },
}

-- The confirm and cancel prompts of a screen with a text field.
files["packages/content/packs/*/ui/common/text_field_prompts.lua"] = {
  globals = { "text_field_prompts" },
}

files["packages/content/packs/*/ui/common/talk_wait.lua"] = {
  globals = { "talk_wait" },
}

-- The carer's level, score and bar, loaded into the cleanup HUD and the achievements screen.
files["packages/content/packs/*/ui/common/carer_level.lua"] = {
  globals = { "carer_level" },
}

files["packages/content/packs/*/ui/common/touch_input.lua"] = {
  globals = { "touch_input" },
}

-- A box kept whole inside the window, loaded into the documents with a box at the original's place.
files["packages/content/packs/*/ui/common/screen_fit.lua"] = {
  globals = { "screen_fit" },
}

-- The title's pictures filling the window, loaded into the documents drawn over them.
files["packages/content/packs/*/ui/common/title_picture.lua"] = {
  globals = { "title_picture" },
}

-- A bar's value as the original's HUD digits, loaded into the versus HUD and the battle.
files["packages/content/packs/*/ui/common/hud_digits.lua"] = {
  globals = { "hud_digits" },
}

-- One bag slot (icon, name, count), loaded into the documents that list the bag.
files["packages/content/packs/*/ui/common/bag_slot.lua"] = {
  globals = { "bag_slot" },
}

-- The list helpers the menus share (a pool of rows, a scrolled window over a list).
files["packages/content/packs/*/ui/common/lists.lua"] = {
  globals = { "lists" },
}

-- What the battle and the versus HUD both draw (ui/common/battle/).
files["packages/content/packs/*/ui/common/battle/*.lua"] = {
  globals = { "battle_widgets" },
}

-- A screen split into files: each file holds one module of the screen's folder, which its main.lua
-- and the other files of the folder use; main.lua defines the document's entry points.
files["packages/content/packs/*/ui/pause_menu/**/*.lua"] = {
  globals = {
    "pause_state", "pause_tabs", "pause_options", "pause_chart_layout", "pause_chart_page",
    "pause_chart_detail", "pause_chart_requirements", "pause_player", "pause_city", "pause_clock",
    "pause_actions", "pause_vitals", "pause_perks",
  },
}

files["packages/content/packs/*/ui/battle/**/*.lua"] = {
  globals = {
    "battle_state", "battle_strip", "battle_stance", "battle_cursor", "battle_hp_bars",
    "battle_allies", "battle_damage", "battle_anger", "battle_shout", "battle_folder",
    "battle_zones", "battle_panels", "battle_finisher", "battle_end_rows", "battle_ending",
    "battle_commands", "battle_weather",
  },
}

files["packages/content/packs/*/ui/partner_menu/**/*.lua"] = {
  globals = {
    "partner_state", "partner_slots", "partner_status", "partner_meters", "partner_tech",
    "partner_extras", "partner_traits", "partner_pages",
  },
}

files["packages/content/packs/*/ui/collections/*.lua"] = {
  globals = { "collection_medals", "collection_cups" },
}

files["packages/content/packs/*/ui/main_menu/*.lua"] = {
  globals = { "main_menu_language", "main_menu_press" },
}

-- The game's sample script: the game calls tick(dt), and marker keeps its state across reloads.
files["apps/game/scripts/main.lua"] = {
  read_globals = { "input" },
  globals = { "tick", "marker" },
}

-- Story patches: the story loader gives each patch the `story` API (apps/docs/reference/shop-job.md).
files["packages/content/packs/*/story/patches/*.lua"] = {
  read_globals = { "story" },
}
