# Interface API

What the game offers to the interface documents (`ui/<screen>/`) and what it accepts from them, screen by screen. A
skin or a mod that remakes a screen works against this list: what is here is stable within a major version, what is
not here can change without notice. How the documents are loaded and drawn is in [UI](../architecture/ui.md); the
style of each screen, in [skins](skins.md).

## Settings, commands, states, options and arguments

- A **setting** is a value that the game publishes and the document reads with `ui.setting("name")`. When it changes,
  the document receives `on_setting(document, name)`.
- A **command** is what the document sends with `ui.send(commands.Name, value)` and the game handles: open a menu, use
  an item, save; an option it changes goes as `ui.send(option_ids.Name, value)`. Both tables come from the contract
  (`ui/api/commands.lua`), and the game's own documents never send a name written as a string. A command the game does
  not know is left in the log as a warning, not lost silently.
- A **state** is what the document reports with `ui.report("name", value)` and the game reads when it needs it: for
  example whether a page is showing a 3D model right now. The last value holds; it is not a request that the game
  handles once like a command.
- An **option** is a player setting (those of "Options"): the document reads it as a setting and changes it by sending
  its name with the new value.
- An **argument** is a value with which another document shows this one: `ui.show("name", modal, {key = value})`
  passes it and the document reads it in `on_show(document, args)`. `args` is always a table (empty if there are no
  arguments) and only carries yes/no values, numbers and texts. That way a menu tells the next one where to start
  without going through a game setting.

In a name, `<n>` is a number from 0 and `<id>` an identifier (lowercase, digits and `_`). So `hud.meter.<n>.value`
covers `hud.meter.0.value`, `hud.meter.1.value`...

## Engine functions and editor help

- A **function** is part of the engine's own API, the same in all documents: the `ui` table, `hooks`, `t`,
  `document_name`, the handlers the document defines (`on_show`, `on_tick`...) and the methods of its elements
  (`Element:set_class`) and events. Without a signature it is a read-only field. A test checks that what is declared
  is exactly what the engine gives.
- `packages/content/schemas/ui_api/ui_api.d.lua` has those functions and those of the API namespaces with their parameters, for
  the Lua server (LuaLS): add the folder to `workspace.library` in your `.luarc.json` and the editor completes names
  and types. The tests generate it together with this page.

## API namespaces: queries, actions and events

Besides the loose settings, the interface has named namespaces (`clock`, `field`, `partner`, `bag`, `player`,
`options`, `battle`, `versus`, `story`, `dialog`, `naming`) that any document uses the same way, whether it is from the
built-in interface or another:

- A **query** reads the game and returns a new table: `partner.status()`, `bag.slot(3)`, `clock.now()`. Changing that
  table changes nothing in the game.
- An **action** asks the game for something: `bag.use(3)`, `options.set("digital_time", false)`. It checks its
  arguments and returns `true`, or `false` and why; the game checks it again and answers with an event.
- An **event** arrives at the functions the document registers with `hooks.on("bag.changed", function)`. The function
  receives a table with `version` (that of the event's table), `name` (the setting that changed) and `value`, and the
  document. `hooks.off` removes it; a document registers at most 64. Events also arrive at hidden documents: a screen
  that only draws while it is visible checks with `ui.is_visible(document_name)`.

The namespaces live in `ui/api/<namespace>.lua` of the game pack and are loaded once, before any document. What the
"Improvements" that are turned off hide is also hidden here: `partner.extras()` gives `nil` if the player has turned
off the status extras.

## Layout

A screen that is laid out in two ways asks which one the skin wants with `ui.layout("option")`, which gives the value
the skin sets for that option on that screen or `nil` (`skin.yaml`, `layout:`; see [skins](skins.md)). Scripts do not
ask for the skin's id (`ui.setting("ui_skin")`) or its classes to decide the arrangement.

## Ids and tiers

Besides its name, each entry has a stable numeric id, so that a UI written in another language, or one built for a
small console, can talk to the game without strings. `packages/content/packs/ui/contract.ids` keeps them: one line per
entry with its id, screen, kind and name. The file only grows. A new entry gets the next id, an entry the contract no
longer has stays in the file marked `retired`, and an id is never given to another entry. Moving an entry to another
screen counts as a new entry. Run `python3 packages/tooling/codegen/ui_contract.py ids` after changing the contract;
the build fails while the file is stale, and the CI's lint fails when a change drops a line or renumbers one.

A backend is told which screen to open by its index, which the same file keeps after the entries (`screen`, index,
name) and `dwe_ui_contract.h` and `ui_api.d.ts` give by name too. A screen whose entries belong to a namespace that
others use as well (the naming box reads `naming`) has no file of its own: it is in `screens:` of `contract.yaml`, with
what it shows and what it uses. The game may know a screen by an older name than the contract's
(`UiDesc::screenAliases`).

`packages/tooling/ci/contract_names.py`, part of the lint, reads the names the game's sources publish and the
interfaces' scripts read or send, and fails on each one without a row in the contract: without one a setting has no id,
and a backend other than the documents' never gets it. `contract_names.yaml`, next to it, lists the few names that stay
out, each with its reason. A placeholder is a whole part between dots.

The build writes the contract as C data next to `CommandId.hpp`: `dwe_ui_contract.h` with an `EntryId` per entry
(`EntryId.hpp` for C++), the key type (an entry and up to three placeholder indices), one descriptor per entry (kind,
value, index bounds, rate, screen, tiers) and a hash of everything a backend relies on. The key and descriptor types
are fixed in `packages/ui_backend/include/dwe_ui_types.h`, which the header includes. A UI built for another hash
must not start. `ui_contract.py ts` writes the same names, value types and ids for TypeScript in
`packages/content/schemas/ui_api/ui_api.d.ts`.

An entry can say more than its value, and all of it is optional:

| Field | Meaning |
|---|---|
| `id` | pins the id the entry already has in `contract.ids`; a different one fails |
| `index` | per placeholder: the highest `<n>`, an id set or `any` (`index: [8, bar_field]`) |
| `number`, `unit`, `min`, `max` | a Number as `int`, `real` (the default), `q16` or `q8` fixed point, in a unit such as `px`, `seconds` or `world`, within a range |
| `text`, `set`, `max` | a Text as a text `key`, an `enum` of a closed id set, an `asset`, or a `literal` (the default) of at most `max` bytes |
| `rate` | `frame`, `change` (the default) or `demand` (the default of queries and actions) |
| `tiers` | the platforms that answer it: `T0` (retro, fixed memory), `T1` (mobile and handheld), `T2` (desktop), `T3` (web) |
| `fields`, `max` | what a query or an action that gives a Table gives back (see [results](#results)) |

The id sets are at the top of `contract.yaml` (`id_sets`): closed lists of values, the names of a kind (`of: Option`),
or open sets the game fills at start with room for `max` of them (species, interfaces). A screen file may set the
`tiers` of all its entries; without it every entry is on all four, except queries and actions, which wait on T0 until
the game answers them there. The T0 build keeps only its entries, packed in 8 bytes each and without names:
`ui_contract.py size` prints the table's size for both profiles.

## Results {#results}

Every query and action whose value is `Table` says what the table holds, so an editor completes it and a UI in another
language reads it without guessing:

```yaml
  - kind: Query
    name: "partner.techniques"
    value: Table
    max: 3
    fields: [slot:int, name:key, mp:int, target?.x:real, target?.y:real, marks*4:bool]
```

A field is a name and a type: `bool`, `int`, `real`, `text`, `key` (a text key), `asset`, `any`, or a closed id set. A
dot goes into a table of its own (`target.x`). After a name, `*4` is a list of at most 4, `*any` a list with no stated
limit and `*0-4` a list whose first index is 0, and `?` says it may be missing. `max` on the entry makes the result a
list of rows. A result that can be `nil` ends in `?` in its signature.

The Lua definitions (`ui_api.d.lua`) get a class per result, `ui_api.d.ts` an interface, and the C data one
`dwe_ui_result` with its `dwe_ui_result_field`s; there every event has one too (`version`, `name`, `value`). The names
and types are in the contract's hash. A test asks the game's adapters every query, with the settings empty and full, and
compares what comes back.

## Versions

The interface API carries its own version, apart from the [Lua API](lua-api.md): a minor version adds names, a major
one removes some or changes what they mean. While it is 0.x it describes what the screens use today and may move
between game versions.

| Version | Changes |
|---|---|
| 0.68.0 | The option `nature_volume` (0 to 10, 7 by default): the volume of the [ambience of the maps](../modules/game/ambience.md), and `island_nature` (on by default): whether the original's maps have it too |
| 0.67.0 | The options `living_maps` and `camera_depth`: what moves on the maps drawn in layers, and their depth as the camera moves |
| 0.66.0 | The deck builder of the card duels: the screen `card_deck` with its settings (`card_deck.*`) and its command `card_deck_action`. The pack shop puts a card in the deck: `card_market.deck`, `card_market.card.<n>.in_deck`, the action `deck` and the note `in_deck` |
| 0.65.0 | The pause box has entries of its own: its argument `options`, whether the options can open from this pause (not in a battle, a script or a scene). `options.list()` no longer gives the 26 options that everyone has on; `options.list("developer")` does, for the developer menu. The safe area of a phone: `safe_area.left`, `safe_area.top`, `safe_area.right` and `safe_area.bottom`, in pixels |
| 0.64.0 | The world map: the settings of the new screen (`world_map.level`, `label.<n>`, `badge.<n>`, `plate`, `card`, `way.<n>`, `route`, `filter.<n>`, `search_*`...), six commands (`world_map_tool`, `world_map_level`, `world_map_filter`, `world_map_way`, `world_map_result`, `world_map_player`) and three reports with which a skin tells the game its colours, its names' widths and where its panels are ([how it works](../modules/apps/game.md#world-map)). All that the map published before stays. `Element:text_width` measures a text in its font |
| 0.63.0 | Classic or Retail: `options.style()` and `options.set_style(style)` over the style group, whose options have a `classic` and a `retail` value in `options.list()`; `options.follows_host(name)`: whether the co-op host sets the option (`options.host.<name>`); the options `map_art` and `item_art`; the `styles` notice of `software_notice` |
| 0.62.0 | The shop of card packs (`card_market.*`) with a row and an id for each setting, and its command `card_market_action`; the option `card_shop`; `options.available(name)`: whether the content an option switches is installed (`options.available.<name>`) |
| 0.61.0 | `ui.frames()`: the frames drawn so far, so a timed page counts only the time it was on screen; the card table (`card_duel.*`) with a row and an id for each setting |
| 0.60.0 | `title.hour`: the hour of the player's computer as the title shows (0 to 23), for a first screen that follows the time of day |
| 0.59.0 | Every screen the game shows has its own in the contract, with its index in `contract.ids`: also the 12 whose entries are a namespace's (`story_textbox`, `naming_box`, `pause_box`, `panel_home`, `care_hud`, `care_achievements`, `bug_report` and the five online ones). `save_slots` declares its `fresh` argument. `options.value_of` also takes an option's name. A backend of the C header gets screen arguments, event fields, query answers and actions by the contract's keys, and text keys, enums, assets and whole numbers as such when it asks for them ([answers](../architecture/modules.md#ui-answers)) |
| 0.57.0 | The settings the classic interface already read without a row are in the contract, with an id each: the shops, the trades, the co-op lobby, the save slots and the save machine, the title and the new game, the item keeper, the discard box, the jukebox, the collections' rows, the world map, the training boxes, the curling, the cup registration and its bracket, the fishing, the egg box, the numbers on the field and the developer menu |
| 0.56.0 | Every query that gives a table says its fields in the contract ([results](#results)), with a class each in the Lua definitions and an interface in TypeScript; `bag.slot()` gives `care`, as the contract already said |
| 0.55.0 | The player page's tool slots as data: `player.tools()` (id, owned, sprite, icon, icon_rect, gauge, gauge_full) from the settings `player.tool.count` and `player.tool.<n>.<id>`; more than four tools page by four; the poop kit's field hint in `carer.state()` (`hint`, `hint_x`, `hint_y`, `hint_angle`; settings `poop_care.hint*`) and the `scoop` action's glyph for `set_prompt`; the Carer entry of `pause_menu` (class `has-top-row` on the panel in the original's grid) that opens `care_achievements` on its new `carer` section (level, next reward, clean streak and Master Carer medal), with `carer.next_reward()`, `streak` and `streak_next` in `carer.state()` (settings `poop_care.streak*` and `poop_care.next_reward.*`); each achievement's reward in `carer.achievements()` (`reward`; settings `poop_care.achievement.<n>.reward.*`); and `field.panels_shown()`, whether the field's status panels show (setting `hud.shown`) |
| 0.54.0 | `Element:pixel_ratio()`: the window's pixels in one dp, so a script can put a box on whole pixels (the HUD's need bubble keeps its shape as the partner walks) |
| 0.53.0 | The touch buttons' size and opacity and the screen's refresh rate: the options `touch_scale`, `touch_opacity` and `refresh_rate`, and the settings `touch.available` and `refresh_rate.available` that tell whether the run has touch buttons or a refresh rate to ask for |
| 0.52.0 | `ui.upper` and `ui.lower` take an optional language and write capitals as it does (Turkish İ and ı, Greek capitals without accents), and know Vietnamese letters |
| 0.49.0 | The `weather` namespace: `weather.battle()` gives the field's weather in the battle under way (`kind`, and the specialties it favours, `up`, and hinders, `down`, as text keys), from the settings `battle.weather.kind`, `battle.weather.up.<n>.name` and `battle.weather.down.<n>.name`; the `weather_effects` option |
| 0.50.0 | The settings `partner.weather.likes` and `partner.weather.dislikes`: the weather the partner's species likes and dislikes, for the status page (the `weather_effects` option) |
| 0.48.0 | The partner menu's `traits` page: the settings `partner.traits.on` (the ruleset has traits) and the list `partner.trait.<n>` with `id`, `name` and `description` (the text keys `trait_names.<id>` and `trait_descs.<id>`) and `species` (the form it comes from); the player page's `perks` tab: the settings `player.perks.on` (the ruleset has player level perks) and `player.perks.level.<n>` for levels 1 to 10, each a `key=value` list of the perks that level sets (text keys `pause_menu.perk.<key>`) |
| 0.51.0 | `partner.profile.level`, the partner's stage (1 Fresh to 6 Mega), and `evolution_notice.stage`, the new form's stage once the evolution scene draws it, for their stage badges, coloured from the skin's stage colour table (`.stage-<stage>` classes, see [skins](skins.md#stage-colours)) |
| 0.47.0 | `carer.achievements()` gives each achievement that counts something its `progress` and `goal` (nil for one without a counter), from the settings `poop_care.achievement.<n>.progress` and `poop_care.achievement.<n>.goal` (-1 for none); the `care_achievements` screen becomes a list with a detail card and sections |
| 0.46.0 | The `collections` screen joins the contract: its `collections.medals.*` and `collections.cups.*` settings, the `page` argument and the `collections.cup_filter` report. Opened from the arena counter (`counter` argument), confirm sends `collections_enter_cup` with the cup's id (`collections.cup.<n>.id`) and the counter's refusal comes back as the `collections.notice` text key, with `collections.notice_count` bumped each time. The `collections.medal` report names the held base medal the game turns in 3D in the medal card |
| 0.45.0 | Damage arrows: `battle.numbers()` gives each number an `advantage` (2 and 1 for an advantage, -1 and -2 for a disadvantage, 0 for none or with the new `damage_arrows` option off), from `battle.damage.advantages`. The `wild_evolution` option ([battle](../modules/game/battle.md#ruleset-extras)). The versus strip's added specialty icons: `versus.f.<n>.menu.<n>.icon_image` and `icon_images` in `versus.fighters()` |
| 0.44.0 | The techniques packs add: `partner.technique.pages` (the grid's pages of 56 cells; cells 56 onwards hold them), `partner.technique.row.<n>.special` (each row's specialty past the first page) and `partner.specialty.<n>.name` / `icon` (a ruleset's added specialties); `battle.menu.<n>.icon_image` and `icon_image` in `battle.commands()`: an added specialty's icon |
| 0.43.0 | `player.city.ids`: the City tab's residents by species id, so a roster's pack species finds its chart cell by id |
| 0.42.0 | `options.value_of(option, value)`: the value an option takes for a published value, by its rules as `options.list()` gives them, the rules `options.get` applies; a screen that lists rows of its own beside the game's options reads them alike |
| 0.41.0 | Every command the game's screens send joins the contract, each on its screen: the title (`main_menu`: `play`, `continue`, `erase`, `versus`, `title_options`, `title_skin_picker`, `title_landing`; `save_slots`, `new_game_mode`, `new_game_rules`, `new_game_randomizer`), the field's boxes (`sleep_menu`, `save_machine`, `egg_box`, `destination_choice`, `fishing_bait`, `world_map`), the shops (`shop_menu`, `shop_haggle`, `shop_job_rules`, `card_shop`, `merit_shop`, `item_keeper`, `jukebox`, `trade_menu`, `discard_menu`, `tournament_schedule`), the touch console's `ds_settings` and the hidden `dev_menu` (`dev_menu_run`, `dev_menu_close` and the switches `dev_tools` and `free_exploration`); the co-op lobby's `coop_open`, `coop_connect` and `coop_close`, the battle's `battle_throw` and the old `minimap_visible` option. An addon's `ui.send` now lets them through too. `ui/api/commands.lua` also names every option by its id in the `option_ids` table: `ui.send(option_ids.Vsync, true)` |
| 0.40.0 | The `bird_transport` screen joins the contract: its `bird.*` settings and the `bird_action` command. The `commands` table (`ui/api/commands.lua`, generated) names every command by its id: `ui.send(commands.BirdAction, "up")` |
| 0.39.0 | `set_prompt` takes `key:<name>` (`key:enter`, `key:backspace`): that key itself, on the keyboard only; `help_prompt` in `options.list()`: the action whose control `{key}` in the option's help names |
| 0.38.0 | `free_exploration` and `dev_tools` leave the `pause_menu` options: they are developer switches, in the hidden developer menu (Ctrl+Shift+F9); the `coop_duel` screen for friendly duels between co-op players, with its `coop_duel.*` settings and the commands `coop_duel_challenge`, `coop_duel_answer` and `coop_duel_cancel`; the `carer` namespace: the poop cleanup's bag, prompt and carer score in `carer.state()` with `prompt_x` and `prompt_y` (settings `poop_care.prompt_x` and `poop_care.prompt_y`: where on the window the pile or bin the prompt is for stands), its notices in `carer.notice()`, `carer.achievements()` and `carer.legacy()`, the events `carer.changed` and `carer.notice`, and the `care_hud` and `care_achievements` screens; the evolution's notices: the `evolution_notice` document with `evolution_notice.cancel`, `evolution_notice.fill` and `evolution_notice.life`; `partner.evolution.hours_left` and `partner.life_short` on the partner page; `evoreq.random` for the random eligible evolution; the options `hold_to_cancel_evolution`, `evolution_timer_info` and `random_eligible_evolution`; `hard` as a value of the `difficulty` option; the `battle_start_stance` setting (the Game tab's Starting stance option), and `battle.command` taking a stance during a Folder battle's opening; removed the options `choice_cancel_closes`, `fair_sickness_chance`, `fair_evolution_average`, `fair_move_forgetting`, `fair_card_stock` and `art_fixes`: those bugs of the original are always fixed |
| 0.37.0 | `helper` in `battle.state()`: a co-op guest whose partner is not in the fight, whose strip hints its cheer key |
| 0.36.0 | How the host's battle ended on a co-op guest's end box: `coop_battle.outcome` (victory, fled or defeat), which the `coop_battle` headline names instead of the battle's invitation |
| 0.35.0 | The ally a co-op guest's next item flies to: `battle.ally.<n>.throw_target` and `throw_target` in `battle.allies()` (the skins light that ally's card with the class `throw-target`), and `bag.throw_pick`, set while the bag is a guest's battle bag whose Q and E pick it (the bag shows that hint) |
| 0.34.0 | The graphics notice's reason: `software_notice.kind`, `software_notice.reason` and its values `software_notice.<value>` ([graphics diagnosis](../architecture/graphics-diagnosis.md)) |
| 0.33.0 | The Folder battle's order panel: `battle.folder()` and its `battle.folder.*` settings (the active order, its phase, the waiting orders, the target, each waiting order's foe, the defense bar and the break, the stance, the commit point, the foes' letters and which foes the orders aim at, the move that replaced an order), and the `battle_system` option and the `strip` skin layout option ([Folder battle](../architecture/folder-battle.md)); each co-op ally's current order (`order_key` in `battle.allies()`) |
| 0.32.0 | Software mode ([software mode](../architecture/software-mode.md)): the options `auto_quality`, `render_scale` and `frame_limit`, and the `software_notice` notice with the `software_mode` setting |
| 0.31.0 | The partner menu marks the partner's boosted technique (`partner.technique.<n>.boosted`, `partner.technique.choice.<n>.boosted`: its power and MP are already the boosted ones), and the `boosted_techniques` option arrives ([battle](../modules/game/battle.md#boosted-techniques)) |
| 0.30.0 | The field's need meters and danger alert: `partner.gauges()` (hunger, the toilet and tiredness as they build up: `hud.gauge.<n>.label`, `need`, `value`, `max` and `fill`), `field.dangers()` and its event `field.danger` (the marks over the wild monsters that would crush the partner: `hud.danger.<n>.visible`, `x`, `y` and `hud.danger.revision`), and the options `need_meters` and `danger_alert` |
| 0.29.0 | The `coop_battle` screen tells a player who cannot close the end box whom it waits on (`coop_battle.waiting`, the starter's `coop_battle.starter.name`, `name_key` and `number`) |
| 0.28.0 | Game variants: `options.variant()` names the variant of the game being played (its mode's name key, nil at the title) and `options.locked(name)` says whether that variant fixes an option (`options.variant` and `options.locked.<name>` settings); `options.set` refuses a fixed option ([game variants](../architecture/game-variants.md)) |
| 0.27.0 | The room shows the host's co-op difficulty before a guest readies (`online.current.coop_difficulty`, `online.room()` `coop_difficulty` and `coop_difficulty_key`), and the `coop_open_to_join` option arrives: whether a co-op game the player hosts takes new players once under way, applied at once to the room it hosts |
| 0.26.0 | Nine languages: the naming box turns pages of letters (`naming_box.pages`, `naming_box.page`, `naming_box.page_name`, `page` in `naming.state()`), and `ui.upper` and `ui.lower` know accented, Greek and Cyrillic letters |
| 0.25.0 | The co-op tag says when a player trains at the gym (`coop_hud.tag.training`, `coop_hud.tag.<n>.training`) |
| 0.24.0 | A game in progress takes players: the room list shows a game under way that has a seat as `in_progress` (`online.list()` rooms gain `in_progress`), the room says whether its game is under way and whether it takes new players (`online.current.in_progress`, `online.current.open_to_join`, `online.room()` `in_progress` and `open_to_join`), and the host opens or closes it to new players (`online.set_open_to_join`, `online_open_to_join`) |
| 0.23.0 | Every partner fights in a co-op battle: an ally's card counts down its revive (`battle.ally.<n>.revive_seconds`, `revive_seconds` in `battle.allies()`), and the `coop_battle` screen shows each fallen partner's countdown (`coop_battle.fighter.<n>.revive_seconds`) and lets the player pick the partner its items fly to (`coop_battle.target`, the `coop_battle_target` command). The `coop_difficulty` option arrives (off, standard or hard) |
| 0.22.0 | The `coop_trade` screen trades items between two co-op players: the phase (`coop_trade.phase`), the other player (`coop_trade.other.*`), this player's bag (`coop_trade.bag.<n>.*`), both offers (`coop_trade.own.<n>.*`, `coop_trade.their.<n>.*`) and both ready marks, with the commands `coop_trade_answer`, `coop_trade_add`, `coop_trade_take`, `coop_trade_confirm` and `coop_trade_cancel`. The `coop_hud` tag says when the other player can be asked (`coop_hud.tag.trade`) |
| 0.21.0 | Rooms of up to four players: each member says when its seat is taken while its connection is still being set up (`online.member.<n>.arriving`), and the co-op HUD shows a tag over each of the other players (`coop_hud.tag.<n>.*` for the second and third) |
| 0.20.0 | Both partners fight in a co-op battle: the battle screen lists the other players' partners fighting beside this player's (`battle.ally.<n>.*`, `battle.allies()`), and its partner, strip, finisher and bag are this player's own. The `coop_battle` screen gains the role `ally`, the fighters' MP, side and whether one is this player's (`coop_battle.fighter.<n>.mp`, `.max_mp`, `.side`, `.mine`); orders and items go to this player's own partner |
| 0.19.0 | The `coop_battle` screen shows the host's battle on a co-op guest's screen: its role (`coop_battle.role`), phase, the fighters' life (`coop_battle.fighter.<n>.*`), the starter's orders (`coop_battle.order.<n>.*`) and the items of its own bag it can throw (`coop_battle.item.<n>.*`), with the commands `coop_battle_order`, `coop_battle_cheer`, `coop_battle_item` and `coop_battle_close` |
| 0.18.0 | Rooms show real data: `online.room()` follows the room's phase as the network keeps it (open, connected, ready, playing, closed), and a guest sees the host's name. Listed rooms carry the host's name and mode, rooms already playing leave the list, and the list can say it was refreshed too often (`list_limit`). The online profile's relay only (`online.profile().relay_only`, `online.set_relay_only(on)`, command `online_profile_relay`) connects rooms through the server's relay so the other player never learns this machine's address. New errors: `server_refused`, `no_relay`, `list_limit` (online) and `versus.error.refused`, `versus.error.no_relay` |
| 0.17.0 | The `online` namespace arrives: the public room list (`online.list()`), the room the player is in (`online.room()`), the modes (`online.modes()`) and the screens' state (`online.state()`), with their steps (`online.host`, `online.join`, `online.join_by_code`, `online.quick_match`, `online.set_ready`, `online.start`, `online.leave`...) and the `online.changed` event. The room steps are the co-op lobby's commands (`coop_host`, `coop_join` with a code, `coop_ready`, `coop_start`). The player's online profile (`online.profile()`, `online.icons()`, `online.save_name`, `online.set_icon`) and `online.retry` after a failure. The new screens `online_hub`, `online_profile`, `online_status`, `online_rooms` and `online_room` only read through it. The `coop_hud` screen shows the co-op game's tag over the other player (`coop_hud.tag.*`) and its notices (`coop_hud.notice.*`) |
| 0.16.0 | The improved shop job: the bar gains `shop_job.top`, `shop_job.bonus`, `shop_job.bonus_icon`, `shop_job.bonus_icon_rect`, `shop_job.tier` and `shop_job.improved` (also in `field.shop_job()`), and the `shop_job_rules` command (the ? button that opens the rules panel). The `shop_job_mode` option arrives. The new screens `shop_haggle` and `shop_job_rules` are described in the [job's reference](../reference/shop-job.md#interface) |
| 0.15.0 | The `story` namespaces arrive (the story's text box: `story.textbox()`, `story.choice()`, `story.input()`; the actions `story.advance`, `story.choose` and `story.cancel`; the events `story.changed`, `story.text` and `story.input`), `dialog` (the save dialog: `dialog.state()`, `dialog.options()`, `dialog.answer`, `dialog.cancel`, the event `dialog.changed`) and `naming` (the name box: `naming.state()`, `naming.cell`, `naming.write`, `naming.erase`, `naming.accept`, the event `naming.changed`). New settings `story_textbox.speaker`, `speaker_kind`, `options`, `first_option`, `input` and `page`, and the commands `story_advance`, `story_choose`, `story_cancel`, `naming_write`, `naming_erase` and `naming_accept`. The `story_textbox`, `dialog` and `naming_box` screens only read through them. An addon only sends them while its box is waiting for the player |
| 0.14.0 | The `battle` namespace arrives: the battle state, the fighters, the command strip, the finisher, the opening, the numbers, the enemies' bars, the shout, the end box and what a cup battle shows (`battle.match()`), with its actions (`battle.command`, `battle.charge`, `battle.open_bag`, `battle.close_bag`, `battle.close`, `battle.end_count`, `battle.end_counted`) and events (`battle.started`, `battle.ended`, `battle.phase`, `battle.changed`...). The `battle` and `tournament_match` screens only read through it. The `versus` namespace arrives: each view of online versus (`versus.state()`, `versus.setup()`, `versus.lineup()`, `versus.fighters()`, `versus.score()`...), its steps (`versus.step`, `versus.pick`) and its event (`versus.changed`); the `versus` screen only reads through it and through `battle.intro()`. An addon only sends the battle commands at their moment: those of the battle in the `fight` phase, closing the bag with the bag open and those of the end box in the `end` phase |
| 0.13.0 | The `battle` screen arrives with the command strip (`battle.menu.<n>.*`, with `mp_cost`, the MP each technique costs), the fighters' bars and what the battle sends back |
| 0.12.0 | The notices enter the contract: `pause_box`, `field_item_notice`, `award_notice`, `fishing_notice`, `save_indicator`, `money_box`, `lives_box` and `ui_notice`, with their settings and commands |
| 0.11.0 | Plugins (addons of type `plugin`, [interfaces](ui-addons.md)): documents on top of any interface. Option `ui_plugins` and setting `ui_plugins.count` |
| 0.10.0 | Interface addons ([interfaces](ui-addons.md)): `ui_addon`, `ui_addons`, `ui_addon.name.<id>`, `ui_addon.safe`, `ui_addon.problem` and `ui_addon_reload`; the `ui_notice` notice. An addon's `ui.send` only lets the contract's commands and options through |
| 0.9.0 | The engine's own API (`ui`, `hooks`, `t`, `document_name`, the `on_*` handlers and the methods of elements and events) enters the contract as functions. Definitions for the Lua server are generated in `packages/content/schemas/ui_api/ui_api.d.lua` |
| 0.8.0 | Screens: the game asks for a screen and the active interface decides which document shows it. The default interface is described in `ui/addon.yaml` of the game pack |
| 0.7.0 | States arrive (`ui.report`): the menus tell the game which 3D portrait to draw (`pause_menu.portrait`, `pause_menu.medal`, `partner_menu.portrait`) instead of the game reading their classes |
| 0.6.0 | The `clock`, `field`, `partner`, `bag`, `player` and `options` namespaces arrive with their queries, actions and events, and `hooks.on`/`hooks.off`. The HUD and the menu options already read through them |
| 0.5.0 | The HUD reads its rules from the game: `hud.clock.night`, `hud.clock.phase` and `hud.meter.<n>.mood`. Its script is split into `presenter.lua` (what it shows) and `view.lua` (how it draws it) |
| 0.4.0 | The `skin_picker` screen arrives, the first-startup box that asks for the skin: `ui_skin`, `ui_skin_preview` and `skin_picker_done` |
| 0.3.0 | The arguments of `ui.show` and `on_show(document, args)` arrive. `pause_menu.start_entry` goes away: the partner menu passes `entry` to the pause menu on returning |
| 0.2.0 | `ui.layout` arrives. `pause_menu.evolutions` and `open_evolutions` go away, the partner menu's evolutions tab that no skin uses any more, and the partner menu's `ui_skin` option, which now asks for its layout |
| 0.1.0 | The list of what the HUD, the pause menu and the partner menu use today |

The list comes from `packages/content/packs/ui/contract.yaml` and its screen files, from which `packages/tooling/codegen/ui_contract.py` generates the game's table, its command ids and `ui/api/commands.lua`. A test compares it with this page, with
`packages/content/schemas/ui_api/ui_api.json` (the same list for tools and editors) and with what each screen's scripts read and
send; `DWE_WRITE_API_DOC=1` when running the game's tests rewrites both. For now it covers the HUD, the pause menu, the
partner menu, the startup's skin box, the notices, the battle (with what a cup battle shows), online
versus, the online rooms, the co-op game's tag and notices and the story boxes (the text box, the save dialog and the name box); the rest of the screens comes later.

## Reference

<!-- ui-api:generated -->
UI API version: **0.68.0**.

### Screens without entries of their own

| Screen | What it shows | What it uses |
|---|---|---|
| `story_textbox` | The story's text box: what a character says, line by line, and its choices. | `story` |
| `naming_box` | The box that names the player or the partner, with its grid of letters. | `naming` |
| `panel_home` | The home of the lower half of a folded screen: the date and the menu's entries as touch buttons, while no menu is open there. | `clock`, `pause_menu` |
| `care_hud` | The carer's level and experience over the field, and what a care task just gave. | `carer`, `field` |
| `care_achievements` | The carer's achievements and rewards, over the pause menu. | `carer` |
| `bug_report` | The notice that a problem report was written, for a moment. | — |
| `online_hub` | The online menu: the player's profile and the rooms. | `online` |
| `online_profile` | The player's online name, icon and privacy. | `online` |
| `online_rooms` | The public rooms, with the search, the filters and a new room. | `online` |
| `online_room` | The room the player is in: its players, its modes and who is ready. | `online`, `options` |
| `online_status` | What the connection is doing: joining, waiting or why it failed, with its way out. | `online` |

### `ui`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `ui.setting(name: string): any` | function | number or text | The value of a setting the game publishes; nil if it does not publish it. |
| `ui.send(name: string, value: any?)` | function | — | Sends a command to the game, which handles it once. |
| `ui.report(name: string, value: any?)` | function | — | Tells the game a state; the game reads the last value when it needs it. |
| `ui.show(screen: string, modal: boolean?, args: table?)` | function | — | Shows a screen; modal takes the navigation. args reaches its on_show. |
| `ui.hide(screen: string)` | function | — | Hides a screen. |
| `ui.is_visible(screen: string): boolean` | function | yes/no | Whether a screen is visible. |
| `ui.layout(option: string): string?` | function | text | The value the skin gives a layout option on this screen; nil without one. |
| `ui.prompt(action: string): string` | function | text | The name of the control that performs an action on the device in use. |
| `ui.device(): string` | function | text | The device in use: keyboard_mouse or gamepad. |
| `ui.gamepad_family(): string` | function | text | The family of the gamepad in use. |
| `ui.frames(): number` | function | number | The frames drawn so far: after a slow one, on_tick runs many times before the next. |
| `ui.languages(): string[]` | function | table | The languages the player can choose. |
| `ui.upper(text: string, language?: string): string` | function | text | The text in capitals, accented, Vietnamese, Greek and Cyrillic letters too (`string.upper` only knows ASCII), as the language writes them (Turkish İ, Greek without accents): the one given, else the player's. |
| `ui.lower(text: string, language?: string): string` | function | text | The text in small letters, in the same alphabets and languages. |
| `ui.skins(): string[]` | function | table | The skins the player can choose. |
| `ui.skin_name_key(id: string): string` | function | text | The text key of a skin's name; empty if it does not exist. |
| `ui.cue(name: string): boolean` | function | yes/no | Plays box_open, box_close or confirm; false for any other name. |
| `t(key: string, args: table?): string` | function | text | The text of a key in the player's language, with its placeholders filled in. |
| `document_name` | function | text | The name the interface loaded the document with. |

### `hooks`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `hooks.on(event: string, handler: fun(event: table, document: Element))` | function | — | Calls handler each time the event arrives; up to 64 per document. |
| `hooks.off(event: string, handler: function)` | function | — | Stops calling handler for that event. |

### `document`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `on_show(document: Element, args: table)` | function | — | Called by the interface when the document is shown. |
| `on_hide(document: Element)` | function | — | Called by the interface when the document is hidden. |
| `on_setting(document: Element, name: string)` | function | — | Called by the interface when a setting changes, with the document visible. |
| `on_action(document: Element, action: string): boolean?` | function | yes/no | A navigation action (confirm, cancel, menu...); true if the document handles it. |
| `on_tick(document: Element, seconds: number)` | function | — | Every frame while the document is visible. |
| `on_device(document: Element)` | function | — | The device in use changed. |
| `on_language(document: Element)` | function | — | The language changed. |

### `Element`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `Element:valid(): boolean` | function | yes/no | Whether the element exists. |
| `Element.id` | function | text | Its id (a read-only field). |
| `Element:get(id: string): Element` | function | table | The element with that id inside this one. |
| `Element:set_text(text: string)` | function | — | Sets its text. |
| `Element:set_prompt(action: string, icon: boolean?)` | function | — | Turns it into the picture of the control that performs the action; `key:<name>` (`key:enter`, `key:backspace`) is that key itself, on the keyboard only. |
| `Element:set_prompt_text(text: string, original: boolean?)` | function | — | Sets a text with its {prompt:action} marks drawn as controls. |
| `Element:text(): string` | function | text | Its content. |
| `Element:set_class(name: string, on: boolean)` | function | — | Adds or removes a class. |
| `Element:has_class(name: string): boolean` | function | yes/no | Whether it has a class. |
| `Element:attribute(name: string): string?` | function | text | The value of an attribute; nil without one. |
| `Element:set_attribute(name: string, value: string)` | function | — | Sets an attribute; not an event one (on...). |
| `Element:set_property(name: string, value: string)` | function | — | Sets a style property. |
| `Element:remove_property(name: string)` | function | — | Removes a property that set_property set. |
| `Element:rect(): number, number, number, number` | function | number | Its box in dp from the window's corner: left, top, width and height. |
| `Element:pixel_ratio(): number` | function | number | The window's pixels in one dp, to put a box on whole pixels. |
| `Element:text_width(text: string): number` | function | number | How wide a text would be in its font, in letters' sizes (em). |
| `Element:focus()` | function | — | Gives it the focus. |
| `Element:has_focus(): boolean` | function | yes/no | Whether it has the focus. |
| `Element:click()` | function | — | Presses it. |
| `Element:scroll_to_top()` | function | — | Scrolls a list back to the top. |

### `Event`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `Event.type` | function | text | The event's type (a read-only field). |
| `Event.wheel` | function | number | How far the wheel turned, positive downward (a read-only field). |
| `Event:stop()` | function | — | Stops the event from bubbling up. |

### `hud`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `hud.revision` | setting | number | Goes up each time the field state below changes. |
| `hud.shown` | setting | yes/no | Whether the field's status panels are shown. |
| `safe_area.left` | setting | number | How far the screen's cut-out or a system bar reaches into the window from the left, in pixels; 0 on a desktop. |
| `safe_area.top` | setting | number | The same from the top. |
| `safe_area.right` | setting | number | The same from the right. |
| `safe_area.bottom` | setting | number | The same from the bottom. |
| `hud.clock.year` | setting | number | The year of the game clock. |
| `hud.clock.day` | setting | number | The day of the year of the game clock. |
| `hud.clock.hour` | setting | number | The hour of the game clock, from 0 to 23. |
| `hud.clock.minute` | setting | number | The minute of the game clock. |
| `hud.clock.night` | setting | yes/no | Whether it is night: before 6:00 and from 17:00, when the original's clock shows the moon. |
| `hud.clock.phase` | setting | text | The part of the day: morning, day, late or night (the game's rule, not the interface's). |
| `hud.meter.<n>.label` | setting | text | The text key of a partner meter (happiness, discipline). |
| `hud.meter.<n>.value` | setting | number | The value of a partner meter. |
| `hud.meter.<n>.min` | setting | number | The lowest value of a partner meter. |
| `hud.meter.<n>.max` | setting | number | The highest value of a partner meter. |
| `hud.meter.<n>.mood` | setting | text | low below the middle of its range, where the original changes the bar's icon; otherwise high. |
| `hud.meter.<n>.two_tone` | setting | yes/no | Whether the meter fills toward both sides from its center. |
| `hud.pool.<n>.label` | setting | text | The text key of the HP or the MP. |
| `hud.pool.<n>.value` | setting | number | The partner's HP or MP now. |
| `hud.pool.<n>.max` | setting | number | The partner's maximum HP or MP. |
| `hud.alert.<n>.label` | setting | text | The text key of an alert: low HP, low MP, a scold that would count. |
| `hud.alert.<n>.active` | setting | yes/no | Whether the alert holds now. |
| `hud.alert.<n>.icon` | setting | text | The image of the alert's item icon (low HP and low MP: an item that heals it), empty for none. |
| `hud.alert.<n>.icon_rect` | setting | text | The icon's rectangle in its image, x y width height. |
| `hud.care.count` | setting | number | The rows of the care menu: the partner's needs now. |
| `hud.care.<n>.need` | setting | text | A row's need, the most urgent first: hunger, sleep, toilet, tired, injured, sick, low_hp, low_mp or scold. |
| `hud.care.<n>.filter` | setting | text | The kind of item that answers it (food, hp, mp, medicine), empty when no item does. |
| `hud.care.<n>.urgent` | setting | yes/no | Whether the need is urgent: it does harm within the hour, sickness or low HP. |
| `hud.care.urgent` | setting | yes/no | Whether any need is urgent, for the HUD's badge. |
| `hud.need.<n>.label` | setting | text | The text key of a need (hunger, sleep, toilet...). |
| `hud.need.<n>.active` | setting | yes/no | Whether the partner has that need now. |
| `hud.need.<n>.urgency` | setting | number | Its rank among the active needs; 1 is the most urgent. |
| `hud.gauge.<n>.label` | setting | text | The text key of a need meter's need (hunger, toilet, tiredness). |
| `hud.gauge.<n>.need` | setting | number | The place in the hud.need list of the meter's need. |
| `hud.gauge.<n>.value` | setting | number | How far the need has built up: 0 just met, max when it is due. |
| `hud.gauge.<n>.max` | setting | number | The value at which the need is due. |
| `hud.gauge.<n>.fill` | setting | number | The meter's bar in whole percent, from 0 to 100. |
| `hud.danger.revision` | setting | number | Goes up each time a danger mark below changes. |
| `hud.danger.<n>.visible` | setting | yes/no | Whether the wild monster in that map slot shows the danger mark. |
| `hud.danger.<n>.x` | setting | number | Where the mark hangs, as a percentage of the window's width. |
| `hud.danger.<n>.y` | setting | number | Where the mark hangs, as a percentage of the window's height. |
| `hud.farm.revision` | setting | number | Goes up each time the farm bubble below changes. |
| `hud.farm.visible` | setting | yes/no | Whether the meat farmer shows the Meat bubble: a harvest waits. |
| `hud.farm.x` | setting | number | Where the bubble hangs, as a percentage of the window's width. |
| `hud.farm.y` | setting | number | Where the bubble hangs, as a percentage of the window's height. |
| `hud.farm.icon` | setting | text | The Meat's icon image. |
| `hud.farm.icon_rect` | setting | text | The Meat's icon cell in that image. |
| `hud.partner.area` | setting | number | 1 if the partner likes the area, 2 if it dislikes it, 0 if neither. |
| `hud.partner.revision` | setting | number | Goes up each time the partner position below changes. |
| `hud.partner.x` | setting | number | The partner's position in the window, as a percentage of its width. |
| `hud.partner.y` | setting | number | The partner's position in the window, as a percentage of its height. |
| `hud.partner.visible` | setting | yes/no | Whether the partner is in the window. |
| `hud.partner.evolving` | setting | yes/no | Whether the partner is evolving. |
| `hud.minimap_allowed` | setting | yes/no | False while the minimap is not on screen (battles, scenes). |
| `hud.minimap_covered` | setting | yes/no | True while a window covers the minimap. |
| `battle.active` | setting | yes/no | Whether a battle is in progress. |
| `screen_fade` | setting | number | How dark the screen fade is, from 0 to 1. |
| `map_title_key` | setting | text | The text key of the map title shown on arrival; empty if there is none. |
| `shop_job.shown` | setting | yes/no | Whether the shop job bar is shown. |
| `shop_job.tally` | setting | number | The shop job's tally so far. |
| `shop_job.goal` | setting | number | The tally from which the shopkeeper joins. |
| `shop_job.better_pay` | setting | number | The tally from which the pay is better. |
| `shop_job.customers` | setting | number | The customers served. |
| `shop_job.customer` | setting | number | The customer being served. |
| `shop_job.top` | setting | number | The bar's end: the lineup's perfect score in the improved job, the joining tally in the original. |
| `shop_job.bonus` | setting | number | The tally from which the improved job gives the bonus; 0 if the bar does not reach it. |
| `shop_job.bonus_icon` | setting | text | The image of the bonus icon; empty if there is none. |
| `shop_job.bonus_icon_rect` | setting | text | The part of that image. |
| `shop_job.tier` | setting | text | The pay reached: lowest, better, joins or bonus. |
| `shop_job.improved` | setting | yes/no | Whether the improved job is played. |
| `shop_job.revision` | setting | number | Goes up each time something about the shop job changes. |
| `minimap` | option | text | The minimap: on or off. |
| `minimap_size` | option | text | The minimap's size. |
| `digital_time` | option | yes/no | The time in digits. |
| `need_bubble_stack` | option | yes/no | All the active needs over the partner, not only the first. |
| `need_bubble_style` | option | text | How the bubble over the partner draws its needs: classic, tidy_pill, balloon_chips or thought_cloud. |
| `need_meters` | option | yes/no | The need meters on the field. |
| `care_menu` | option | yes/no | The care menu and the badge when a need is urgent. |
| `care_bubbles` | option | yes/no | Low HP, low MP and a scold that would count in the partner's bubble. |
| `danger_alert` | option | yes/no | The mark over the wild monsters that would crush the partner. |
| `farm_bubble` | option | yes/no | The Meat bubble over the meat farmer while a harvest waits. |
| `open_menu` | command | — | Opens the pause menu (the HUD's menu button). |
| `shop_job_rules` | command | — | Opens the shop job's rules panel (the ? button on its bar). |
| `minimap_visible` | option | yes/no | The old switch minimap replaces: true is on, false off. |

### `pause_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `pause_menu.at_title` | setting | yes/no | The menu opens over the title screen: only the options. |
| `pause_menu.start_page` | setting | text | options when Esc or Select opened the menu on its options page. |
| `pause_menu.preview_player` | setting | yes/no | Opens the player page directly (previews). |
| `pause_menu.sleep_enabled` | setting | yes/no | Whether the partner can go to sleep now. |
| `pause_menu.praise_enabled` | setting | yes/no | False while the partner takes no praise or scold (a care-free species); unset means true. |
| `pause_menu.fishing` | setting | number | 0 without a rod, 1 with a rod but no water, 2 the player can fish. |
| `hud.clock.year` | setting | number | The year of the game clock, for the date header. |
| `hud.clock.day` | setting | number | The day of the game clock, for the date header. |
| `field.player_x` | setting | number | The player's position in the window as a percentage, from where the menu's box grows. |
| `field.player_y` | setting | number | The player's position in the window as a percentage, from where the menu's box grows. |
| `tamer_look.offered` | setting | yes/no | Whether the packs have parts to wear (data/tamer_looks), so the player page offers the look page. |
| `season` | setting | text | The current season, when seasons are on. |
| `player.name` | setting | text | The player's name. |
| `player.level` | setting | number | The player's level. |
| `player.bits` | setting | number | The player's money. |
| `player.seconds` | setting | number | The time played, in seconds. |
| `player.raised` | setting | number | The partners raised. |
| `player.medals` | setting | number | The medals earned. |
| `player.medals.held` | setting | text | Each medal, 1 if held or 0, as a list of numbers. |
| `player.medal.<n>.name` | setting | text | The text key of a medal. |
| `player.medal.<n>.line.<n>` | setting | text | A line of a medal's description, as a text key. |
| `player.items.held` | setting | text | The key items held, as a list of numbers. |
| `player.tool.count` | setting | number | How many tool slots the player page shows (more than four page). |
| `player.tool.<n>.<id>` | setting | number or text | A tool slot: id, owned, sprite (a skin sprite), icon, icon_rect, gauge ("3/5" or empty), gauge_full. |
| `player.cards.copies` | setting | text | The copies of each card, as a list of numbers. |
| `player.card.<n>.palette` | setting | number | The palette a card's image is drawn with. |
| `player.chart.count` | setting | number | The cells of the evolution chart. |
| `player.chart.<n>.id` | setting | text | The species of a chart cell. |
| `player.chart.<n>.name` | setting | text | The name of a chart cell. |
| `player.chart.<n>.level` | setting | number | The level of a chart cell. |
| `player.chart.<n>.source` | setting | text | The image of a chart cell. |
| `player.chart.<n>.<id>` | setting | number | The position of a chart cell, and the rectangle and palette of its image (index, x, y, u, v, palette). |
| `player.chart.<n>.from.<n>` | setting | number | A cell a chart cell evolves from; -1 if none. |
| `player.chart.<n>.to.<n>` | setting | number | A cell a chart cell evolves into; -1 if none. |
| `player.chart.detail.<id>.<n>.<n>` | setting | number | The tables of the detail view (lines, colors, sprites, margins). |
| `player.chart.detail.layout_ready` | setting | yes/no | The detail view's tables are published. |
| `player.chart.detail.paths_ready` | setting | yes/no | The cells' from and to lists are published. |
| `player.chart.raised` | setting | text | The cells raised so far, as a list of numbers. |
| `player.chart.mega` | setting | text | The species of the Mega step, separated by commas. |
| `player.chart.partner` | setting | number | The partner's species number, -1 for none. |
| `player.chart.partner_name` | setting | text | The partner's species name. |
| `player.chart.preview` | setting | yes/no | Opens the player page on the chart (previews). |
| `player.city.species` | setting | text | The city's residents, as a list. |
| `player.city.levels` | setting | text | The residents' levels, as a list. |
| `player.city.points` | setting | text | The prosperity points each resident adds, as a list. |
| `player.city.recruited` | setting | text | Which residents have been recruited, as a list. |
| `player.city.ids` | setting | text | The residents' species ids, as a list; empty where the rules give a number. |
| `player.city.residents` | setting | number | The residents recruited. |
| `player.city.total` | setting | number | The residents there are. |
| `player.city.prosperity` | setting | number | The city's prosperity. |
| `player.perks.on` | setting | yes/no | Whether the ruleset has player level perks (the Perks tab shows). |
| `player.perks.level.<n>` | setting | text | The perks player level n (1 to 10) gives, as key=value pairs; empty for none. |
| `evoreq.version` | setting | number | Goes up each time the evolution requirements below change. |
| `evoreq.ready` | setting | yes/no | The evolution requirements are published. |
| `evoreq.random` | setting | yes/no | The natural evolution draws among every qualifying target. |
| `evoreq.hours` | setting | text | The hours of each evolution step. |
| `evoreq.partner` | setting | text | How the partner stands regarding its evolutions. |
| `evoreq.partner.<id>` | setting | text | How the partner meets the requirements of an evolution. |
| `evoreq.req.<id>` | setting | text | A species' evolution requirements, as ranges. |
| `open_partner_menu` | command | text | Opens the partner's menu on a page: items or status; shortcut:items or shortcut:status leaves to the field on Cancel. |
| `pause_menu.portrait` | report | yes/no | Whether the game draws the player in 3D over its page (an improvement). |
| `pause_menu.medal` | report | number | The medal the game draws in 3D over the medals page, from 0 to 14; -1 none. |
| `praise` | command | — | Praises the partner. |
| `scold` | command | — | Scolds the partner. |
| `sleep` | command | — | Closes the menu and sends the partner to sleep. |
| `fish` | command | — | Closes the menu and takes out the rod. |
| `quick_save` | command | — | Saves the game. |
| `to_title` | command | — | Goes back to the title screen. |
| `quit` | command | — | Quits the game. |
| `title_options_back` | command | — | Closes the options opened over the title screen. |
| `language` | option | text | The language. |
| `fullscreen` | option | yes/no | Full screen or windowed. |
| `vsync` | option | yes/no | Vertical sync. |
| `ui_scale` | option | number | The interface's scale; 1 is the normal one. |
| `touch.available` | setting | yes/no | The run has touch buttons: the options page lists their size and opacity. |
| `refresh_rate.available` | setting | yes/no | The screen's refresh rate can be asked for (Android): the options page lists it. |
| `touch_scale` | option | number | The touch buttons' size, in percent. |
| `touch_opacity` | option | number | The touch buttons' opacity, in percent. |
| `refresh_rate` | option | number | The screen's refresh rate asked of the system: 0 lets it choose. |
| `ui_skin` | option | text | The interface's skin. |
| `ui_addon` | option | text | The whole interface: default (the game's) or the id of one in ui/addons; applied when the menu closes. |
| `ui_addons` | setting | text | The interfaces offered, ids separated by spaces, default first. |
| `ui_addon.name.<id>` | setting | text | The name of an interface, from its addon.yaml. |
| `ui_addon.safe` | setting | yes/no | Safe mode (--safe-ui or Shift at startup): only the game's interface. |
| `ui_plugins` | option | yes/no | The plugins in ui/addons (addons of type plugin), all on or all off. |
| `ui_plugins.count` | setting | number | How many plugins are offered. |
| `ui_addon_reload` | command | — | Reads the interface in use and the plugins again from their files. |
| `text_font` | option | text | The font of the text with the original look: modern, original (the proportional one) or classic (the original game's). |
| `walk_control` | option | text | Walking with the keyboard or the mouse: keys or mouse. |
| `autosave` | option | yes/no | Autosave. |
| `world_map` | option | yes/no | The island map. |
| `minimap` | option | text | The minimap: on or off. |
| `minimap_size` | option | text | The minimap's size. |
| `minimap_items` | option | yes/no | Items on the minimap. |
| `minimap_enemies` | option | yes/no | Enemies on the minimap. |
| `bulk_trades` | option | yes/no | Bulk trades. |
| `long_names` | option | yes/no | Long names. |
| `optional_partner_name` | option | yes/no | The partner may keep its species name. |
| `evolution_requirements` | option | yes/no | The evolution requirements on the chart. |
| `canonical_stages` | option | yes/no | Canonical stage names. |
| `status_extras` | option | yes/no | The extras of the partner's page. |
| `rare_items` | option | yes/no | Rare items. |
| `battle_speed` | option | text | Battle speed: normal, key or fast. |
| `game_speed` | option | text | The whole game's speed: x1, x2 or x4. |
| `battle_bits` | option | text | A won battle's bits multiplier: x1, x2, x3 or x5. |
| `auto_pause` | option | yes/no | Start's pause opens when the window loses its focus. |
| `enemy_hp_bars` | option | yes/no | Enemies' HP bars. |
| `gym_sessions` | option | number | Gym sessions in a row. |
| `quick_battle_start` | option | yes/no | Quick battle start. |
| `difficulty` | option | text | Difficulty: normal, easy or hard. |
| `shop_job_mode` | option | text | The canyon shop job: improved or original. |
| `battle_system` | option | text | The game's battle system, classic or folder; the next battle plays it. Fixed unless the game's mode offers both. |
| `battle_start_stance` | option | text | The stance a Folder battle starts the partner in: aggressive, hold, distance or guard. |
| `coop_difficulty` | option | text | How co-op battles scale their enemies: off, standard or hard. |
| `coop_open_to_join` | option | yes/no | Whether a co-op game this player hosts takes new players once under way. |
| `coop_roam` | option | text | Where the players of a co-op room this player hosts may go: together or free. |
| `roaming_rare_chance` | option | text | How often the roaming rares appear: original, percent_5, percent_10, percent_25 or percent_50. |
| `skip_evolution` | option | yes/no | Skip the evolution scene. |
| `fast_tallies` | option | yes/no | The training and battle result counts go faster. |
| `frame_tall_partner` | option | yes/no | The field's camera frames a big partner. |
| `walk_as_rookie` | option | yes/no | A partner past Rookie walks the field as the Rookie it was. |
| `stream_effects` | option | yes/no | A stream's viewers vote on or pay for small effects through the streamer's own bot. |
| `hold_to_cancel_evolution` | option | yes/no | Holding cancel stops an evolution the hours chose. |
| `evolution_timer_info` | option | yes/no | The hours left to the evolution check and the short-life warning. |
| `random_eligible_evolution` | option | yes/no | A natural evolution draws among every qualifying target. |
| `choose_egg_after_lives_lost` | option | yes/no | Choose the egg when the lives are lost. |
| `generous_talk` | option | yes/no | Generous talk. |
| `extra_toilets` | option | yes/no | Extra toilets. |
| `poop_cleanup` | option | yes/no | The bag and scoop, the bins and the carer score. |
| `angemon_event_zone` | option | yes/no | Angemon's event zone. |
| `whamon_in_water` | option | yes/no | Whamon in the water. |
| `boosted_techniques` | option | yes/no | Boosted techniques. |
| `weather_effects` | option | yes/no | Weather effects: the field's weather changes battles, care, fishing, crops and spawns. |
| `map_art` | option | text | The maps' drawings: classic (the original's) or retail (the renewed ones of the map_art packs). |
| `item_art` | option | text | The bag's item icons: classic (the original's) or retail (the renewed ones, where the skin has them). |
| `card_shop` | option | yes/no | Card packs: with the card pack, the card shops sell packs of duel cards. |
| `fair_trades` | option | yes/no | The shops' and the merit exchange's prices that close the trades repeated for a profit; it has no row. |
| `wild_evolution` | option | yes/no | Wild evolution: with a pack that allows it, a weaker wild enemy may evolve mid-fight. |
| `auto_quality` | option | yes/no | Automatic quality: the game adjusts the graphics to the frame time. |
| `graphics_preset` | option | text | Graphics preset: performance, balanced or quality (the default look); custom when the options match none. |
| `graphics.mode` | setting | text | How the game draws: card, compatible (the Vulkan 1.2 path) or processor. |
| `graphics.gpu` | setting | text | The graphics device's name. |
| `graphics.auto_reason` | setting | text | Why the automatic quality chose the look: software, integrated, compatible or slow; empty when it does not choose. |
| `render_scale` | option | text | Render scale: 100, 75 or 50 (percent). |
| `frame_limit` | option | text | Frame limit: off, 60 or 30. |
| `smooth_motion` | option | yes/no | Smooth motion. |
| `hd_scenery` | option | yes/no | HD scenery. |
| `living_maps` | option | yes/no | Living maps: what moves on the maps drawn in layers. |
| `camera_depth` | option | yes/no | Depth as the camera moves, on the maps drawn in layers. |
| `scenery_quality` | option | text | Scenery quality: upscaled or smooth. |
| `antialiasing` | option | yes/no | Antialiasing. |
| `texture_filter` | option | text | Texture filter: upscaled, smooth or nearest. |
| `model_characters` | option | yes/no | Characters as models. |
| `widescreen_pictures` | option | yes/no | Widescreen pictures. |
| `enhanced_lighting` | option | yes/no | Enhanced lighting. |
| `vivid_colors` | option | yes/no | Vivid colors. |
| `shadows` | option | text | Shadows: sun, round or off. |
| `chibi_style` | option | text | Chibi style: off or external. |
| `weather` | option | yes/no | Weather. |
| `seasons` | option | yes/no | Seasons. |
| `music_volume` | option | number | Music volume. |
| `effects_volume` | option | number | Effects volume. |
| `nature_volume` | option | number | Nature volume. |
| `continuous_music` | option | yes/no | Continuous music. |
| `reverb` | option | yes/no | Reverb. |
| `translated_signs` | option | yes/no | Translated signs. |
| `digital_time` | option | yes/no | The time in digits. |
| `save_notice` | option | yes/no | The save notice. |
| `need_bubble_stack` | option | yes/no | All the active needs over the partner. |
| `need_bubble_style` | option | text | The need bubble's style. |
| `need_meters` | option | yes/no | The need meters. |
| `care_menu` | option | yes/no | The care menu. |
| `care_bubbles` | option | yes/no | The care bubbles. |
| `sprint` | option | yes/no | Sprint. |
| `battle_bag_filter` | option | yes/no | The battle bag's filter. |
| `menu_vitals` | option | yes/no | The partner's HP and MP under the field menu. |
| `farm_bubble` | option | yes/no | The Meat bubble over the meat farmer. |
| `danger_alert` | option | yes/no | The danger alert. |
| `damage_arrows` | option | yes/no | Damage arrows: up or down beside a hit's number by how its specialty fares. |
| `shop_job_bar` | option | yes/no | The shop job bar. |
| `name_spacing` | option | yes/no | Name spacing. |
| `shop_extras` | option | yes/no | Shop extras. |
| `remember_chart_place` | option | yes/no | The chart opens where it was left. |
| `animated_icons` | option | yes/no | The chart's and the City's icons move. |
| `favorite_food` | option | yes/no | The partner's favorite food. |
| `reduce_flashes` | option | yes/no | Soft, dim lightning and whole-screen technique flashes. |
| `island_nature` | option | yes/no | Nature sound on the original's maps. |
| `entry` | argument | text | When coming back from the partner's menu: items or partner, the entry that gets the focus in the original layout. |

### `pause_box`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `options` | argument | yes/no | Whether the options can open from this pause: not in a battle, a script or a scene. |

### `ui_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `ui_addon.problem` | setting | text | Why the chosen interface could not be used; empty if it could. |

### `screenshot_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `screenshot.file` | setting | text | The file the last screenshot went to; empty when it could not be written. |

### `stream_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `stream.choices` | setting | text | The effects on the vote, by id, split by |. |
| `stream.tallies` | setting | text | Their votes, in the same order, split by |. |
| `stream.seconds` | setting | number | The seconds left on the vote. |
| `stream.fired` | setting | text | The last effect fired and the viewer who picked it, split by |; empty before the first. |

### `software_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `software_mode` | setting | yes/no | Whether the game draws without a graphics card (software mode); the notice shows once a run. |
| `software_notice.kind` | setting | text | software (no graphics card) or compatible (the card in the Vulkan 1.2 mode); styles for the one notice of the two styles (options.style). |
| `software_notice.reason` | setting | text | Why, as a reason code of apps/docs/architecture/graphics-diagnosis.md; empty if unknown. |
| `software_notice.<value>` | setting | text | The reason's values: gpu, adapter, dedicated, driver, minimum and api. |

### `field_item_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `field_item_notice.text` | setting | text | The text key of the notice for an item on the ground or in a chest. |
| `field_item_notice.item` | setting | text | The text key of the item's name; empty for an empty chest. |
| `field_item_notice.answer` | setting | text | Whether the notice accepts confirm now: sound, quiet (no sound) or empty (not yet). |
| `field_item_notice.phase` | setting | text | open while shown; closing when the player has answered and the notice closes. |
| `field.player_x` | setting | number | Where the player is on the screen, from 0 to 1 horizontally (the box grows from there). |
| `field.player_y` | setting | number | Where the player is on the screen, from 0 to 1 vertically. |
| `field_item_notice_ok` | command | — | The player confirms the notice. |
| `field_item_notice_closed` | command | — | The box finished closing (after closing). |

### `award_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `award_notice.lines` | setting | text | The text key of the notice for a prize or a change of the partner. |
| `award_notice.color` | setting | number | The color of the name, as a number. |
| `award_notice.name` | setting | text | The name the notice shows. |
| `award_notice_ok` | command | — | The player confirms the notice. |

### `fishing_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `fishing_notice.text` | setting | text | The text key of what was caught. |
| `fishing_notice.item` | setting | text | The text key of the name of what was caught. |
| `fishing_notice.size` | setting | number | The size of what was caught. |
| `fishing_notice_ok` | command | — | The player confirms the notice. |

### `save_indicator`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `save_indicator.text` | setting | text | What the save indicator says (saving, loading...). |
| `save_indicator.opacity` | setting | number | How visible the indicator is, from 0 to 1. |
| `save_indicator.lift` | setting | number | How far the indicator has risen on appearing, from 0 to 1. |
| `save_indicator.figure` | setting | yes/no | Whether the indicator shows the spinning figure. |
| `save_indicator.shown` | setting | yes/no | Whether the saving sign shows. |

### `evolution_notice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `evolution_notice.cancel` | setting | yes/no | Whether the prompt to hold cancel and stop the evolution shows. |
| `evolution_notice.fill` | setting | number | How far the cancel hold has filled, from 0 to 1. |
| `evolution_notice.life` | setting | yes/no | Whether the once-a-day warning that the partner has little life left shows. |
| `evolution_notice.stage` | setting | number | The stage of the new form once the evolution scene draws it (1 Fresh to 6 Mega); 0 otherwise. |
| `evolution.active` | setting | yes/no | Whether the partner is evolving now. |

### `coop_hud`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `coop_hud.tag.visible` | setting | yes/no | Whether the other co-op player's name shows over their head (they are in the window and the field runs). |
| `coop_hud.tag.x` | setting | number | Where the point over the other player's head is, in percent of the window's width. |
| `coop_hud.tag.y` | setting | number | Where the point over the other player's head is, in percent of the window's height. |
| `coop_hud.tag.name` | setting | text | The other player's own name; empty when they are named by a text key. |
| `coop_hud.tag.name_key` | setting | text | The text key that names the other player without a name of their own (the host, or a guest by number). |
| `coop_hud.tag.number` | setting | number | The number that fills {number} in the name's text key. |
| `coop_hud.tag.revision` | setting | number | Goes up each time the tag's values change: the tag is drawn again. |
| `coop_hud.tag.trade` | setting | yes/no | Whether the other player can be asked for a trade now (the trade key's hint under the name). |
| `coop_hud.tag.training` | setting | yes/no | Whether the other player's partner is training at the gym now (a line under the name). |
| `coop_hud.tag.<n>.visible` | setting | yes/no | In a room of more than two, whether the tag over another player shows (n 2 and 3; coop_hud.tag.revision redraws them too). |
| `coop_hud.tag.<n>.x` | setting | number | Where that tag's anchor is across the window, in percent. |
| `coop_hud.tag.<n>.y` | setting | number | Where that tag's anchor is down the window, in percent. |
| `coop_hud.tag.<n>.name` | setting | text | That player's own name, or empty. |
| `coop_hud.tag.<n>.name_key` | setting | text | The text key that names that player when it has no name of its own. |
| `coop_hud.tag.<n>.number` | setting | number | The number that fills {number} in that name's text key. |
| `coop_hud.tag.<n>.trade` | setting | yes/no | Whether that player can be asked for a trade now (the trade key's hint under the name). |
| `coop_hud.tag.<n>.training` | setting | yes/no | Whether that player's partner is training at the gym now. |
| `coop_hud.notice.shown` | setting | yes/no | Whether a co-op notice shows (a few seconds each). |
| `coop_hud.notice.text` | setting | text | The notice's text key; {name} in it stands for the player it is about. |
| `coop_hud.notice.name` | setting | text | The own name of the player the notice is about; empty when named by a text key. |
| `coop_hud.notice.name_key` | setting | text | The text key that names the player the notice is about, if they have no name. |
| `coop_hud.notice.number` | setting | number | The number that fills {number} in that text key. |
| `coop_hud.notice.revision` | setting | number | Goes up with each notice and when it goes: the notice is drawn again. |
| `coop_hud.notice.zone_key` | setting | text | The text key of the zone that {zone} in the notice stands for, or empty. |
| `coop_hud.away.<n>.visible` | setting | yes/no | In free roam, whether row n (1 to 3) of the players on other maps shows. |
| `coop_hud.away.<n>.name` | setting | text | That player's own name, or empty. |
| `coop_hud.away.<n>.name_key` | setting | text | The text key that names that player when it has no name of its own. |
| `coop_hud.away.<n>.number` | setting | number | The number that fills {number} in that name's text key. |
| `coop_hud.away.<n>.zone_key` | setting | text | The text key of the name of the map that player stands on. |
| `coop_hud.away.revision` | setting | number | Goes up each time the list of players on other maps changes. |

### `coop_battle`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `coop_battle.shown` | setting | yes/no | Whether the host's battle shows on this co-op guest's screen. |
| `coop_battle.role` | setting | text | This player's part in it: starter (their partner fights and takes their orders), ally (their partner fights beside the starter's and takes their orders) or helper (they help with items and cheers). |
| `coop_battle.phase` | setting | text | Where the battle is: intro, fight, victory, end (the end box) or closing. |
| `coop_battle.command` | setting | number | The order this player's partner follows now (the fighting one's for a helper; a command's number). |
| `coop_battle.bag` | setting | yes/no | Whether an item can be thrown now. |
| `coop_battle.fighter_count` | setting | number | How many fighters there are: the partner first, then the enemies, then the allies. |
| `coop_battle.fighter.<n>.name_key` | setting | text | The text key of a fighter's species name. |
| `coop_battle.fighter.<n>.hp` | setting | number | A fighter's HP now. |
| `coop_battle.fighter.<n>.max_hp` | setting | number | A fighter's most HP. |
| `coop_battle.fighter.<n>.down` | setting | yes/no | Whether a fighter is beaten. |
| `coop_battle.fighter.<n>.mp` | setting | number | A fighter's MP now. |
| `coop_battle.fighter.<n>.max_mp` | setting | number | A fighter's most MP. |
| `coop_battle.fighter.<n>.side` | setting | text | Whose side a fighter is on: partner (a player's partner) or enemy. |
| `coop_battle.fighter.<n>.mine` | setting | yes/no | Whether a fighter is this player's own partner. |
| `coop_battle.fighter.<n>.revive_seconds` | setting | number | A fallen partner's revive countdown in seconds; -1 without one. |
| `coop_battle.target` | setting | number | The fighter this player's items fly to (a partner's number, picked with coop_battle_target); -1 for its own partner (the fighting one for a helper). |
| `coop_battle.order_count` | setting | number | How many orders this player can give its partner now (none for the helper). |
| `coop_battle.order.<n>.command` | setting | number | An order's command number, sent with coop_battle_order. |
| `coop_battle.order.<n>.label_key` | setting | text | The text key of an order's name. |
| `coop_battle.item_count` | setting | number | How many kinds of items of this player's bag can be thrown in a battle. |
| `coop_battle.item.<n>.id` | setting | text | An item's id, sent with coop_battle_item. |
| `coop_battle.item.<n>.name_key` | setting | text | The text key of an item's name. |
| `coop_battle.item.<n>.count` | setting | number | How many of an item this player has. |
| `coop_battle.waiting` | setting | yes/no | Whether the end box is up and this player waits on the starter to close it. |
| `coop_battle.outcome` | setting | text | How the battle ended, for the end box: victory, fled or defeat; empty before it ends. |
| `coop_battle.starter.name` | setting | text | The name of the player who started the battle; empty when it has none. |
| `coop_battle.starter.name_key` | setting | text | Without a name, the text key that names the starter (Host, Guest {number}). |
| `coop_battle.starter.number` | setting | number | The number in the starter's name_key text. |
| `coop_battle.revision` | setting | number | Goes up each time the values above change: the screen is drawn again. |
| `coop_battle_order` | command | number | This player's order for its own partner (a command's number). |
| `coop_battle_cheer` | command | — | A cheer: charges the finisher as the battle's charge buttons do. |
| `coop_battle_item` | command | text | Throws one of an item (its id) from this player's bag at the partner coop_battle.target names, else at its own partner (the fighting one for a helper). |
| `coop_battle_target` | command | number | Picks the partner this player's items fly to (a fighter's number); the same again picks none. |
| `coop_battle_close` | command | — | The starter closes the end box. |

### `coop_trade`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `coop_trade.shown` | setting | yes/no | Whether an item trade with another co-op player shows (an ask or the trade itself). |
| `coop_trade.phase` | setting | text | Where the trade is: asking (this player waits for the answer), invited (the other player asks this one), open (both choose) or executing (both are ready: the items change hands). |
| `coop_trade.other.name` | setting | text | The other player's own name; empty when named by a text key. |
| `coop_trade.other.name_key` | setting | text | The text key that names the other player without a name of their own. |
| `coop_trade.other.number` | setting | number | The number that fills {number} in that text key. |
| `coop_trade.bag_count` | setting | number | How many kinds of items this player's bag holds. |
| `coop_trade.bag.<n>.id` | setting | text | A bag item's id, sent with coop_trade_add. |
| `coop_trade.bag.<n>.name_key` | setting | text | The text key of a bag item's name. |
| `coop_trade.bag.<n>.count` | setting | number | How many of a bag item are left out of the offer. |
| `coop_trade.bag.<n>.offered` | setting | number | How many of a bag item this player offers. |
| `coop_trade.bag.<n>.tradeable` | setting | yes/no | Whether a bag item can be given (what can be thrown away). |
| `coop_trade.bag.<n>.item_color` | setting | number | A bag item's use: 0 field, 1 battle, 2 both, 255 none. |
| `coop_trade.bag.<n>.icon` | setting | text | A bag item's icon image. |
| `coop_trade.bag.<n>.icon_rect` | setting | text | The icon's part of that image. |
| `coop_trade.own_count` | setting | number | How many kinds of items this player offers. |
| `coop_trade.own.<n>.id` | setting | text | An offered item's id, sent with coop_trade_take. |
| `coop_trade.own.<n>.name_key` | setting | text | The text key of an offered item's name. |
| `coop_trade.own.<n>.count` | setting | number | How many of an item this player offers. |
| `coop_trade.own.<n>.item_color` | setting | number | An offered item's use: 0 field, 1 battle, 2 both, 255 none. |
| `coop_trade.own.<n>.icon` | setting | text | An offered item's icon image. |
| `coop_trade.own.<n>.icon_rect` | setting | text | The icon's part of that image. |
| `coop_trade.their_count` | setting | number | How many kinds of items the other player offers. |
| `coop_trade.their.<n>.id` | setting | text | An item the other player offers: its id. |
| `coop_trade.their.<n>.name_key` | setting | text | The text key of that item's name. |
| `coop_trade.their.<n>.count` | setting | number | How many of it the other player offers. |
| `coop_trade.their.<n>.item_color` | setting | number | That item's use: 0 field, 1 battle, 2 both, 255 none. |
| `coop_trade.their.<n>.icon` | setting | text | That item's icon image. |
| `coop_trade.their.<n>.icon_rect` | setting | text | The icon's part of that image. |
| `coop_trade.own_confirmed` | setting | yes/no | Whether this player is ready to trade what is on the table. |
| `coop_trade.their_confirmed` | setting | yes/no | Whether the other player is ready; any change of an offer takes both back. |
| `coop_trade.can_confirm` | setting | yes/no | Whether this player can say ready now (something is on the table and its own last change reached the host). |
| `coop_trade.revision` | setting | number | Goes up each time the values above change: the screen is drawn again. |
| `coop_trade_answer` | command | yes/no | The answer to a trade ask: true accepts. |
| `coop_trade_add` | command | text | Puts one more of a bag item (its id) on the table. |
| `coop_trade_take` | command | text | Takes one of an offered item (its id) back. |
| `coop_trade_confirm` | command | yes/no | Says ready (true) or takes it back (false). |
| `coop_trade_cancel` | command | — | Calls the trade (or this player's ask) off. |

### `coop_duel`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `coop_duel.shown` | setting | yes/no | Whether a friendly duel's box or the duel's banner shows. |
| `coop_duel.phase` | setting | text | What shows: menu (the menu next to another player), asking (this player waits for the answer), invited (another player challenges this one) or watching (the host watches two guests duel). |
| `coop_duel.other.name` | setting | text | The other player's own name; empty when named by a text key. |
| `coop_duel.other.name_key` | setting | text | The text key that names the other player without a name of their own. |
| `coop_duel.other.number` | setting | number | The number that fills {number} in that text key. |
| `coop_duel.seconds` | setting | number | The seconds left to answer a challenge before it declines by itself. |
| `coop_duel.first.name` | setting | text | While watching: the first duelist's own name; empty when named by a text key. |
| `coop_duel.first.name_key` | setting | text | The text key that names the first duelist without a name of their own. |
| `coop_duel.first.number` | setting | number | The number that fills {number} in that text key. |
| `coop_duel.second.name` | setting | text | While watching: the second duelist's own name; empty when named by a text key. |
| `coop_duel.second.name_key` | setting | text | The text key that names the second duelist without a name of their own. |
| `coop_duel.second.number` | setting | number | The number that fills {number} in that text key. |
| `coop_duel.revision` | setting | number | Goes up each time the values above change: the box is drawn again. |
| `coop_duel_challenge` | command | — | Challenges the player of the menu to a duel. |
| `coop_duel_answer` | command | yes/no | The answer to a challenge: true accepts. |
| `coop_duel_cancel` | command | — | Closes the menu or calls this player's challenge off. |

### `money_box`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `money_box.money` | setting | number | The player's money. |
| `money_box.bits_key` | setting | text | The text key of the currency's name. |
| `money_box.revision` | setting | number | Goes up each time the values above change: the box is drawn again. |

### `bird_transport`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `bird.phase` | setting | text | Where the talk with the carrier is: greeting, list, confirm, choice or farewell. |
| `bird.speaker` | setting | text | The text key of the carrier's name; empty on the yes-or-no. |
| `bird.player` | setting | text | The player's name, on the yes-or-no. |
| `bird.line_key` | setting | text | The text key of what the carrier says, or of the yes-or-no's lines. |
| `bird.bits_key` | setting | text | The text key of the currency's name. |
| `bird.money` | setting | number | The player's money. |
| `bird.choice` | setting | number | The yes-or-no's answer: 0 yes, 1 no. |
| `bird.cursor` | setting | number | The destination row the cursor is on. |
| `bird.total` | setting | number | How many destinations the list has. |
| `bird.row.<n>.name` | setting | text | The text key of a destination's name. |
| `bird.row.<n>.cost` | setting | number | What the trip there costs. |
| `bird.row.<n>.affordable` | setting | yes/no | Whether the player can pay for it and the story lets them go (white, not red). |
| `bird.revision` | setting | number | Goes up each time the values above change: the screen is drawn again. |
| `bird_action` | command | text | A move on the transport: up, down, confirm or cancel. |

### `lives_box`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `lives_box.outline` | setting | yes/no | Whether the lives box is opening or closing (the border only). |
| `lives_box.grow` | setting | number | How far the border has grown, from 0 to 1. |
| `lives_box.anchor_x` | setting | number | Where it grows from, from 0 to 1 horizontally (the partner). |
| `lives_box.anchor_y` | setting | number | Where it grows from, from 0 to 1 vertically. |
| `lives_box.lives` | setting | number | The lives the partner has left. |
| `lives_box.slots` | setting | number | How many lives fit in the box. |
| `lives_box.lost_full` | setting | yes/no | Whether the life being lost is still drawn full (it blinks as it is lost). |
| `lives_box.revision` | setting | number | Goes up each time the values above change. |
| `screen_fade` | setting | number | How dark the screen fade is, from 0 to 1. |
| `lives_box.shown` | setting | yes/no | Whether the lives box shows. |

### `partner_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `partner_menu.start_page` | setting | text | The page the menu opens on: items or status. |
| `partner_menu.filter` | setting | text | In the field, the kind of item the bag lists (food, hp, mp, medicine; the care menu's rows); empty for every item. |
| `partner_menu.context` | setting | text | battle for the player's bag in a battle; shortcut when opened from a shortcut (Cancel goes back to the field); empty in the field. |
| `partner_menu.extra_presses` | setting | number | The presses of the extra button while the menu is open. |
| `partner.revision` | setting | number | Goes up each time the partner settings below change. |
| `partner.name` | setting | text | The text key of the species' name. |
| `partner.nickname` | setting | text | The partner's name. |
| `partner.age` | setting | number | Its age in days. |
| `partner.weight` | setting | number | Its weight. |
| `partner.lives` | setting | number | The lives it has left. |
| `partner.hp` | setting | number | Its HP now. |
| `partner.max_hp` | setting | number | Its maximum HP. |
| `partner.mp` | setting | number | Its MP now. |
| `partner.max_mp` | setting | number | Its maximum MP. |
| `partner.pool.<n>.<id>` | setting | number or text | The HP or MP bar: label, value, min, max. |
| `partner.stat.<n>.<id>` | setting | number or text | The bar of a stat: label, value, min, max. |
| `partner.meter.<n>.<id>` | setting | number or text | The bar of a meter: label, value, min, max, two_tone. |
| `partner.condition.count` | setting | number | The conditions in the list. |
| `partner.condition.<n>.key` | setting | text | The text key of a condition. |
| `partner.tiredness.<id>` | setting | number or text | The tiredness bar (status extras): label, value, min, max. |
| `partner.care_mistakes` | setting | number | Care mistakes (status extras). |
| `partner.battles` | setting | number | Battles fought (status extras). |
| `partner.lifetime_hours` | setting | number | Hours lived. |
| `partner.evolution.hours` | setting | number | Hours since it last changed level. |
| `partner.evolution.check_hours` | setting | number | Hours from which its level checks for an evolution; -1 if never. |
| `partner.evolution.hours_left` | setting | number | Hours left until its level checks for an evolution, 0 once due; -1 if never. |
| `partner.life_short` | setting | yes/no | Its life left is under a day or shorter than the evolution's wait. |
| `partner.awake.<id>` | setting | number | Its wake-up and sleep hour and minute (status extras). |
| `partner.favorite_food` | setting | text | The text key of its favorite food's name. |
| `partner.weather.likes` | setting | text | The weather its species likes (clear, heavy_rain...); empty with weather_effects off. |
| `partner.weather.dislikes` | setting | text | The weather its species dislikes; empty with weather_effects off. |
| `partner.traits.on` | setting | yes/no | Whether the ruleset has traits; the traits page shows only then. |
| `partner.trait.count` | setting | number | The traits in force: those of the forms of its current life while their level limit holds. |
| `partner.trait.<n>.id` | setting | text | The trait's id. |
| `partner.trait.<n>.name` | setting | text | The text key of the trait's name (trait_names.&lt;id&gt;, from a pack). |
| `partner.trait.<n>.description` | setting | text | The text key of the trait's description (trait_descs.&lt;id&gt;, from a pack). |
| `partner.trait.<n>.species` | setting | text | The text key of the name of the form it comes from. |
| `partner.profile.type` | setting | number | Its type. |
| `partner.profile.level` | setting | number | Its species' stage: 1 Fresh, 2 In-Training, 3 Rookie, 4 Champion, 5 Ultimate, 6 Mega. |
| `partner.profile.active` | setting | number | Its activity pattern. |
| `partner.profile.special.<n>` | setting | number | A special type; -1 if none. |
| `partner.technique.<n>.<id>` | setting | number or text | An equipped move: empty, name, power, mp, range, effect, boosted. |
| `partner.technique.choice.<n>.<id>` | setting | number or text | A move of the grid: name, available, equipped, known, power, mp, range, effect, slot, special, boosted. |
| `partner.technique.pages` | setting | number | The grid's pages of 56 cells: 1 for the original's; each more holds the techniques packs add (cells 56 onwards). |
| `partner.technique.row.<n>.special` | setting | number | The specialty of a row past the first page (rows 7 onwards); -1 for an empty row. |
| `partner.specialty.<n>.<id>` | setting | text | A specialty a pack's ruleset adds (7 onwards): name (a text key) and icon (an image path, or empty). |
| `partner.technique.can_finish` | setting | yes/no | Whether the move editing can finish (a damage move is left). |
| `partner.technique.result` | setting | text | The text key of the last change's message; empty if there is none. |
| `partner.care_result` | setting | text | The text key of the last praise or scolding's message. |
| `bag.revision` | setting | number | Goes up each time the bag settings below change. |
| `bag.money` | setting | number | The player's money. |
| `bag.slot.count` | setting | number | The bag's slots. |
| `bag.slot.<n>.<id>` | setting | number or text | A slot: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite, care (the kinds of care it answers: food, hp, mp, medicine). |
| `bag.result` | setting | text | The text key of the last bag action's message. |
| `bag.result_item` | setting | text | The item of the last bag action. |
| `bag.throw_pick` | setting | yes/no | Whether this bag is a co-op guest's battle bag, whose tab_previous and tab_next pick the partner its item flies to. |
| `field.player_x` | setting | number | The player's position in the window as a percentage, from where the boxes grow. |
| `field.player_y` | setting | number | The player's position in the window as a percentage, from where the boxes grow. |
| `partner_menu.portrait` | report | yes/no | Whether the game draws the partner in 3D over the status page (an improvement). |
| `bag_use` | command | number | Uses the item of a slot. |
| `bag_drop` | command | number | Drops the item of a slot. |
| `bag_move` | command | text | Swaps two slots: "from to". |
| `bag_sort` | command | number | Sorts the bag in an order. |
| `partner_toggle_technique` | command | number | Equips or removes a move by its slot in the species. |
| `partner_praise` | command | — | Praises the partner (the care tab). |
| `partner_scold` | command | — | Scolds the partner (the care tab). |
| `language` | option | text | The language, for the text the page lays out by hand. |
| `status_extras` | option | yes/no | The extras of the status page. |
| `evolution_timer_info` | option | yes/no | The hours left to the evolution check and the short-life mark. |
| `battle_bag_filter` | option | yes/no | In a battle, the bag lists only the items a battle can use. |
| `favorite_food` | option | yes/no | The partner's favorite food. |
| `partner.meter.count` | setting | number | How many need meters the partner has. |

### `skin_picker`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `ui_skin` | option | text | The skin shown; on confirming a row, the chosen one, which is saved in the settings. |
| `ui_skin_preview` | command | text | Sets the skin of the focused row without saving it. |
| `skin_picker_done` | command | — | The skin is chosen: the title screen goes on to «Press Start» (the language box already appeared before). |

### `story`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `story_textbox.revision` | setting | number | Goes up each time the text box below changes. |
| `story_textbox.open` | setting | yes/no | Whether a text box is open. |
| `story_textbox.kind` | setting | text | speech (the speaker's box) or sized (a box of its own size). |
| `story_textbox.columns` | setting | number | The text columns of the box of its own size. |
| `story_textbox.rows` | setting | number | The text rows of the box of its own size. |
| `story_textbox.opening` | setting | number | How far the box has opened, from 0 to 1; the text shows at 1. |
| `story_textbox.origin_x` | setting | number | Where the box grows from, as a fraction of the window's width; -1 if it appears without growing. |
| `story_textbox.origin_y` | setting | number | Where the box grows from, as a fraction of the window's height; -1 if it appears without growing. |
| `story_textbox.prompt` | setting | yes/no | Whether the page waits for confirmation and shows its prompt. |
| `story_textbox.cursor_row` | setting | number | The row the cursor of a choice is on, from 0; -1 without a choice. |
| `story_textbox.cursor_columns` | setting | number | The characters the bar of a choice spans; -1 without a choice. |
| `story_textbox.row_count` | setting | number | How many rows the page has. |
| `story_textbox.top` | setting | yes/no | Whether the box is at the top of the window instead of the bottom. |
| `story_textbox.row.<n>.runs` | setting | number | How many runs of one color a row has. |
| `story_textbox.row.<n>.run.<n>.text` | setting | text | The text of a run, already in the player's language. |
| `story_textbox.row.<n>.run.<n>.color` | setting | number | The font color of a run, from 0 to 10. |
| `story_textbox.speaker` | setting | text | The speaker's name (also in the first row); empty if nobody speaks. |
| `story_textbox.speaker_kind` | setting | text | Who speaks: none, player, partner, character or special. |
| `story_textbox.options` | setting | number | How many options the visible choice has; 0 without a choice. |
| `story_textbox.first_option` | setting | number | The row of the choice's first option. |
| `story_textbox.input` | setting | text | What the box waits for from the player: page, choice or empty. |
| `story_textbox.page` | setting | number | Counts the pages that have appeared: it changes with each new page. |
| `story_advance` | command | — | Confirms, like the confirm button, while the box waits for the player. |
| `story_choose` | command | number | Picks an option of the visible choice, from 0, like a click on it. |
| `story_cancel` | command | — | Cancels, like the cancel button, while the box waits for the player. |
| `story.input(): string` | query | text | What the box waits for from the player: page (its confirmation), choice (an option) or "" (nothing). |
| `story.textbox(): table` | query | table | The box: open, kind, size (columns, rows), top, opening, origin, prompt, input, page, speaker (name, kind), rows (each with runs: text, color), cursor_row and cursor_columns. |
| `story.choice(): table?` | query | table | The visible choice: options (text and row of each) and cursor (from 0); nil without a choice. |
| `story.advance(): boolean, string?` | action | yes/no | Asks to confirm: the page goes on or the choice takes the cursor's option. |
| `story.choose(option: integer): boolean, string?` | action | yes/no | Asks to pick an option of the choice, from 0. |
| `story.cancel(): boolean, string?` | action | yes/no | Asks to cancel, like the cancel button. |
| `story.changed` | event | table | The box changed: it opened, grew, another page, the cursor. Comes from `story_textbox.revision`. |
| `story.text` | event | table | A new page appears. Comes from `story_textbox.page`. |
| `story.input` | event | table | The box started or stopped waiting for the player. Comes from `story_textbox.input`. |

### `dialog`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `dialog.revision` | setting | number | Goes up each time the dialog below changes. |
| `dialog.text` | setting | text | The text key of what the dialog says. |
| `dialog.file` | setting | text | The save file it talks about, or empty. |
| `dialog.question` | setting | yes/no | Whether it is a question (yes or no); otherwise a notice (accept). |
| `dialog.start_on_yes` | setting | yes/no | Whether the question starts on yes, like the original's new game one. |
| `dialog.at_title` | setting | yes/no | Whether the title screen shows it. |
| `dialog_answer` | command | yes/no | The dialog's answer: true only for yes. |
| `dialog.state(): table` | query | table | The dialog: text_key, file, question, start_on_yes, at_title and options. |
| `dialog.options(): table` | query | table | Its options in order (id, label_key, yes): yes and no in a question, accept in a notice. |
| `dialog.is_open(): boolean` | query | yes/no | Whether the dialog is shown, waiting for its answer. |
| `dialog.answer(option: integer): boolean, string?` | action | yes/no | Answers with one of its options, from 0. |
| `dialog.cancel(): boolean, string?` | action | yes/no | Cancels: no to a question, accept to a notice. |
| `dialog.changed` | event | table | The game set the text of a dialog. Comes from `dialog.revision`. |

### `naming`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `naming_box.revision` | setting | number | Goes up each time the naming box below changes. |
| `naming_box.title` | setting | text | The text key of who is being named. |
| `naming_box.length` | setting | number | The letters the name can have. |
| `naming_box.name.<n>` | setting | text | A letter of the typed name; empty if there is none. |
| `naming_box.rows` | setting | number | The rows of the letter grid. |
| `naming_box.columns` | setting | number | The columns of the letter grid. |
| `naming_box.cell.<n>.<n>` | setting | text | The letter of a grid cell; a space if it is empty. |
| `naming_box.cursor_row` | setting | number | The cursor's row in the grid; -1 on a button. |
| `naming_box.cursor_column` | setting | number | The cursor's column in the grid; -1 on a button. |
| `naming_box.cursor_button` | setting | number | The cursor's button: 0 Back, 1 Accept; -1 in the grid. |
| `naming_box.pages` | setting | number | The pages of letters the player's language has (its own, then the Latin one). |
| `naming_box.page` | setting | number | The page of letters shown, from 0. |
| `naming_box.page_name` | setting | text | The text key of the shown page's name. |
| `naming_write` | command | text | Types the grid letters it carries, like the keyboard. |
| `naming_erase` | command | — | Removes the last letter, like cancel. |
| `naming_accept` | command | — | Accept: the game takes the name if it is not empty. |
| `naming.is_open(): boolean` | query | yes/no | Whether the naming box is shown, waiting for a name. |
| `naming.state(): table` | query | table | The box: title_key, length, letters, name, grid (rows, columns), cursor (row, column, button) and page (index, count, name_key). |
| `naming.cell(row: integer, column: integer): string` | query | text | The letter of a grid cell, from 0; " " if it is empty. |
| `naming.write(letters: string): boolean, string?` | action | yes/no | Asks to type grid letters at the end of the name. |
| `naming.erase(): boolean, string?` | action | yes/no | Asks to remove the last letter. |
| `naming.accept(): boolean, string?` | action | yes/no | Asks to accept the name; the game does not take an empty one. |
| `naming.changed` | event | table | The name, the cursor or the grid changed. Comes from `naming_box.revision`. |

### `clock`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `clock.now(): table` | query | table | The time: year, day, hour, minute, night, phase (morning, day, late, night) and running (whether the game's time runs). |
| `clock.changed` | event | table | The field state changed, the time included. Comes from `hud.revision`. |

### `field`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `field.fade(): number` | query | number | How dark the map change's fade is, from 0 to 1. |
| `field.map_title(): string?` | query | text | The text key of the map name shown on arrival, or nil. |
| `field.minimap(): table` | query | table | The minimap: shown (the option and the field allow it), covered (a window covers it) and size. |
| `field.panels_shown(): boolean` | query | yes/no | Whether the field's status panels show (not in battles, events or menus). |
| `field.player(): table` | query | table | Where the player is in the window: x and y as a percentage. |
| `field.shop_job(): table?` | query | table | The shop job's tally while it lasts (tally, goal, better_pay, customer, customers, top, bonus, bonus_icon, bonus_icon_rect, tier, improved), or nil. |
| `field.fade` | event | table | The fade changed. Comes from `screen_fade`. |
| `field.map_title` | event | table | The map name shown changed. Comes from `map_title_key`. |
| `field.minimap` | event | table | Whether the minimap can be seen, or whether something covers it, changed. Comes from `hud.minimap_allowed hud.minimap_covered battle.active`. |
| `field.dangers(): table` | query | table | The danger marks over the wild monsters that would crush the partner: slot, x and y (percentage); empty with the option off or the field stopped. |
| `field.shop_job` | event | table | The shop job changed. Comes from `shop_job.revision`. |
| `field.danger` | event | table | The danger marks changed. Comes from `hud.danger.revision`. |
| `field.farm_bubble(): table?` | query | table | The Meat bubble over the meat farmer: x and y (percentage), icon and icon_rect; nil while no harvest waits, the farmer is off the window, the field is stopped or the option is off. |
| `field.farm` | event | table | The farm bubble changed. Comes from `hud.farm.revision`. |

### `field_numbers`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `field.numbers` | setting | text | The numbers drawn last, seven values each: the anchor's x and y in percent of the window, the first digit's offset from it in pixels (x, y), the value, the colour and the icon. |
| `field.numbers.revision` | setting | number | Goes up each time those numbers change. |

### `partner`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `partner.status(): table` | query | table | The bars (meters: id, label_key, value, min, max, two_tone, mood), the HP and MP (pools) and what it thinks of the map (area: liked, disliked or nil). |
| `partner.needs(): table` | query | table | The needs in order: id, label_key, active and urgency (1 the most urgent; 0 if it does not have it). |
| `partner.alerts(): table` | query | table | The alerts in order (low_hp, low_mp, scold): id, label_key, active, icon and icon_rect. |
| `partner.care(): table` | query | table | The care menu's rows, the most urgent first: need, filter and urgent; and urgent, whether any is. |
| `partner.gauges(): table` | query | table | The need meters in order (hunger, toilet, tired): id, label_key, value, max, fill (percentage) and active. |
| `partner.bubble(): table` | query | table | Where its head is in the window: visible, x, y (percentage) and evolving (the evolution bubble's box, or nil). |
| `partner.extras(): table?` | query | table | Care mistakes, battles and hours lived; nil if the player has the status extras off. |
| `partner.praise(): boolean` | action | yes/no | Asks to praise it. |
| `partner.scold(): boolean` | action | yes/no | Asks to scold it. |
| `partner.toggle_technique(slot: integer): boolean, string?` | action | yes/no | Asks to equip or remove the move of that slot of the species. |
| `partner.changed` | event | table | Something about the partner changed; name says which setting. Comes from `hud.revision partner.revision hud.meter.0.label hud.meter.1.label hud.pool.0.label hud.pool.1.label hud.need.0.label hud.need.1.label hud.need.2.label hud.need.3.label hud.need.4.label hud.need.5.label hud.gauge.0.label hud.gauge.1.label hud.gauge.2.label hud.alert.0.label hud.alert.1.label hud.alert.2.label`. |
| `partner.bubble_moved` | event | table | Its head moved in the window. Comes from `hud.partner.revision`. |

### `bag`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `bag.count(): integer` | query | number | The bag's slots. |
| `bag.money(): integer` | query | number | The player's money. |
| `bag.field(index: integer, name: string): any` | query | number or text | A piece of data of a slot, or its default value. |
| `bag.slot(index: integer): table` | query | table | A slot: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite, care (the kinds of care it answers: food, hp, mp, medicine). |
| `bag.result(): table?` | query | table | The answer to the last action: key (the message's key) and item; nil before any. |
| `bag.use(index: integer): boolean, string?` | action | yes/no | Asks to use the item of a slot. |
| `bag.drop(index: integer): boolean, string?` | action | yes/no | Asks to drop the item of a slot. |
| `bag.move(from: integer, to: integer): boolean, string?` | action | yes/no | Asks to swap two slots. |
| `bag.sort(order: integer): boolean, string?` | action | yes/no | Asks to sort the bag in an order. |
| `bag.changed` | event | table | The bag changed. Comes from `bag.revision`. |
| `bag.result` | event | table | The game answered a bag action. Comes from `bag.result`. |

### `player`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `player.profile(): table` | query | table | The player: name, level, bits, seconds, raised, medals, items, cards. |
| `player.medals(): table` | query | table | The medals the game publishes (not a fixed number): held and name_key. |
| `player.tools(): table` | query | table | The player page's tool slots in order: id, owned, sprite, icon, icon_rect, gauge, gauge_full. |
| `player.city(): table` | query | table | The city: recruited, total and prosperity. |
| `player.card.<n>.icon` | setting | text | The card's own icon; empty for the game's. |

### `options`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `options.list(menu: string?): table` | query | table | The options page's options in order, or with `developer` the ones that only the hidden developer menu lists: name, kind (toggle, list, range), label_key, help_key, help_prompt (the action whose control `{key}` in the help names), tab, default, original, values, texts, min, max, and classic and retail (what each style gives an option of the style group). |
| `options.get(name: string): any` | query | number or text | An option's value now (or its default value); nil if it does not exist. |
| `options.value_of(option: table|string, value: any): any` | query | number or text | The value an option (its name, or one of options.list()) takes for a published value, by its rules as options.list() gives them (min and max, values, or on and off): a number rounded and kept from min to max, one of its values, or true or false; its default for any other value. |
| `options.set(name: string, value: any): boolean, string?` | action | yes/no | Asks to give an option a value; checks the type and the values it accepts, and refuses an option the game fixes. |
| `options.variant(): string?` | query | text | The name key of the game variant (the game mode) of the game being played; nil at the title. |
| `options.locked(name: string): boolean` | query | yes/no | Whether the game being played fixes the option at one value (Classic Enhanced fixes those that change the rules); set refuses it while the game lasts. |
| `options.follows_host(name: string): boolean` | query | yes/no | Whether the option is fixed at the co-op host's value: the ones that change the game, while a guest plays in the host's world. |
| `options.available(name: string): boolean` | query | yes/no | Whether the content the option switches is installed: false for card packs without the card game, for one. The page leaves its row out. |
| `options.style(): string` | query | text | The style the options of the style group add up to: classic or retail when every one that is installed and free is on that side, custom otherwise. It is worked out each time, never saved. |
| `options.set_style(style: string): boolean, string?` | action | yes/no | Asks to put every option of the style group on one side, classic or retail; those the game fixes stay as they are. |
| `options.variant` | setting | text | The name key of the game variant being played; empty at the title. See options.variant(). |
| `options.locked.<name>` | setting | yes/no | Whether the game being played fixes the option. Read it with options.locked(name). |
| `options.host.<name>` | setting | yes/no | Whether the option is fixed at the co-op host's value. Read it with options.follows_host(name). |
| `options.available.<name>` | setting | yes/no | Whether the content an option switches is installed; unset for the options that need none. Read it with options.available(name). |
| `options.changed` | event | table | An option changed; name says which and value its value. Comes from `@options`. |

### `battle`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `battle.revision` | setting | number | Goes up each time the fighters, the command strip, the finisher or the bag change. |
| `battle.phase` | setting | text | The phase: intro (the opening), fight, victory (the poses), end (the end box) or closing (the strip goes up). |
| `battle.frame_seconds` | setting | number | How long a battle frame lasts, for the pace of the end box. |
| `battle.fast` | setting | yes/no | Whether the battle runs at double speed. |
| `battle.menu.count` | setting | number | How many commands the strip has. |
| `battle.menu.<n>.command` | setting | number | The command's number (1 run... 8 to 11 the moves, 12 the finisher). |
| `battle.menu.<n>.label` | setting | text | The text key of the command's or move's name. |
| `battle.menu.<n>.icon` | setting | text | The command's icon in the skin's sheets; empty for the finisher. |
| `battle.menu.<n>.available` | setting | yes/no | Whether the command can be given now. |
| `battle.menu.<n>.current` | setting | yes/no | Whether it is the command the partner follows now. |
| `battle.menu.<n>.mp_cost` | setting | number | The MP the move costs the partner now; 0 for the other commands. |
| `battle.menu.<n>.problem` | setting | text | In a folder battle, the text key of why the move cannot be ordered now (not enough MP, finisher not ready...); empty when it can. |
| `battle.menu.<n>.area` | setting | text | In a folder battle, a technique's area: around_self, around_target or global; empty when it reaches its target alone. |
| `battle.menu.<n>.friendly_fire` | setting | yes/no | In a folder battle, whether the technique also hits the partner's own side. |
| `battle.menu.<n>.icon_image` | setting | text | A technique of a pack's added specialty: that specialty's icon (an image path) to draw instead of the icon's sprite; empty otherwise. |
| `battle.menu.motion` | setting | number | Goes up each time the strip or the partner's bars move, or the icon under the cursor blinks. |
| `battle.menu.top` | setting | number | The strip's top edge, in lines from the screen's center. |
| `battle.menu.bottom` | setting | number | The strip's bottom edge. |
| `battle.menu.blink` | setting | yes/no | Whether the icon under the cursor shows its second frame. |
| `battle.bars.hp_x` | setting | number | The left edge of the partner's HP bar while it enters or leaves. |
| `battle.bars.mp_x` | setting | number | The left edge of the partner's MP bar while it enters or leaves. |
| `battle.fighter.count` | setting | number | How many fighters there are: the partner (0, in co-op this player's own) and the enemies. |
| `battle.fighter.<n>.name` | setting | text | The text key of its name. |
| `battle.fighter.<n>.status` | setting | text | The text key of its status ailment, or empty. |
| `battle.fighter.<n>.hp` | setting | number | A fighter's HP. |
| `battle.fighter.<n>.max_hp` | setting | number | A fighter's maximum HP. |
| `battle.fighter.<n>.mp` | setting | number | A fighter's MP. |
| `battle.fighter.<n>.max_mp` | setting | number | A fighter's maximum MP. |
| `battle.fighter.<n>.fainted` | setting | yes/no | Whether it has fainted. |
| `battle.fighter.<n>.hp_bar` | setting | yes/no | Whether its HP bar is shown now (an enemy's, for a while after taking damage). |
| `battle.fighter.<n>.id` | setting | number | Its number in the battle, the one battle.hp_bars names an enemy by. |
| `battle.fighter.<n>.tag` | setting | text | A foe's letter (A, B...) when another foe is of its species; empty otherwise. |
| `battle.fighter.<n>.targeted` | setting | yes/no | In a Folder battle, whether the next orders aim at this foe. |
| `battle.fighter.<n>.queued` | setting | yes/no | In a Folder battle, whether the active or a waiting order aims at this foe. |
| `battle.ally.count` | setting | number | How many other players' partners fight beside the partner (co-op; 0 otherwise). |
| `battle.ally.<n>.name` | setting | text | The text key of an ally's name. |
| `battle.ally.<n>.status` | setting | text | The text key of an ally's status ailment, or empty. |
| `battle.ally.<n>.hp` | setting | number | An ally's HP. |
| `battle.ally.<n>.max_hp` | setting | number | An ally's maximum HP. |
| `battle.ally.<n>.mp` | setting | number | An ally's MP. |
| `battle.ally.<n>.max_mp` | setting | number | An ally's maximum MP. |
| `battle.ally.<n>.fainted` | setting | yes/no | Whether an ally has fainted. |
| `battle.ally.<n>.hp_bar` | setting | yes/no | Always on for an ally. |
| `battle.ally.<n>.revive_seconds` | setting | number | The countdown to revive a fainted ally; -1 without one. |
| `battle.ally.<n>.order` | setting | text | The text key of an ally's current order: its command, its Folder move or stance. |
| `battle.ally.<n>.throw_target` | setting | yes/no | In a co-op guest's battle, whether its next thrown item flies to this ally (tab_previous and tab_next pick it while the bag is open). |
| `battle.finisher.progress` | setting | number | How much the finisher gauge has charged. |
| `battle.finisher.goal` | setting | number | How much it has to charge to be full. |
| `battle.finisher.ready` | setting | yes/no | Whether the finisher is ready. |
| `battle.finisher.charging` | setting | yes/no | Whether the aura, in which each press charges the finisher, lasts. |
| `battle.finisher.charge` | setting | number | The aura's charge, as a percentage. |
| `battle.finisher.gauge` | setting | text | The charge gauge over the partner during the aura: its top-left corner (x, y as percentages), or empty. |
| `battle.revive_seconds` | setting | number | The countdown to revive the fainted partner; -1 without one. |
| `battle.match_seconds` | setting | number | The clock of a cup battle; -1 in the other battles. |
| `battle.weather.kind` | setting | text | The field's weather in this battle (the weather_effects option): clear, cloudy, light_rain, heavy_rain, light_snow, heavy_snow, fog, storm or wind; empty without weather (a map without it, an arena, a cup or a versus battle). |
| `battle.weather.up.count` | setting | number | How many specialties the weather favours. |
| `battle.weather.up.<n>.name` | setting | text | The name key of a specialty the weather favours (battle.specialty.&lt;n&gt; for a base one). |
| `battle.weather.down.count` | setting | number | How many specialties the weather hinders. |
| `battle.weather.down.<n>.name` | setting | text | The name key of a specialty the weather hinders. |
| `battle.bag.available` | setting | yes/no | Whether the bag can be opened. |
| `battle.bag.open` | setting | yes/no | Whether the bag is open over the battle. |
| `battle.folder.active` | setting | yes/no | Whether the battle is a Folder battle: the strip gives orders and stances. |
| `battle.folder.move` | setting | text | The text key of the active order's move, or empty. |
| `battle.folder.phase` | setting | text | The active order's phase: processing, positioning, preparing, executing, recovering or empty. |
| `battle.folder.phase_percent` | setting | number | How far a timed phase is, in percent. |
| `battle.folder.queue.count` | setting | number | How many orders wait. |
| `battle.folder.queue.<n>.move` | setting | text | The text key of a waiting order's move, the next first. |
| `battle.folder.queue.<n>.target` | setting | text | The name key of the foe a waiting order aims at; empty when it aims at none. |
| `battle.folder.queue.<n>.tag` | setting | text | The letter of the foe a waiting order aims at (battle.fighter.&lt;n&gt;.tag). |
| `battle.folder.active_target` | setting | text | The name key of the foe the active order aims at; empty when it aims at none. |
| `battle.folder.active_tag` | setting | text | The letter of the foe the active order aims at. |
| `battle.folder.committed` | setting | yes/no | Whether the active order's technique has thrown what lands: a hit no longer stops it. |
| `battle.folder.stance` | setting | text | The stance the partner moves by now: aggressive, hold, distance or guard (hold while the defense is broken). |
| `battle.folder.broken_seconds` | setting | number | The seconds the broken defense lasts yet. |
| `battle.folder.stance_delay_seconds` | setting | number | The seconds before another change of stance may apply (0 when none waits); a technique fired from Guard starts it. |
| `battle.folder.bar` | setting | number | The partner's defense bar: the damage taken lately. |
| `battle.folder.bar_max` | setting | number | The defense bar's capacity; full, the defense breaks. |
| `battle.folder.broken` | setting | yes/no | Whether the partner's defense is broken now. |
| `battle.folder.target` | setting | text | The name key of the foe the next orders aim at; empty without one. |
| `battle.folder.target_tag` | setting | text | The letter of the foe the next orders aim at. |
| `battle.folder.notice` | setting | text | For a few seconds after an order ends other than done, the text key of how (cancelled, interrupted, invalid, replaced); empty otherwise. |
| `battle.folder.notice_move` | setting | text | The move name key of the order the notice tells about. |
| `battle.folder.notice_reason` | setting | text | The text key of why that order ended; empty when the ending says it all. |
| `battle.folder.notice_by` | setting | text | A replaced order's notice: the move name key of the order that took its place. |
| `battle.item_in_flight` | setting | yes/no | Whether a thrown item is on its way to the partner. |
| `battle.end.outcome` | setting | text | The text key of the result in the end box. |
| `battle.end.count` | setting | number | How many lines the end box has. |
| `battle.end.<n>.parts` | setting | text | The pieces of a line, separated by |: text keys or marks in braces. |
| `battle.end.<n>.name` | setting | text | The text key of the line's name ({name}). |
| `battle.end.<n>.subject` | setting | text | The text key of who it refers to ({subject}). |
| `battle.end.<n>.amount` | setting | number | The line's number ({amount}). |
| `battle.end.stat.<n>.value` | setting | number | A stat before the gain (HP, MP, attack, defense, speed, brain). |
| `battle.end.stat.<n>.max` | setting | number | That stat's cap. |
| `battle.end.gain.<n>.value` | setting | number | How much that stat goes up. |
| `battle.end.bits` | setting | number | The bits earned. |
| `battle.end.money` | setting | number | The money with the bits already in. |
| `battle.end.count_delay_frames` | setting | number | The frames before the stats start to go up. |
| `battle.end.wait_frames` | setting | number | The frames each line of the end box waits. |
| `battle.intro.revision` | setting | number | Goes up each time the battle's opening changes. |
| `battle.intro.step` | setting | text | The opening's step: anger, banner, burst or done. |
| `battle.intro.anger.<n>.shown` | setting | yes/no | Whether the anger mark over an enemy is shown. |
| `battle.intro.anger.<n>.x` | setting | number | Where that mark is, as a percentage of the width. |
| `battle.intro.anger.<n>.y` | setting | number | Where that mark is, as a percentage of the height. |
| `battle.intro.anger.scale` | setting | number | The size of the marks, as a percentage. |
| `battle.intro.flee.<n>.shown` | setting | yes/no | Whether the mark over a fleeing character is shown. |
| `battle.intro.flee.<n>.x` | setting | number | Where it is, as a percentage of the width. |
| `battle.intro.flee.<n>.y` | setting | number | Where it is, as a percentage of the height. |
| `battle.intro.flash` | setting | number | The banner's flash, from 0 to 2. |
| `battle.intro.pieces` | setting | text | The banner's pieces: seven numbers each (x, y, width, height, texture, trail, left). |
| `battle.damage.revision` | setting | number | Goes up each time the numbers over the fighters change. |
| `battle.damage.numbers` | setting | text | The numbers over the fighters: seven values each (x, y, dx, dy, value, color, icon). |
| `battle.damage.advantages` | setting | text | One value per number, in the same order: how its hit's specialty fared (2, 1, 0, -1, -2). |
| `damage_arrows` | option | yes/no | Whether the numbers show the damage arrows. |
| `battle.hp_bars.revision` | setting | number | Goes up each time the enemies' health bars, the markers or the fainted partner's countdown change. |
| `battle.hp_bars.always` | setting | yes/no | Whether the enemies' health bars are shown for the whole battle. |
| `battle.hp_bars` | setting | text | The enemies' health bars: nine values each. |
| `battle.markers` | setting | text | The 1P and COM markers of a cup battle between two of the same species: three values each. |
| `battle.death_countdown` | setting | text | The countdown over the fainted partner: seven values, or empty. |
| `battle.stun_signs` | setting | text | The stun signs over the fighters: four values each (left, top, width, height as percentages). |
| `battle.shout.revision` | setting | number | Goes up each time the player's shout changes. |
| `battle.shout.shown` | setting | yes/no | Whether the player's shout is shown. |
| `battle.shout.text` | setting | text | The text key of the shout. |
| `battle.shout.anchor_x` | setting | number | Where the shout is anchored, as a percentage of the width. |
| `battle.shout.anchor_y` | setting | number | Where the shout is anchored, as a percentage of the height. |
| `battle.shout.node_x` | setting | number | The partner's point from the screen's center. |
| `battle.shout.node_y` | setting | number | The partner's point from the screen's center. |
| `battle.shout.y` | setting | number | The shout's line. |
| `battle.shout.hop` | setting | number | The shout's hop. |
| `battle.shout.scale` | setting | number | The shout's size. |
| `battle_command` | command | number | Gives the partner a command (its number, battle.menu.&lt;n&gt;.command). For an addon, only in the fight phase, or a stance in a Folder battle's opening. |
| `battle_bag_open` | command | — | Opens the player's bag. For an addon, only in the fight phase. |
| `battle_bag_close` | command | — | Closes the player's bag and returns to the battle. For an addon, only with the bag open. |
| `battle_charge` | command | — | A press of the finisher's charge. For an addon, only in the fight phase. |
| `battle_close` | command | — | Closes the battle's end box. For an addon, only in the end phase. |
| `battle_end_count` | command | — | A step of the count of the bits at the battle's end. For an addon, only in the end phase. |
| `battle_end_counted` | command | — | The count of the bits at the battle's end has finished. For an addon, only in the end phase. |
| `battle.state(): table` | query | table | The battle: phase, active, fast, frame_seconds, bag (available, open, item_in_flight), revive_seconds and match_seconds (or nil), cup (a cup battle) and helper (a co-op guest whose partner is not in the fight: no orders, its finisher key cheers). |
| `battle.fighters(): table` | query | table | The fighters, the partner first: name_key, status_key, hp, max_hp, mp, max_mp, fainted, hp_bar, id, tag, targeted and queued. |
| `battle.allies(): table` | query | table | The other players' partners fighting beside this player's in a co-op battle (empty otherwise): name_key, status_key, hp, max_hp, mp, max_mp, fainted and revive_seconds (a fallen ally's countdown, or nil). |
| `battle.commands(): table` | query | table | The command strip, the finisher first: command, label_key, icon, available, current, mp_cost, problem_key (folder battle: why the move cannot be ordered now, or ""), area and friendly_fire (folder battle: the technique's area, "" for one target, and whether it hits allies), icon_image (a pack's added specialty's icon, or ""). |
| `battle.finisher(): table` | query | table | The finisher: progress, goal, ready, charging (the aura), charge (as a percentage) and gauge (the charge gauge's top-left corner over the partner: x, y as percentages, or nil). |
| `battle.folder(): table` | query | table | The folder battle's order panel: active, move_key, phase, phase_percent, committed, active_target_key, active_tag, queue (move keys), queue_targets (their foes' name keys), queue_tags, target_key, target_tag, stance, bar, bar_max, broken, broken_seconds, stance_delay_seconds and notice (an order that just ended other than done: key, move_key, reason_key, by_key; or nil). |
| `battle.strip(): table` | query | table | Where the strip and the partner's bars are when entering and leaving: top, bottom, blink, hp_x and mp_x (or nil). |
| `battle.intro(): table` | query | table | The opening: step, anger (3 marks), flee (8), anger_scale, flash and pieces (the banner's pieces, with key). |
| `battle.numbers(): table` | query | table | The numbers over the fighters: x, y (percentage), dx, dy, value, kind (damage, gain, poison), icon and advantage (2 and 1 an advantage, -1 and -2 a disadvantage, 0 none or with damage_arrows off). |
| `battle.hp_bars(): table` | query | table | The enemies' health bars: always and bars (enemy, x, y, left, top, fill, red, green, hp). |
| `battle.markers(): table` | query | table | The 1P and COM markers: fighter (0 the partner, 1 the rival), x and y (percentage). |
| `battle.stun_signs(): table` | query | table | The stun signs over the fighters: left, top, width and height (percentage). |
| `battle.death_countdown(): table?` | query | table | The countdown over the fainted partner (x, y, digit, digit_scale, badge_scale, turn, palette), or nil. |
| `battle.shout(): table?` | query | table | The player's shout (text_key, x, y, node_x, node_y, line, hop, scale), or nil. |
| `battle.result(): table` | query | table | The end box: outcome_key, lines (parts, name_key, subject_key, amount), stats (value, max, gain), bits, money, count_delay_frames and wait_frames. |
| `battle.match(): table` | query | table | What a cup battle shows on top: shown, name, name_y, stats, counted, stat, time_up, time_up_label, box, partner, rival, damage_label, dealt, taken and wipe. |
| `battle.command(command: integer): boolean, string?` | action | yes/no | Asks the partner to follow a command of the strip (its command); only in the fight phase, or a stance in a Folder battle's opening. |
| `battle.charge(): boolean, string?` | action | yes/no | A press of the finisher's charge; only in the fight phase. |
| `battle.open_bag(): boolean, string?` | action | yes/no | Asks to open the bag over the battle (the partner_menu screen); only in the fight phase. |
| `battle.close_bag(): boolean, string?` | action | yes/no | Asks to close the bag and return to the battle. |
| `battle.close(): boolean, string?` | action | yes/no | The end box has finished: the battle closes; only in the end phase. |
| `battle.end_count(): boolean, string?` | action | yes/no | A point or a bit counted in the end box (its sound); only in the end phase. |
| `battle.end_counted(): boolean, string?` | action | yes/no | All the bits in (the sound that ends the count); only in the end phase. |
| `battle.started` | event | table | A battle starts (battle.active becomes true). Comes from `battle.active`. |
| `battle.ended` | event | table | A battle ends, after the end box closes (battle.active becomes false). Comes from `battle.active`. |
| `battle.phase` | event | table | The phase changed; value says which. Comes from `battle.phase`. |
| `battle.changed` | event | table | The fighters, the strip, the finisher, the bag or the counts changed. Comes from `battle.revision`. |
| `battle.speed` | event | table | The battle switched to fast or to normal speed. Comes from `battle.fast`. |
| `battle.strip_moved` | event | table | The strip or the partner's bars moved, or the icon under the cursor blinked. Comes from `battle.menu.motion`. |
| `battle.intro` | event | table | The opening changed. Comes from `battle.intro.revision`. |
| `battle.numbers` | event | table | The numbers over the fighters changed. Comes from `battle.damage.revision`. |
| `battle.overlays` | event | table | The enemies' health bars, the 1P and COM markers or the fainted partner's countdown changed. Comes from `battle.hp_bars.revision battle.hp_bars.always`. |
| `battle.shout` | event | table | The player's shout changed. Comes from `battle.shout.revision`. |
| `battle.match` | event | table | What a cup battle shows on top changed. Comes from `tournament_match.revision`. |
| `battle_throw` | command | number | Throws the item of a bag slot at the partner (for the console and tests). |

### `tournament_match`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `tournament_match.revision` | setting | number | Goes up each time what is below changes. |
| `tournament_match.shown` | setting | yes/no | Whether it is shown. |
| `tournament_match.name` | setting | text | The name of the fighter in the introduction, as much of it as has come in (already in the language). |
| `tournament_match.name_y` | setting | number | The name's row. |
| `tournament_match.stats` | setting | yes/no | Whether the stats box is shown. |
| `tournament_match.counted` | setting | yes/no | Whether its numbers are shown. |
| `tournament_match.stat.<n>.label` | setting | text | The name of a stat. |
| `tournament_match.stat.<n>.value` | setting | number | The value of a stat. |
| `tournament_match.stat.<n>.width` | setting | number | The width of its bar. |
| `tournament_match.time_up` | setting | yes/no | Whether the time-up notice is shown. |
| `tournament_match.time_up_label` | setting | text | The text of that notice. |
| `tournament_match.box` | setting | yes/no | Whether the damage box is shown. |
| `tournament_match.partner` | setting | text | The partner's name. |
| `tournament_match.rival` | setting | text | The rival's name. |
| `tournament_match.damage_label` | setting | text | The title of the damage box. |
| `tournament_match.dealt` | setting | number | The damage dealt. |
| `tournament_match.taken` | setting | number | The damage taken. |
| `tournament_match.wipe.<n>` | setting | number | The height of one of the curtain's 32 columns, from 0 to 240. |

### `versus`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `versus.revision` | setting | number | Goes up each time the versus changes. |
| `versus.view` | setting | text | The view: menu, host_setup, hosting, join_entry, joining, save_pick, lineup, waiting_lineup, match, intermission, result or error. |
| `versus.cursor` | setting | number | The row with the focus, or in a battle the command pointed at. |
| `versus.battles` | setting | number | How many battles the series has. |
| `versus.choice` | setting | number | The row of the chosen series length. |
| `versus.choices` | setting | number | How many series lengths there are. |
| `versus.arena` | setting | number | The number of the chosen arena (its text is versus.arena.&lt;n&gt;). |
| `versus.arena_choice` | setting | number | The row of the chosen arena. |
| `versus.arenas` | setting | number | How many arenas there are. |
| `versus.code` | setting | text | The room code; empty until there is one. |
| `versus.stage` | setting | text | How the connection stands: creating, waiting or connecting. |
| `versus.typed` | setting | text | The code typed so far. |
| `versus.bad_entry` | setting | yes/no | Whether the last code was not valid. |
| `versus.saves` | setting | number | How many saves there are to choose from. |
| `versus.save.<n>.player` | setting | text | The name of the save's player. |
| `versus.save.<n>.nickname` | setting | text | The partner's name. |
| `versus.save.<n>.partners` | setting | number | How many partners it has. |
| `versus.save.<n>.usable` | setting | yes/no | Whether it has partners for the whole series. |
| `versus.partners` | setting | number | How many partners there are to choose from. |
| `versus.partner.<n>.name` | setting | text | The partner's name. |
| `versus.partner.<n>.species` | setting | text | The text key of its species. |
| `versus.partner.<n>.stats` | setting | text | Its stats in a text. |
| `versus.partner.<n>.picked` | setting | yes/no | Whether it is already chosen. |
| `versus.picks` | setting | number | How many partners are chosen. |
| `versus.pick.<n>.name` | setting | text | The name of a chosen one, in order. |
| `versus.local` | setting | number | The player's side: 0 the host's, 1 the guest's. |
| `versus.round` | setting | number | The battle being shown, from 1. |
| `versus.wins.<n>` | setting | number | The wins of each side (0 and 1). |
| `versus.clock` | setting | number | The seconds on the battle's clock. |
| `versus.stalled` | setting | yes/no | Whether the rival has sent nothing for a while. |
| `versus.leave_asked` | setting | yes/no | Whether another cancel leaves the versus. |
| `versus.blink` | setting | yes/no | Whether the icon pointed at shows its second frame. |
| `versus.f.<n>.hp` | setting | number | The HP of a side (0 and 1). |
| `versus.f.<n>.max_hp` | setting | number | Its maximum HP. |
| `versus.f.<n>.mp` | setting | number | Its MP. |
| `versus.f.<n>.max_mp` | setting | number | Its maximum MP. |
| `versus.f.<n>.segments` | setting | number | The lit letters of the finisher, from 0 to 6. |
| `versus.f.<n>.finisher_ready` | setting | yes/no | Whether the finisher is ready. |
| `versus.f.<n>.menu` | setting | number | How many commands its strip has. |
| `versus.f.<n>.hover` | setting | number | The command pointed at in its strip (the rival's, its current command). |
| `versus.f.<n>.menu.<n>.icon` | setting | text | The icon of a strip command; empty for the finisher. |
| `versus.f.<n>.menu.<n>.icon_image` | setting | text | The image of a strip technique's added specialty (a pack's), or empty. |
| `versus.f.<n>.command_name` | setting | text | The text key of the command pointed at, or empty. |
| `versus.log` | setting | number | How many lines what has happened has. |
| `versus.log.<n>.key` | setting | text | The text key of the line. |
| `versus.log.<n>.who` | setting | text | Who. |
| `versus.log.<n>.what` | setting | text | The text key of the move, or empty. |
| `versus.log.<n>.amount` | setting | number | How much. |
| `versus.results` | setting | number | How many battles have been played. |
| `versus.result.<n>.outcome` | setting | text | How the player did: won, lost or draw. |
| `versus.winner` | setting | text | Who won the series at the end: you, rival or draw. |
| `versus.error_key` | setting | text | The text key of why it stopped. |
| `versus.error_detail` | setting | text | The error in its own words. |
| `versus.show` | setting | text | What the arena shows: banner, fight, ending, score or nothing; not present without an arena. |
| `versus.score.round` | setting | number | The row of the score screen that moves. |
| `versus.score.offset` | setting | number | How far it has moved, in the original's pixels. |
| `versus.score.flash` | setting | yes/no | Whether the row's flash is shown. |
| `versus.score.black` | setting | number | The opacity of the fade to black, from 0 to 1. |
| `versus.score.results` | setting | number | How many battles have a result. |
| `versus.score.result.<n>` | setting | text | Who won a battle: host, guest or draw. |
| `versus.score.wins.<n>` | setting | number | The wins of each side. |
| `versus.score.losses.<n>` | setting | number | The losses of each side. |
| `versus.score.face.<n>.<n>` | setting | number | The face of a side's fighter in a battle (by its species' number). |
| `versus_action` | command | text | A step in the view: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next, finisher, or pick:&lt;row&gt; to go to a row and confirm it. |
| `versus.state(): table` | query | table | The view, the cursor, the series' battles and, in a battle: round, clock, side (the player's side), wins, stalled, leave_asked, blink and arena (what the arena shows, or nil without one). |
| `versus.setup(): table` | query | table | The host's setup: series and series_count, arena, arena_row and arenas. |
| `versus.connection(): table` | query | table | The connection: stage (creating, waiting, connecting) and code (the room code). |
| `versus.entry(): table` | query | table | The code typed (typed) and whether the last one was not valid (bad). |
| `versus.saves(): table` | query | table | The saves: player, nickname, partners and usable. |
| `versus.lineup(): table` | query | table | The partners (name, species_key, stats, picked) and the chosen ones (picks, their names). |
| `versus.fighters(): table` | query | table | The two sides, the host first: hp, max_hp, mp, max_mp, segments, finisher_ready, hover, icons (the strip), icon_images (an added specialty's image per icon, or "") and command_key (the command pointed at). |
| `versus.log(): table` | query | table | What has happened, the latest last: key, who, what_key and amount. |
| `versus.results(): table` | query | table | The battles played (rounds: won, lost, draw) and the series' winner (winner). |
| `versus.score(): table` | query | table | The score screen: round, offset, flash, black, results and sides (wins, losses, faces). |
| `versus.error(): table` | query | table | Why it stopped: key (text key) and detail. |
| `versus.step(step: string): boolean, string?` | action | yes/no | A step in the view: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next or finisher (the finisher, with its meter full). |
| `versus.pick(row: integer): boolean, string?` | action | yes/no | Goes to a row of the view (or to a command of the player's strip) and confirms it. |
| `versus.changed` | event | table | The versus changed. Comes from `versus.revision`. |

### `online`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `online.revision` | setting | number | Goes up each time the online state changes. |
| `online.open` | setting | yes/no | Whether the rooms screens are open. |
| `online.sample` | setting | yes/no | Whether the list and the room are the development sample's. |
| `online.sample_offered` | setting | yes/no | Whether the switch to the sample rooms is offered (the developer tools are on). |
| `online.list.state` | setting | text | The public room list: loading, ready or unavailable. |
| `online.list.error` | setting | text | Why the list is unavailable (an error code), or empty. |
| `online.rooms` | setting | number | How many rooms the list has. |
| `online.room.<n>.id` | setting | text | The room's id in the list. |
| `online.room.<n>.name` | setting | text | The name its host gave it, or empty. |
| `online.room.<n>.name_key` | setting | text | The text key of its name when it has no name of its own (the sample rooms). |
| `online.room.<n>.mode` | setting | text | Its game mode: campaign, versus, training or free. |
| `online.room.<n>.players` | setting | number | How many players are in it. |
| `online.room.<n>.capacity` | setting | number | How many players fit. |
| `online.room.<n>.ping` | setting | number | The round trip to it in milliseconds; -1 when not measured. |
| `online.room.<n>.joinable` | setting | yes/no | Whether it can be joined now (waiting, not full, a mode this game plays in rooms). |
| `online.room.<n>.code` | setting | text | Its join code. |
| `online.room.<n>.message` | setting | text | The host's message, or empty. |
| `online.room.<n>.host_name` | setting | text | The host's name, or empty. |
| `online.room.<n>.state` | setting | text | waiting, full, starting or in_progress (a game under way that takes players). |
| `online.field` | setting | text | The text field taking the keyboard: filter, code, name, or empty. |
| `online.filter` | setting | text | What is typed in the room search. |
| `online.code` | setting | text | What is typed in the room code field. |
| `online.code_length` | setting | number | How many characters a room code has. |
| `online.quick` | setting | text | none when the quick match found no room to join; else empty. |
| `online.notice` | setting | text | A step the game did not take (a notice code), or empty. |
| `online.can_retry` | setting | yes/no | Whether online_retry has a room to ask for again (one was asked for). |
| `online.profile.name` | setting | text | The name the other players see (kept in the game's settings). |
| `online.profile.named` | setting | yes/no | Whether the player chose that name (false while it is the default one). |
| `online.profile.icon` | setting | text | The profile's icon id. |
| `online.profile.wins` | setting | number | Online versus matches won. |
| `online.profile.losses` | setting | number | Online versus matches lost. |
| `online.profile.draft` | setting | text | The name being typed on the profile screen. |
| `online.profile.relay_only` | setting | yes/no | Rooms connect through the server's relay only, hiding this machine's address. |
| `online.icons` | setting | number | How many icons a profile can pick from. |
| `online.icon.<n>.id` | setting | text | An icon's id, in the screens' order. |
| `online.modes` | setting | number | How many game modes a room lists. |
| `online.mode.<n>.id` | setting | text | A mode's id, in the screens' order. |
| `online.mode.<n>.available` | setting | yes/no | Whether the mode can be played in rooms now. |
| `online.current.active` | setting | yes/no | Whether the player is in a room. |
| `online.current.code` | setting | text | The room's code; empty until it has one. |
| `online.current.name` | setting | text | The room's name, or empty. |
| `online.current.name_key` | setting | text | The text key of its name when it has no name of its own. |
| `online.current.host` | setting | yes/no | Whether this player hosts it. |
| `online.current.listed` | setting | yes/no | Whether it is public (in the list) rather than private (by code only). |
| `online.current.phase` | setting | text | connecting, open, connected, ready, playing or closed. |
| `online.current.mode` | setting | text | The room's game mode. |
| `online.current.capacity` | setting | number | How many players fit. |
| `online.current.error` | setting | text | Why it closed or a step failed (an error code or the game's words), or empty. |
| `online.current.can_start` | setting | yes/no | Whether the host can start now. |
| `online.current.can_ready` | setting | yes/no | Whether this guest can mark itself ready now. |
| `online.current.ready` | setting | yes/no | Whether this player is ready. |
| `online.current.members` | setting | number | How many players are in the room. |
| `online.current.in_progress` | setting | yes/no | Whether the room's game is under way (a guest that readies joins it). |
| `online.current.open_to_join` | setting | yes/no | Whether the room's game, once under way, takes new players (guests coming back to their seat always get in). |
| `online.current.coop_difficulty` | setting | text | The host's co-op difficulty: off, standard, hard, or empty until it is known. |
| `online.current.coop_roam` | setting | text | The room's roam: together, free, or empty until it is known. |
| `online.member.<n>.name` | setting | text | A member's name, or empty. |
| `online.member.<n>.name_key` | setting | text | The text key of a member's name when it has none of its own. |
| `online.member.<n>.icon` | setting | text | The member's profile icon id, or empty when it has not sent one. |
| `online.member.<n>.host` | setting | yes/no | Whether the member hosts the room. |
| `online.member.<n>.ready` | setting | yes/no | Whether the member is ready. |
| `online.member.<n>.local` | setting | yes/no | Whether the member is the player at this machine. |
| `online.member.<n>.arriving` | setting | yes/no | Whether the member's seat is taken while its connection is still being set up. |
| `online_open` | command | — | The rooms screens opened: the list is asked for. |
| `online_close` | command | — | The rooms screens closed. |
| `online_refresh` | command | — | Asks for the room list again. |
| `online_field` | command | text | The text field that takes the keyboard: filter, code, name, or empty for none. |
| `online_filter` | command | text | Replaces the room search's text. |
| `online_code` | command | text | Replaces the code field's text. |
| `online_profile_name` | command | text | Replaces the name being typed on the profile screen. |
| `online_profile_save` | command | — | Keeps the typed name as the profile's (notice name_empty when nothing is left). |
| `online_profile_icon` | command | text | Changes the profile's icon. |
| `online_profile_relay` | command | yes/no | Connects the next rooms through the server's relay only (true) or directly (false). |
| `online_retry` | command | — | Asks again for the room last asked for (hosting, joining from the list or by code). |
| `coop_host` | command | yes/no | The co-op lobby's: opens a room this player hosts, true public (listed), false private (by code only). |
| `online_join` | command | text | Joins a listed room by its id. |
| `coop_join` | command | text | The co-op lobby's: joins a room by the code given (without one it opens the lobby's code entry). |
| `online_join_code` | command | — | Joins a room by the code typed in the code field. |
| `online_quick` | command | — | Joins the first open room of a playable mode, or answers online.quick none. |
| `online_mode` | command | text | The host picks the room's mode. |
| `coop_ready` | command | — | The co-op lobby's: the guest marks itself ready, or not when it was. |
| `coop_start` | command | — | The co-op lobby's: the host starts the room's game. |
| `online_open_to_join` | command | yes/no | The host says whether its game, once under way, takes new players (true, the default) or only guests coming back. |
| `online_coop_roam` | command | text | The host sets the room's roam before its game starts: together or free. |
| `online_leave` | command | — | Leaves the room (the host closes it). |
| `online_dismiss` | command | — | Clears the notice, the quick match's answer and a room that closed. |
| `online_sample` | command | yes/no | Switches to the sample rooms and back (only with the developer tools on). |
| `online.state(): table` | query | table | The screens' state: open, sample, sample_offered, field, filter, code, code_length, quick, notice, notice_key and can_retry. |
| `online.profile(): table` | query | table | The player's online profile: name, named, icon, wins, losses, draft and relay_only. |
| `online.icons(): table` | query | table | The icons a profile can pick: id and label_key. |
| `online.list(): table` | query | table | The room list: state, error, error_key, total and the rooms matching the filter (id, code, name, message, host_name, state, mode, mode_key, players, capacity, ping, ping_level, full, in_progress, joinable). |
| `online.modes(): table` | query | table | The game modes: id, label_key, description_key, short_key, available and selected. |
| `online.room(): table?` | query | table | The room the player is in, or nil: code, name, host, listed, phase, phase_key, mode, mode_key, capacity, error, error_key, detail, can_start, can_ready, ready, in_progress, open_to_join, coop_difficulty, coop_difficulty_key, coop_roam, coop_roam_key and members (name, icon, host, ready, local). |
| `online.error_key(code: string?): string` | query | text | The text key of an error code; unknown codes give online.error.unknown. |
| `online.notice_key(code: string?): string` | query | text | The text key of a notice code. |
| `online.open(): boolean` | action | yes/no | The rooms screens opened. |
| `online.close(): boolean` | action | yes/no | The rooms screens closed. |
| `online.refresh(): boolean` | action | yes/no | Asks for the list again. |
| `online.edit(field: string?): boolean, string?` | action | yes/no | The text field that takes the keyboard: filter, code, name or nil. |
| `online.set_filter(value: string): boolean, string?` | action | yes/no | Replaces the room search's text. |
| `online.set_code(value: string): boolean, string?` | action | yes/no | Replaces the code field's text. |
| `online.host(public: boolean): boolean, string?` | action | yes/no | Opens a room: public (listed) or private (by code only). |
| `online.join(room_id: string): boolean, string?` | action | yes/no | Joins a listed room. |
| `online.join_by_code(code: string?): boolean, string?` | action | yes/no | Joins a room by a code, or by the typed one. |
| `online.quick_match(): boolean` | action | yes/no | Joins the first open playable room, or answers quick = none. |
| `online.set_mode(id: string): boolean, string?` | action | yes/no | The host picks the room's mode. |
| `online.set_ready(ready: boolean): boolean, string?` | action | yes/no | The guest marks itself ready or not. |
| `online.start(): boolean` | action | yes/no | The host starts the game. |
| `online.set_open_to_join(open: boolean): boolean, string?` | action | yes/no | The host says whether its game, once under way, takes new players or only guests coming back. |
| `online.set_coop_roam(roam: string): boolean, string?` | action | yes/no | The host sets the room's roam before its game starts: together or free. |
| `online.leave(): boolean` | action | yes/no | Leaves the room. |
| `online.set_name_draft(value: string): boolean, string?` | action | yes/no | Replaces the name being typed on the profile screen. |
| `online.save_name(): boolean` | action | yes/no | Keeps the typed name as the profile's. |
| `online.set_icon(id: string): boolean, string?` | action | yes/no | Changes the profile's icon. |
| `online.set_relay_only(on: boolean): boolean, string?` | action | yes/no | Connects the next rooms through the server's relay only, or directly when possible. |
| `online.retry(): boolean` | action | yes/no | Asks again for the room last asked for, after a failure. |
| `online.dismiss(): boolean` | action | yes/no | Clears the notice, the quick match's answer and a closed room. |
| `online.set_sample(on: boolean): boolean, string?` | action | yes/no | Switches to the sample rooms and back. |
| `online.changed` | event | table | The list, the room or the screens' state changed. Comes from `online.revision`. |
| `coop_open` | command | — | The co-op lobby's: opens it on a fresh page, not hosting yet. |
| `coop_connect` | command | — | The co-op lobby's: joins the room whose code the join page holds. |
| `coop_close` | command | — | The co-op lobby's: leaves it; a connected peer stays for the save step. |
| `coop.view` | setting | text | The page the co-op lobby is on: closed, menu, join_entry, hosting, joining, connected or error. |
| `coop.code` | setting | text | The code of the game this player hosts or joins. |
| `coop.typed` | setting | text | The part of a code typed so far. |
| `coop.error` | setting | text | Why the connection failed, as the id of its message; empty for no failure. |
| `coop.role` | setting | text | Who this player is: host or guest. |
| `coop.connected` | setting | yes/no | Whether the players are connected. |
| `coop.local_ready` | setting | yes/no | Whether this player is ready. |
| `coop.remote_ready` | setting | yes/no | Whether the host is ready, or every guest for the host. |
| `coop.can_start` | setting | yes/no | Whether the host can start: every guest is ready. |
| `coop.in_progress` | setting | yes/no | Whether the game has already started. |
| `coop.open_to_join` | setting | yes/no | Whether new players can still join. |

### `carer`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `poop_care.revision` | setting | number | Goes up each time the score, the bag or the achievements change. |
| `poop_care.on` | setting | yes/no | Whether the poop cleanup is on (the poop_cleanup option). |
| `poop_care.kit` | setting | yes/no | Whether the player has the bag and scoop. |
| `poop_care.prompt` | setting | text | What the action key does here: scoop next to a pile, throw next to a bin, or empty. |
| `poop_care.prompt_x` | setting | number | Where the pile or bin of the prompt is, as a fraction of the window's width, or -1. |
| `poop_care.prompt_y` | setting | number | Where the pile or bin of the prompt is, as a fraction of the window's height, or -1. |
| `poop_care.hint` | setting | text | Where the field hint points while no prompt is up: pile (the nearest pile, while the bag has room), bin (the nearest bin, while the bag holds any) or empty. |
| `poop_care.hint_x` | setting | number | Where the hint's arrow goes, on a ring around the player, as a fraction of the window's width, or -1. |
| `poop_care.hint_y` | setting | number | Where the hint's arrow goes as a fraction of the window's height, or -1. |
| `poop_care.hint_angle` | setting | number | The hint's direction on the window, in degrees clockwise from the right. |
| `poop_care.bag` | setting | number | How many piles the bag holds now. |
| `poop_care.capacity` | setting | number | How many piles the bag holds at most. |
| `poop_care.score` | setting | number | The carer score, never below 0. |
| `poop_care.level` | setting | text | The text key of the carer level. |
| `poop_care.level_index` | setting | number | The carer level, from 0 (novice) to 4 (master carer). |
| `poop_care.level_from` | setting | number | The score the current level starts at. |
| `poop_care.level_next` | setting | number | The score the next level starts at, or -1 at the top level. |
| `poop_care.progress` | setting | number | How far the score is toward the next level, from 0 to 100. |
| `poop_care.title` | setting | yes/no | Whether the player holds the master title. |
| `poop_care.popup` | setting | number | The last points won (positive) or lost (negative). |
| `poop_care.popup_revision` | setting | number | Goes up each time points are won or lost. |
| `poop_care.achievement.count` | setting | number | How many achievements there are. |
| `poop_care.achievement.<n>.id` | setting | text | The achievement's id. |
| `poop_care.achievement.<n>.held` | setting | yes/no | Whether the achievement is unlocked. |
| `poop_care.achievement.<n>.partner` | setting | yes/no | Whether it is the partner's own, of its current life. |
| `poop_care.achievement.<n>.progress` | setting | number | How far the counter of an achievement that counts something is, capped at its goal; -1 for one without a counter. |
| `poop_care.achievement.<n>.goal` | setting | number | The count that unlocks it (piles, bags emptied in File City, clean days, or the piles the partner left for Always Clean); -1 for one without a counter. |
| `poop_care.achievement.<n>.reward.count` | setting | number | How many fixed items the achievement's reward has (0 without a reward). |
| `poop_care.achievement.<n>.reward.<i>.name` | setting | text | The text key of a reward item. |
| `poop_care.achievement.<n>.reward.<i>.count` | setting | number | How many of that item. |
| `poop_care.achievement.<n>.reward.gifts` | setting | number | How many surprise gifts the reward draws. |
| `poop_care.achievement.<n>.reward.bits` | setting | number | The bits the reward pays the player. |
| `poop_care.achievement.<n>.reward.happiness` | setting | number | The happiness the reward gives the partner. |
| `poop_care.legacy.count` | setting | number | How many achievements earlier partners kept. |
| `poop_care.legacy.<n>.species` | setting | text | The text key of the earlier partner's species. |
| `poop_care.legacy.<n>.life` | setting | number | Which life it was, from 1. |
| `poop_care.legacy.<n>.id` | setting | text | The achievement's id. |
| `poop_care.streak` | setting | number | The clean streak: the days in a row with none of the partner's poop left on the ground. |
| `poop_care.streak_next` | setting | number | The days of the next streak prize, or -1 past the last one. |
| `poop_care.next_reward.level` | setting | text | The text key of the next carer level, whose prize the rest tell, or empty at the top level. |
| `poop_care.next_reward.count` | setting | number | How many fixed items the next level's prize has. |
| `poop_care.next_reward.<n>.name` | setting | text | The text key of the prize's item. |
| `poop_care.next_reward.<n>.count` | setting | number | How many of that item. |
| `poop_care.next_reward.gifts` | setting | number | How many surprise gifts the prize draws (a missing card, an evolution item or a rare item). |
| `poop_care.next_reward.bits` | setting | number | The bits the prize pays the player. |
| `poop_care.next_reward.happiness` | setting | number | The happiness the prize gives the partner. |
| `poop_care.next_reward.bag_size` | setting | number | The bag's new size from that level on, or 0 when it stays. |
| `poop_care.next_reward.title` | setting | yes/no | Whether that level gives the carer title. |
| `poop_care.toast.shown` | setting | yes/no | Whether a notice is shown now. |
| `poop_care.toast.key` | setting | text | The notice's text key. |
| `poop_care.toast.name` | setting | text | The text key the notice's {name} stands for, or empty. |
| `poop_care.toast.thing` | setting | text | The text key the notice's {thing} stands for, or empty. |
| `poop_care.toast.number` | setting | number | The notice's {number}. |
| `poop_care.toast.revision` | setting | number | Goes up each time a new notice is shown. |
| `carer.state(): table?` | query | table | The score, the level and the bag, or nil while the poop cleanup is off: kit, prompt, prompt_x, prompt_y, hint, hint_x, hint_y, hint_angle, bag, capacity, score, level, level_key, level_from, next, progress, title, popup, popup_revision, streak and streak_next (-1 past the last streak prize). |
| `carer.next_reward(): table?` | query | table | The next level's prize, or nil at the top level: level_key, from, items (name_key and count each), gifts, bits, happiness, bag_size and title. |
| `carer.notice(): table?` | query | table | The notice shown now, or nil: key, name_key, thing_key and number. |
| `carer.achievements(): table` | query | table | The achievements in order: id, name_key, description_key, held, partner, progress and goal (nil for one without a counter), and reward (items, gifts, bits and happiness; nil without one). |
| `carer.legacy(): table` | query | table | The achievements earlier partners kept: species_key, life, id and name_key. |
| `carer.changed` | event | table | The score, the bag or the achievements changed. Comes from `poop_care.revision`. |
| `carer.notice` | event | table | A new notice is shown. Comes from `poop_care.toast.revision`. |

### `weather`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `weather.battle(): table` | query | table | The field's weather in the battle under way: kind (empty without weather), up and down (the name keys of the specialties it favours and hinders). |

### `main_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `title_landing` | command | yes/no | Whether the menu shows its landing (the press-start view); sent each time it is entered or left. |
| `play` | command | — | Starts a new game: the slots or the game modes come next. |
| `continue` | command | — | Loads the last save. |
| `new_game_plus` | command | — | Starts a New Game+ keeping the newest cleared save's record: the slots come next. |
| `erase` | command | — | Opens the save slots to erase one. |
| `versus` | command | — | Opens online versus (from the main menu). |
| `title_options` | command | — | Opens the options over the title. |
| `title_skin_picker` | command | — | Asks for the skin picker over the title once the language box closes. |
| `save.revision` | setting | number | Goes up each time the title's settings change. |
| `save.can_continue` | setting | yes/no | Whether there is a save to continue. |
| `save.cleared` | setting | yes/no | Whether a save has finished the story, so a new game plus can start. |
| `title.boot` | setting | yes/no | Whether the title starts at its first screen, which waits for a button. |
| `title.skin_first` | setting | yes/no | Whether it asks for an interface before that screen. |
| `title.after_skin_picker` | setting | yes/no | Whether that question was just answered, so the first screen shows at once. |
| `title.language_first` | setting | yes/no | Whether it asks for the language before that screen. |
| `title.after_ending` | setting | yes/no | Whether the title comes right after the story's ending. |
| `title.hour` | setting | number | The hour of the player's computer as the title shows, 0 to 23. |
| `title.resume_coop` | setting | yes/no | Whether the title opens to go back to the co-op lobby. |

### `save_slots`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `fresh` | argument | yes/no | The main menu opened the slots (a new game, continue or erase), so they start over. |
| `choose_slot` | command | text | The save entry the player chose, to start, load or erase there. |
| `play_without_saving` | command | yes/no | Starts the new game without a save slot. |
| `slots_back` | command | yes/no | Leaves the slots for the main menu. |
| `save.last_result` | setting | text | How the last save in the game ended: saved, not_saved or failed; empty while there is none. |
| `save.slots.revision` | setting | number | Goes up each time the list changes. |
| `save.slots.mode` | setting | text | What the slots are listed for: new, erase or continue. |
| `save.slots` | setting | number | How many slots the list has. |
| `save.slots.manual` | setting | number | How many of the slots are the player's. |
| `save.slots.autosave` | setting | number | How many of the slots are recovery points or old autosaves. |
| `save.slots.newest` | setting | number | The slot saved last, from 0; -1 for none. |
| `save.slot.<n>.kind` | setting | text | Whether it is a slot of the player's or an autosave. |
| `save.slot.<n>.number` | setting | number | The slot's number among its kind. |
| `save.slot.<n>.state` | setting | text | What it holds: empty, damaged, newer (from a newer version), saved or pack (its packs are missing). |
| `save.slot.<n>.pack` | setting | text | The id of the missing pack; empty for none. |
| `save.slot.<n>.nickname` | setting | text | The partner's own name. |
| `save.slot.<n>.species` | setting | text | The id of the partner's species. |
| `save.slot.<n>.species_key` | setting | text | The text key of that species. |
| `save.slot.<n>.map` | setting | text | The id of the map it was saved on. |
| `save.slot.<n>.map_key` | setting | text | The text key of that map. |
| `save.slot.<n>.mode` | setting | text | The id of its game mode. |
| `save.slot.<n>.mode_key` | setting | text | The text key of that mode. |
| `save.slot.<n>.randomizer` | setting | text | The code of its randomized run; empty for none. |
| `save.slot.<n>.play_seconds` | setting | number | How long it was played. |
| `save.slot.<n>.updated` | setting | text | The day it was saved, as YYYY-MM-DD. |

### `new_game_mode`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `new_game_mode` | command | text | The id of the game mode the player chose. |
| `new_game_mode_back` | command | yes/no | Leaves the mode list. |
| `new_game_mode.revision` | setting | number | Goes up each time the list changes. |
| `new_game_mode.count` | setting | number | How many modes there are to choose. |
| `new_game_mode.<n>.id` | setting | text | The mode's id, sent with new_game_mode. |
| `new_game_mode.<n>.name` | setting | text | The text key of its name. |
| `new_game_mode.<n>.description` | setting | text | The text key of its description. |

### `new_game_rules`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `new_game_rules` | command | table | Starts with the ruleset the page built. |
| `new_game_rules_back` | command | yes/no | Leaves the ruleset page. |
| `new_game_rules.revision` | setting | number | Goes up each time what is below changes. |
| `new_game_rules.mega` | setting | yes/no | Whether the page offers the sixth stage. |
| `new_game_rules.all` | setting | yes/no | Whether the page offers every species as a partner. |

### `new_game_randomizer`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `new_game_randomizer` | command | text | A step on the page: toggle:&lt;rule&gt;, learn, paste, reseed and the rest of its buttons. |
| `new_game_randomizer.revision` | setting | number | Goes up each time what is below changes. |
| `new_game_randomizer.active` | setting | yes/no | Whether anything of the run is randomized. |
| `new_game_randomizer.evolutions` | setting | yes/no | Whether the evolutions are. |
| `new_game_randomizer.learn` | setting | text | The chance to learn a move after a battle: original, 25, 50, 75 or 100. |
| `new_game_randomizer.starter` | setting | yes/no | Whether the first partner is random. |
| `new_game_randomizer.enemies` | setting | yes/no | Whether the enemies are. |
| `new_game_randomizer.items` | setting | yes/no | Whether the items on the ground are. |
| `new_game_randomizer.drops` | setting | yes/no | Whether the enemies' drops are. |
| `new_game_randomizer.seed` | setting | text | The run's seed. |
| `new_game_randomizer.code` | setting | text | The code that gives the same run to someone else. |
| `new_game_randomizer.editing` | setting | yes/no | Whether the seed takes the letters the player types. |
| `new_game_randomizer.draft` | setting | text | The seed as typed so far. |
| `new_game_randomizer.invalid` | setting | yes/no | Whether what was pasted is not a seed or a code. |

### `sleep_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `sleep_only` | command | — | Sleeps without saving. |
| `sleep_and_save` | command | — | Saves, then sleeps. |
| `sleep_wake` | command | — | Wakes the partner while the box waits for the night to pass. |
| `sleep_menu.waiting` | setting | yes/no | Whether the player waits for the co-op game's morning instead of choosing. |
| `sleep_menu.wait_seconds` | setting | number | How long until that morning; -1 when it is not known. |

### `gym_stats`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `gym.revision` | setting | number | Goes up each time what is below changes. |
| `gym.box.state` | setting | number | What shows: 0 nothing, 1 the outline growing or shrinking, 2 the box. |
| `gym.box.x` | setting | number | The outline's left side. |
| `gym.box.y` | setting | number | The outline's top side. |
| `gym.box.w` | setting | number | The outline's width. |
| `gym.box.h` | setting | number | The outline's height. |
| `gym.stat.<n>.label` | setting | text | The text key of a stat's name. |
| `gym.stat.<n>.value` | setting | number | The stat as it counts up. |
| `gym.stat.<n>.gain` | setting | number | What is left to count into it. |
| `gym.stat.<n>.changed` | setting | number | Whether the session changed it: 1 yes, 0 no. |
| `gym.stat.<n>.max` | setting | number | The value of a full bar. |
| `gym.notice.count` | setting | number | How many lines the box under it has. |
| `gym.notice.move` | setting | number | Whether that box says a move was learned: 1 yes, 0 no. |
| `gym.notice.<n>.text` | setting | text | The text key of a line. |
| `gym.notice.<n>.row` | setting | number | How far down the box it is. |
| `gym.notice.<n>.order` | setting | number | Whether it is an order's words: 1 yes, 0 no. |
| `gym.session.revision` | setting | number | Goes up each time a training session ends. |
| `gym.session.count` | setting | number | How many sessions ended since the game started. |
| `gym.session.course` | setting | text | The id of the course. |
| `gym.session.frames` | setting | number | How long the session took. |
| `gym.session.max_offset` | setting | number | How far the partner got from its spot. |
| `gym.session.path` | setting | number | How far the partner walked. |
| `gym.session.gain.<id>` | setting | number | What the session gave to a stat. |

### `gym_slots`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `gym.slots.revision` | setting | number | Goes up each time what is below changes. |
| `gym.slots.box.state` | setting | number | What shows: 0 nothing, 1 the outline growing or shrinking, 2 the machine. |
| `gym.slots.box.x` | setting | number | The outline's left side. |
| `gym.slots.box.y` | setting | number | The outline's top side. |
| `gym.slots.box.w` | setting | number | The outline's width. |
| `gym.slots.box.h` | setting | number | The outline's height. |
| `gym.slots.<n>.row0` | setting | number | The symbol a reel shows two cells above the line, from 1 to 7. |
| `gym.slots.<n>.row1` | setting | number | The symbol above the line. |
| `gym.slots.<n>.row2` | setting | number | The symbol on the line. |
| `gym.slots.<n>.row3` | setting | number | The symbol below the line. |
| `gym.slots.<n>.offset` | setting | number | How far down the reel is drawn. |
| `gym.slots.payout` | setting | number | What the reels multiply the gains by, in tenths; -1 until they stop. |

### `save_machine`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `save_machine_choose` | command | number | The row the player confirmed: a save slot, or an answer of the question. |
| `save_machine_cancel` | command | yes/no | Leaves the save machine. |
| `save_machine.revision` | setting | number | Goes up each time what is below changes. |
| `save_machine.view` | setting | text | The view the machine is on: closed, register, slots, confirm_register, no_slot, in_training, devolve, rite, intro, save_question or save_dialog. |
| `save_machine.chosen_slot` | setting | number | The registration slot chosen last, from 0. |
| `save_machine.slots` | setting | number | How many registration slots there are. |
| `save_machine.name` | setting | text | The partner's own name. |
| `save_machine.species` | setting | text | The text key of the partner's species. |
| `save_machine.hp` | setting | number | Its HP as it would be registered. |
| `save_machine.mp` | setting | number | Its MP. |
| `save_machine.offense` | setting | number | Its offense. |
| `save_machine.defense` | setting | number | Its defense. |
| `save_machine.technique.<n>.name` | setting | text | The text key of one of its equipped moves; empty for none. |
| `save_machine.devolve_species` | setting | text | The text key of the form the devolve view goes back to; empty for none. |
| `save_machine.slot.<n>.taken` | setting | yes/no | Whether a registration slot is taken. |
| `save_machine.slot.<n>.name` | setting | text | The name of the partner registered in it. |
| `save_machine.slot.<n>.species` | setting | text | The text key of that partner's species. |
| `save_machine.dialog_text` | setting | text | The text key of the line of the save_dialog and intro views. |
| `save_machine.dialog_file` | setting | text | The name of the save the line speaks of. |
| `save_machine.dialog_question` | setting | yes/no | Whether the line is a yes-or-no question. |
| `save_machine.dialog_start_on_yes` | setting | yes/no | Whether the cursor starts on yes. |

### `egg_box`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `egg_box_move` | command | number | The egg the cursor moved to (from 0). |
| `egg_box_choose` | command | number | The egg the player chose (from 0). |
| `egg_box_closed` | command | number | The box finished closing on the chosen egg (from 0). |
| `egg_box_eggs` | setting | number | How many eggs the box has, at most 8. |
| `egg_box_egg_1_shell` | setting | number | The base egg the first egg looks like, from 0 to 3. |
| `egg_box_egg_1_icon` | setting | text | The first egg's own icon; empty for none. |
| `egg_box_egg_2_shell` | setting | number | The base egg the second egg looks like, from 0 to 3. |
| `egg_box_egg_2_icon` | setting | text | The second egg's own icon; empty for none. |
| `egg_box_egg_3_shell` | setting | number | The base egg the third egg looks like, from 0 to 3. |
| `egg_box_egg_3_icon` | setting | text | The third egg's own icon; empty for none. |
| `egg_box_egg_4_shell` | setting | number | The base egg the fourth egg looks like, from 0 to 3. |
| `egg_box_egg_4_icon` | setting | text | The fourth egg's own icon; empty for none. |
| `egg_box_egg_5_shell` | setting | number | The base egg the fifth egg looks like, from 0 to 3. |
| `egg_box_egg_5_icon` | setting | text | The fifth egg's own icon; empty for none. |
| `egg_box_egg_6_shell` | setting | number | The base egg the sixth egg looks like, from 0 to 3. |
| `egg_box_egg_6_icon` | setting | text | The sixth egg's own icon; empty for none. |
| `egg_box_egg_7_shell` | setting | number | The base egg the seventh egg looks like, from 0 to 3. |
| `egg_box_egg_7_icon` | setting | text | The seventh egg's own icon; empty for none. |
| `egg_box_egg_8_shell` | setting | number | The base egg the eighth egg looks like, from 0 to 3. |
| `egg_box_egg_8_icon` | setting | text | The eighth egg's own icon; empty for none. |

### `collections`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `page` | argument | text | The page it opens on: medals or cups. |
| `collections.medals.count` | setting | number | How many medals data/medals lists, the packs' ones included. |
| `collections.medals.held` | setting | text | Which medals the player holds, in the table's order: 1 held, 0 not ("1,0,0"). |
| `collections.cups.count` | setting | number | How many cups the list shows with the current filter. |
| `collections.cups.filter` | setting | text | The cup list's filter: all, today, not_won, added or curling. |
| `collections.medal` | report | number | The base medal the game turns in 3D in the medal card, from 0 to 14; -1 none. |
| `collections.cup_filter` | report | text | The filter the screen asks for; the game lists the cups again for it. |
| `counter` | argument | yes/no | Opened from the arena counter: the cups page enters a pack's cup held today on confirm. |
| `collections.notice` | setting | text | The text key of the receptionist's line when the counter turns a cup down; empty for none. |
| `collections.notice_count` | setting | number | How many times the counter turned a cup down: a new line shows when it grows. |
| `collections_enter_cup` | command | text | From the arena counter: enters the cup with this id, or leaves the receptionist's line saying why not. |
| `collections.medal.<n>.name` | setting | text | The medal's name, a text key or plain text. |
| `collections.medal.<n>.line.<n>` | setting | text | One of the three lines of its description, a text key or plain text. |
| `collections.medal.<n>.picture` | setting | text | Its picture; empty for a base medal, which the game turns in 3D. |
| `collections.medal.<n>.added` | setting | yes/no | Whether a pack adds it. |
| `collections.medal.<n>.index` | setting | number | The base medal's number, from 0; -1 for an added one. |
| `collections.medal.<n>.hidden` | setting | yes/no | Whether it stays secret until it is held. |
| `collections.medal.<n>.hint` | setting | text | The hint a secret medal shows, a text key or plain text; empty for none. |
| `collections.medal.<n>.progress` | setting | text | How far its conditions are, as kind=done/goal joined by commas. |
| `collections.medal.<n>.tiers` | setting | text | How far its tiers are, as id=done/goal joined by commas; empty for none. |
| `collections.medal.<n>.tint` | setting | text | The tint of the highest tier reached; empty for none. |
| `collections.cup.<n>.id` | setting | text | The cup's id, sent with collections_enter_cup. |
| `collections.cup.<n>.name` | setting | text | Its name, a text key or plain text. |
| `collections.cup.<n>.grade` | setting | text | Its grade. |
| `collections.cup.<n>.banner` | setting | text | Its banner image; empty for none. |
| `collections.cup.<n>.added` | setting | yes/no | Whether a pack adds it. |
| `collections.cup.<n>.won` | setting | yes/no | Whether the player won it. |
| `collections.cup.<n>.today` | setting | yes/no | Whether it is held today. |
| `collections.cup.<n>.tomorrow` | setting | yes/no | Whether it is held tomorrow. |
| `collections.cup.<n>.admits` | setting | yes/no | Whether the partner may enter it now. |
| `collections.cup.<n>.entry` | setting | yes/no | Whether it says who may enter. |
| `collections.cup.<n>.stages` | setting | text | The stages it admits, joined by commas; empty for all. |
| `collections.cup.<n>.attributes` | setting | text | The attributes it admits, joined by commas; empty for all. |
| `collections.cup.<n>.specialties` | setting | text | The specialties it admits, joined by commas; empty for all. |
| `collections.cup.<n>.species` | setting | number | How many species it names as admitted; 0 for no limit. |
| `collections.cup.<n>.curling` | setting | yes/no | Whether it is played as curling. |
| `collections.cup.<n>.mode` | setting | text | The curling match it plays: singles, doubles, free_for_all or empty. |
| `collections.cup.<n>.teams` | setting | number | How many teams its curling has; 0 for none. |

### `destination_choice`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `choose_destination` | command | number or text | The place the player chose to go to. |
| `stay_here` | command | yes/no | Closes the list and stays. |
| `exploration_places` | setting | number | How many places there are to choose. |
| `exploration_story` | setting | number | The place the story takes now, from 0; -1 for none. |
| `exploration_place_name.<n>` | setting | text | The text key of a place's name. |
| `exploration_place_map.<n>` | setting | text | The id of its map. |

### `fishing_bait`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `choose_bait` | command | number or text | The bait the player chose. |
| `no_bait` | command | yes/no | Fishes without bait. |
| `fishing_baits` | setting | number | How many baits the list has. |
| `fishing_bait_name.<n>` | setting | text | The text key of a bait's name. |
| `fishing_bait_count.<n>` | setting | number | How many of it the bag holds. |

### `fishing_hud`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `fishing_hud.tension` | setting | number | How tight the line is, from 0 (slack) to 1 (about to break). |

### `world_map`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `world_map_go_to` | command | number | The id of the place the player goes to. |
| `world_map_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel (a step back, closing the map at the last one) or menu (closes it); the game moves the screen. |
| `world_map.revision` | setting | number | Goes up each time what is below changes. |
| `world_map.opened` | setting | number | How many times the map was opened. |
| `world_map.image` | setting | text | The painted map. |
| `world_map.aspect` | setting | number | The image's width over its height. |
| `world_map.here_key` | setting | text | The text key of the place the player is in. |
| `world_map.area_key` | setting | text | The text key of the area it belongs to; empty for none. |
| `world_map.marker` | setting | yes/no | Whether the player's marker shows. |
| `world_map.marker_x` | setting | number | Where the marker is, across the map. |
| `world_map.marker_y` | setting | number | Where the marker is, down the map. |
| `world_map.regions` | setting | number | How many areas the map has. |
| `world_map.region.<n>.name` | setting | text | The text key of an area's name. |
| `world_map.region.<n>.x` | setting | number | Where its name goes, across the map. |
| `world_map.region.<n>.y` | setting | number | Where its name goes, down the map. |
| `world_map.region.<n>.known` | setting | yes/no | Whether the player has been there. |
| `world_map.region.<n>.here` | setting | yes/no | Whether the player is there. |
| `world_map.region.<n>.exit` | setting | yes/no | Whether an exit of the player's place leads there. |
| `world_map.exits` | setting | number | How many exits the player's place has. |
| `world_map.exit.<n>.name` | setting | text | The text key of the place an exit leads to. |
| `world_map.exit.<n>.area` | setting | text | The text key of that place's area; empty when it is this one or has the same name. |
| `world_map.players` | setting | number | How many players of the co-op game the map shows. |
| `world_map.player.<n>.id` | setting | number | The player's id, sent with world_map_go_to. |
| `world_map.player.<n>.name` | setting | text | The player's own name; empty when named by a text key. |
| `world_map.player.<n>.name_key` | setting | text | The text key that names a player without a name of their own. |
| `world_map.player.<n>.number` | setting | number | The number that fills {number} in that text key. |
| `world_map.player.<n>.x` | setting | number | Where the player is, across the map. |
| `world_map.player.<n>.y` | setting | number | Where the player is, down the map. |
| `world_map.player.<n>.fighting` | setting | yes/no | Whether the player is in a battle. |
| `world_map.player.<n>.go` | setting | yes/no | Whether this player may go to that one now. |
| `world_map_tool` | command | text | A tool of the map: zoom_in, zoom_out, home, filters, search, legend, goal, friend, enter, close_card or clear_goal. |
| `world_map_level` | command | number | Goes to a level of the map: 0 the world, 1 the island, 2 a zone. |
| `world_map_filter` | command | number | Switches a row of the filters on or off. |
| `world_map_way` | command | number | Shows the way to an exit of the card's place, by its row. |
| `world_map_result` | command | number | Goes to a place the search found, by its row. |
| `world_map_write` | command | text | Writes a letter in the search; an empty text takes the last one back. |
| `world_map_player` | command | number | Goes to where a player of the co-op game is on the map, by their row. |
| `world_map.level` | setting | text | What the map shows: the lands, the zones of one or the places of a zone. |
| `world_map.world` | setting | yes/no | Whether there is more than one land to see. |
| `world_map.land_key` | setting | text | The text key of the land the player is on. |
| `world_map.zone_key` | setting | text | The text key of the zone in view; empty when the player has not been there. |
| `world_map.view_revision` | setting | number | Goes up each time the names or the marks over the map change; world_map.pan_x and pan_y move them all. |
| `world_map.top` | setting | number | How far down the document the map starts; under zero with the menus in a panel of their own. |
| `world_map.pan_x` | setting | number | Where the corner of the chart is, across the screen: the names and marks go from there. |
| `world_map.pan_y` | setting | number | Where the corner of the chart is, down the screen. |
| `world_map.labels` | setting | number | How many names the map shows. |
| `world_map.label.<n>.name` | setting | text | The text key of a name. |
| `world_map.label.<n>.zone` | setting | yes/no | Whether it names a zone. |
| `world_map.label.<n>.x` | setting | number | Where its middle is, across from the chart's corner. |
| `world_map.label.<n>.y` | setting | number | Where its middle is, down from the chart's corner. |
| `world_map.label.<n>.size` | setting | number | How tall its letters are. |
| `world_map.label.<n>.dim` | setting | yes/no | Whether what the player looks for leaves it out. |
| `world_map.badges` | setting | number | How many services the map marks over its points. |
| `world_map.badge.<n>.service` | setting | text | The service a badge stands for. |
| `world_map.badge.<n>.x` | setting | number | Where its middle is, across from the chart's corner. |
| `world_map.badge.<n>.y` | setting | number | Where its middle is, down from the chart's corner. |
| `world_map.badge.<n>.found` | setting | yes/no | Whether it is one the player looks for. |
| `world_map.partner` | setting | text | The species of the player's partner, whose portrait marks where the player is; empty for none. |
| `world_map.me_key` | setting | text | The text key of where the player is, as the level names it. |
| `world_map.me_full` | setting | yes/no | Whether the player's plate says it whole; it shrinks to the name after a while. |
| `world_map.me_plate` | setting | yes/no | Whether the player's plate shows: not while the pointed point's takes its place or no side of the mark is free. |
| `world_map.me_plate_x` | setting | number | Where the player's plate goes, across from the chart's corner: its top left corner, on the free side of the mark. |
| `world_map.me_plate_y` | setting | number | Where the player's plate goes, down from the chart's corner: its top left corner, on the free side of the mark. |
| `world_map.me_x` | setting | number | Where the player is, across from the chart's corner. |
| `world_map.me_y` | setting | number | Where the player is, down from the chart's corner. |
| `world_map.goal` | setting | yes/no | Whether the player has set a goal. |
| `world_map.goal_x` | setting | number | Where the goal is, across from the chart's corner. |
| `world_map.goal_y` | setting | number | Where the goal is, down from the chart's corner. |
| `world_map.plate` | setting | yes/no | Whether a plate tells of the pointed point: not when its card is open or there is no room. |
| `world_map.plate_x` | setting | number | Where it goes, across from the chart's corner: its top left corner, clear of the panels. |
| `world_map.plate_y` | setting | number | Where it goes, down from the chart's corner: its top left corner, clear of the panels. |
| `world_map.plate_key` | setting | text | The text key of the pointed point's name; empty when it is not known. |
| `world_map.plate_note` | setting | text | What is told under the name. |
| `world_map.plate_done` | setting | number | How many of its places, or of its zones, the player has been to. |
| `world_map.plate_total` | setting | number | How many it has. |
| `world_map.plate_services` | setting | text | The services the player knows there, with commas between. |
| `world_map.plate_of` | setting | text | The text key of the place it lies under or inside, or of its zone; empty for none. |
| `world_map.card` | setting | text | What the open card tells of. |
| `world_map.card_key` | setting | text | The text key of the card's name; empty when it is not known. |
| `world_map.card_note` | setting | text | What is told under the name. |
| `world_map.card_done` | setting | number | How many of its places, or of its zones, the player has been to. |
| `world_map.card_total` | setting | number | How many it has. |
| `world_map.card_services` | setting | text | The services the player knows there, with commas between. |
| `world_map.card_of` | setting | text | The text key of the place it lies under or inside, or of its zone; empty for none. |
| `world_map.card_about` | setting | text | The text key of the card's description; empty for none. |
| `world_map.card_maps` | setting | number | How many maps the card's place has. |
| `world_map.card_goal` | setting | text | What the card's goal button does. |
| `world_map.card_enter` | setting | yes/no | Whether the card has a button to go in. |
| `world_map.card_player` | setting | number | The row of the player of the co-op game who is there; -1 for none. |
| `world_map.card_bird` | setting | yes/no | Whether the bird flies to the card's place. |
| `world_map.ways` | setting | number | How many exits the card's place has. |
| `world_map.way.<n>.name` | setting | text | The text key of where an exit leads; empty when it is not known. |
| `world_map.way.<n>.kind` | setting | text | How the exit goes. |
| `world_map.way.<n>.side` | setting | text | The side it leaves by. |
| `world_map.route` | setting | yes/no | Whether there is a way to the goal. |
| `world_map.route_key` | setting | text | The text key of the goal's name; empty when it is not known. |
| `world_map.route_steps` | setting | number | How many screens away the goal is. |
| `world_map.route_kinds` | setting | text | The ways the route takes other than on foot, with commas between. |
| `world_map.filters_open` | setting | yes/no | Whether the filters are open. |
| `world_map.filters` | setting | number | How many filters there are. |
| `world_map.filter.<n>.id` | setting | text | What a filter looks for. |
| `world_map.filter.<n>.count` | setting | number | How many of the places the player knows have it. |
| `world_map.filter.<n>.on` | setting | yes/no | Whether it is on. |
| `world_map.filter.<n>.focus` | setting | yes/no | Whether the keys are on it. |
| `world_map.search_open` | setting | yes/no | Whether the search is open. |
| `world_map.search_text` | setting | text | What the player wrote in the search. |
| `world_map.results` | setting | number | How many places the search found. |
| `world_map.result.<n>.name` | setting | text | The text key of a place it found. |
| `world_map.result.<n>.zone` | setting | text | The text key of its zone; empty when it is a zone. |
| `world_map.result.<n>.focus` | setting | yes/no | Whether the keys are on it. |
| `world_map.letters` | setting | number | How many letters are shown to write with the pad: those that may come next. |
| `world_map.letter.<n>.text` | setting | text | One of the letters; it may be a space. |
| `world_map.letter.<n>.focus` | setting | yes/no | Whether the pad is on it. |
| `world_map.legend_open` | setting | yes/no | Whether the legend is open. |
| `world_map.below` | setting | yes/no | Whether some place lies below another one, for the legend. |
| `world_map.notice` | setting | text | The text key of a line to show for a moment. |
| `world_map.notices` | setting | number | How many of those there have been. |
| `world_map.names` | setting | number | How many names the document measures (world_map.names). |
| `world_map.name.<n>.id` | setting | text | The id of a zone, a place or a service. |
| `world_map.name.<n>.key` | setting | text | The text key of its name. |
| `world_map.player.<n>.partner` | setting | text | The species of the player's partner; empty when it is not known. |
| `world_map.player.<n>.shown` | setting | yes/no | Whether the map shows where the player is at this level. |
| `world_map.player.<n>.picked` | setting | yes/no | Whether confirm goes to that player. |
| `world_map.player.<n>.left` | setting | number | Where the player is, across from the chart's corner. |
| `world_map.player.<n>.top` | setting | number | Where the player is, down from the chart's corner. |
| `world_map.names` | report | text | The names the game asks for, a line each: its id, how wide it is in letters' sizes and its text, with tabs between. |
| `world_map.look` | report | text | The skin's colours for what the game draws of the map: accent, ring, road, road_edge and sea as rrggbbaa, then saturation, contrast and the size of the names, with spaces between. |
| `world_map.panels` | report | text | The ids of the panels over the map, with spaces between: the pointer is theirs over them. |
| `world_map.fingers` | report | text | `own` when the document has every button a finger needs, the close one too: the touch controls hide over it. |

### `shop_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `shop_next` | command | yes/no | Goes on with the shopkeeper's talk. |
| `shop_choice` | command | number | The answer the player chose on the shopkeeper's question (from 0). |
| `shop_cursor` | command | number | The row of the list the cursor is on; -1 on none. |
| `shop_pick` | command | number | The row of the list the player picked. |
| `shop_amount` | command | number | Changes the amount by this many (-1 or 1). |
| `shop_amount_max` | command | yes/no | Sets the largest amount. |
| `shop_confirm` | command | yes/no | Buys or sells the amount. |
| `shop_back` | command | yes/no | Goes back a step: the amount to the list, the list to the talk. |
| `shop.revision` | setting | number | Goes up each time what is below changes. |
| `shop.phase` | setting | text | The step the shop is on: closed, talk, choice, list, amount or description. |
| `shop.mode` | setting | text | What the list does: buy or sell. |
| `shop.line_key` | setting | text | The text key of the shopkeeper's line. |
| `shop.choice_count` | setting | number | How many answers the shopkeeper's question has: 3, or 2 in a shop that only buys. |
| `shop.bits_key` | setting | text | The text key of the currency's name. |
| `shop.money` | setting | number | The money the player has. |
| `shop.bits_shown` | setting | yes/no | Whether the money box shows. |
| `shop.saved` | setting | number | The money the partner's discount saved. |
| `shop.described` | setting | number | The row whose description box is up; -1 for none. |
| `shop.rows` | setting | number | How many rows the list has. |
| `shop.row.<n>.name` | setting | text | The text key of a row's item. |
| `shop.row.<n>.price` | setting | number | What one costs, or what the shop gives for it. |
| `shop.row.<n>.count` | setting | number | How many of it the bag holds in the sell list; 0 in the buy list. |
| `shop.row.<n>.owned` | setting | number | How many of it the bag holds. |
| `shop.row.<n>.enabled` | setting | yes/no | Whether it can be bought or sold now. |
| `shop.row.<n>.favorite` | setting | yes/no | Whether it is the partner's favourite food. |
| `shop.row.<n>.description` | setting | text | The text key of its description. |
| `shop.row.<n>.description_species` | setting | text | The text key of the name that fills {species} in its description; empty for none. |
| `shop.amount.name` | setting | text | The text key of the item in the amount box. |
| `shop.amount.price` | setting | number | What one of it costs or gives. |
| `shop.amount.value` | setting | number | The amount chosen. |
| `shop.amount.max` | setting | number | The largest amount. |
| `shop.amount.step` | setting | number | How much a big step changes the amount. |
| `shop.amount.total` | setting | number | What the amount costs or gives. |
| `shop.amount.owned` | setting | number | How many of it the bag holds. |
| `shop.amount.money_after` | setting | number | The money left after the trade. |

### `shop_haggle`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `shop_haggle_offer` | command | number | The price level the player offers. |
| `shop_haggle_talk` | command | — | Talks the customer round. |
| `shop_haggle_dismiss` | command | — | Sends the customer away. |
| `shop_haggle.revision` | setting | number | Goes up each time what is below changes. |
| `shop_haggle.shown` | setting | yes/no | Whether a customer is at the counter; the customer's values below come only then. |
| `shop_haggle.tally` | setting | number | The profit made so far. |
| `shop_haggle.goal` | setting | number | The profit of a perfect line. |
| `shop_haggle.better_pay` | setting | number | The profit from which the job pays better. |
| `shop_haggle.joins` | setting | number | The profit from which the shopkeeper joins the city. |
| `shop_haggle.bonus` | setting | number | The profit from which the job gives its bonus item. |
| `shop_haggle.customer` | setting | number | The customer at the counter, from 0. |
| `shop_haggle.customers` | setting | number | How many customers the job has. |
| `shop_haggle.species` | setting | text | The text key of the customer's species. |
| `shop_haggle.species_icon` | setting | text | The image that holds the customer's sprite. |
| `shop_haggle.species_icon_rect` | setting | text | The sprite's part of that image. |
| `shop_haggle.character` | setting | text | The text key of the customer's character. |
| `shop_haggle.character_name` | setting | text | The character's id, for the skins' classes. |
| `shop_haggle.mood` | setting | text | The text key of the customer's mood. |
| `shop_haggle.mood_name` | setting | text | The mood's id, for the skins' classes. |
| `shop_haggle.patience` | setting | number | The offers the customer still takes. |
| `shop_haggle.patience_max` | setting | number | The patience the customer came with. |
| `shop_haggle.talked` | setting | yes/no | Whether the player already chatted with the customer. |
| `shop_haggle.can_talk` | setting | yes/no | Whether the player can chat with the customer now. |
| `shop_haggle.item` | setting | text | The text key of the item the customer wants. |
| `shop_haggle.item_icon` | setting | text | The item's icon image. |
| `shop_haggle.item_icon_rect` | setting | text | The icon's part of that image. |
| `shop_haggle.regular_level` | setting | number | The row of the regular price. |
| `shop_haggle.regular_price` | setting | number | The item's regular price. |
| `shop_haggle.face` | setting | number | The face the last offer got; -1 before the first. |
| `shop_haggle.reaction` | setting | text | The id of the reaction the last offer got; empty before the first. |
| `shop_haggle.rows` | setting | number | How many prices the item has. |
| `shop_haggle.row.<n>.price` | setting | number | A price, from the dearest. |
| `shop_haggle.row.<n>.profit` | setting | number | What selling at it adds to the profit. |
| `shop_haggle.row.<n>.chance` | setting | number | How likely the customer is to take it. |
| `shop_haggle.row.<n>.reaction` | setting | text | The id of the likely reaction. |
| `shop_haggle.row.<n>.face` | setting | number | The likely reaction's face. |
| `shop_haggle.row.<n>.offered` | setting | yes/no | Whether it was already offered and refused. |
| `shop_haggle.offers` | setting | number | How many offers this customer got. |
| `shop_haggle.offer.<n>.price` | setting | number | The price of an offer. |
| `shop_haggle.offer.<n>.reaction` | setting | text | The id of the reaction it got. |
| `shop_haggle.offer.<n>.face` | setting | number | That reaction's face. |

### `shop_job_rules`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `shop_job_rules_close` | command | — | Closes the rules panel. |
| `shop_job_rules.revision` | setting | number | Goes up each time what is below changes. |
| `shop_job_rules.improved` | setting | yes/no | Whether the job is the improved one, with haggling. |
| `shop_job_rules.customers` | setting | number | How many customers the job has. |
| `shop_job_rules.talk_needs` | setting | number | The patience the customer must have left to chat. |
| `shop_job_rules.better_pay` | setting | number | The profit from which the job pays better. |
| `shop_job_rules.joins` | setting | number | The profit from which the shopkeeper joins the city. |
| `shop_job_rules.bonus` | setting | number | The profit from which the job gives its bonus item; 0 for no bonus. |
| `shop_job_rules.bonus_item` | setting | text | The text key of the bonus item; empty for none. |
| `shop_job_rules.bonus_icon` | setting | text | The bonus item's icon image. |
| `shop_job_rules.bonus_icon_rect` | setting | text | The icon's part of that image. |

### `care_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `care_menu` | option | yes/no | The care menu. |

### `card_shop`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `card_shop_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `card_shop.revision` | setting | number | Goes up each time what is below changes. |
| `card_shop.phase` | setting | text | The step the card shop is on: closed, talk, list, confirm, amount, packs (how many packs) or summary (the cards they gave). |
| `card_shop.mode` | setting | text | What the shop does: buy, sell or packs (several packs at once). |
| `card_shop.speaker` | setting | text | The text key of the shopkeeper's name. |
| `card_shop.line_key` | setting | text | The text key of what the shopkeeper says. |
| `card_shop.confirm_key` | setting | text | The text key of the yes-or-no: the question, then the two answers on one line. |
| `card_shop.choice` | setting | number | The answer the cursor is on: 0 yes, 1 no. |
| `card_shop.total` | setting | number | How many rows the list has. |
| `card_shop.top` | setting | number | The first row shown. |
| `card_shop.cursor` | setting | number | The row of those shown the cursor is on. |
| `card_shop.row.<n>.name` | setting | text | The card's name in a shown row, already in the language; empty past the end. |
| `card_shop.row.<n>.price` | setting | number | What it costs or gives. |
| `card_shop.row.<n>.count` | setting | number | How many the player has. |
| `card_shop.row.<n>.rarity` | setting | number | The card's rarity; -1 for an empty row. |
| `card_shop.row.<n>.ink` | setting | text | How the row is written: new, stuck (it cannot be picked) or empty. |
| `card_shop.amount.name` | setting | text | The card in the amount box, already in the language. |
| `card_shop.amount.rarity` | setting | number | Its rarity. |
| `card_shop.amount.price` | setting | number | What one gives. |
| `card_shop.amount.value` | setting | number | The amount chosen. |
| `card_shop.amount.total` | setting | number | What the amount gives. |
| `card_shop.packs.value` | setting | number | How many packs are chosen. |
| `card_shop.packs.most` | setting | number | The most packs the player can buy. |
| `card_shop.packs.price` | setting | number | What a pack costs. |
| `card_shop.packs.total` | setting | number | What the packs cost. |
| `card_shop.packs.opened` | setting | number | How many packs were opened. |
| `card_shop.packs.cards` | setting | number | How many cards they gave. |
| `card_shop.packs.new` | setting | number | How many of those cards are new. |

### `merit_shop`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `merit_shop_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `merit_shop.revision` | setting | number | Goes up each time what is below changes. |
| `merit_shop.phase` | setting | text | The step the exchange is on: closed, greeting, choice, card_list, card_worth, card_choice, item_list, item_choice, card_amount or item_amount. |
| `merit_shop.list` | setting | text | What the list shows: cards, items or empty for no list. |
| `merit_shop.speaker` | setting | text | The text key of the shopkeeper's name; empty while the player chooses. |
| `merit_shop.player` | setting | text | The player's name while the player chooses; empty otherwise. |
| `merit_shop.line_key` | setting | text | The text key of what is said. |
| `merit_shop.shopvar` | setting | number | What the picked card is worth, for the line's {shopvar}. |
| `merit_shop.choice` | setting | number | The answer the cursor is on, from 0. |
| `merit_shop.points_shown` | setting | yes/no | Whether the points box shows. |
| `merit_shop.points_key` | setting | text | The text key of the points' name. |
| `merit_shop.points` | setting | number | The merit points the player has. |
| `merit_shop.total` | setting | number | How many rows the list has. |
| `merit_shop.held` | setting | number | How many of those rows hold a card or an item. |
| `merit_shop.top` | setting | number | The first row shown. |
| `merit_shop.cursor` | setting | number | The row of those shown the cursor is on. |
| `merit_shop.row.<n>.name` | setting | text | What a shown row holds: a card's name, already in the language, or an item's text key. |
| `merit_shop.row.<n>.value` | setting | number | How many copies of the card the player has, or the item's price in points. |
| `merit_shop.row.<n>.rarity` | setting | number | The card's rarity; -1 for none. |
| `merit_shop.row.<n>.stuck` | setting | yes/no | Whether it cannot be picked. |
| `merit_shop.row.<n>.icon` | setting | text | The item's icon image; empty for none. |
| `merit_shop.row.<n>.icon_rect` | setting | text | The icon's part of that image. |
| `merit_shop.amount.name` | setting | text | What the amount box trades, as in the rows. |
| `merit_shop.amount.value` | setting | number | The amount chosen. |
| `merit_shop.amount.most` | setting | number | The largest amount. |

### `item_keeper`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `item_keeper_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `item_keeper.revision` | setting | number | Goes up each time what is below changes. |
| `item_keeper.phase` | setting | text | The step the keeper is on: closed, ask, choice, windows, description or farewell. |
| `item_keeper.speaker` | setting | text | The text key of the keeper's name; empty for none. |
| `item_keeper.line_key` | setting | text | The text key of what the keeper says. |
| `item_keeper.choices_key` | setting | text | The text key of the yes-or-no's line. |
| `item_keeper.choice` | setting | number | The answer the cursor is on, from 0. |
| `item_keeper.side` | setting | number | The window the cursor is on: 0 the keeper's, 1 the bag's. |
| `item_keeper.description_key` | setting | text | The text key of the described item's text; empty for none. |
| `item_keeper.description_species_key` | setting | text | The text key of the name that fills {species} in that text; empty for none. |
| `item_keeper.kept.total` | setting | number | How many rows the keeper's window has. |
| `item_keeper.kept.top` | setting | number | Its first row shown. |
| `item_keeper.kept.cursor` | setting | number | The row of those shown its cursor is on. |
| `item_keeper.kept.<n>.name` | setting | text | The text key of the item in a shown row of the keeper's window; empty for none. |
| `item_keeper.kept.<n>.count` | setting | number | How many of it the keeper holds. |
| `item_keeper.kept.<n>.movable` | setting | yes/no | Whether it can go to the bag. |
| `item_keeper.kept.<n>.icon` | setting | text | Its icon image. |
| `item_keeper.kept.<n>.icon_rect` | setting | text | The icon's part of that image. |
| `item_keeper.bag.total` | setting | number | How many rows the bag's window has. |
| `item_keeper.bag.top` | setting | number | Its first row shown. |
| `item_keeper.bag.cursor` | setting | number | The row of those shown its cursor is on. |
| `item_keeper.bag.<n>.name` | setting | text | The text key of the item in a shown row of the bag's window; empty for none. |
| `item_keeper.bag.<n>.count` | setting | number | How many of it the bag holds. |
| `item_keeper.bag.<n>.movable` | setting | yes/no | Whether it can go to the keeper. |
| `item_keeper.bag.<n>.icon` | setting | text | Its icon image. |
| `item_keeper.bag.<n>.icon_rect` | setting | text | The icon's part of that image. |

### `jukebox`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `jukebox_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `jukebox.revision` | setting | number | Goes up each time what is below changes. |
| `jukebox.phase` | setting | text | The step the jukebox is on: closed, greeting, list or farewell. |
| `jukebox.speaker` | setting | text | The text key of the owner's name; empty for none. |
| `jukebox.line_key` | setting | text | The text key of what the owner says. |
| `jukebox.chosen_key` | setting | text | The text key of the song that plays, for the owner's line; empty for none. |
| `jukebox.total` | setting | number | How many songs the list has. |
| `jukebox.top` | setting | number | The first row shown. |
| `jukebox.cursor` | setting | number | The row of those shown the cursor is on. |
| `jukebox.row.<n>.number` | setting | number | The song's number in a shown row; 0 for none. |
| `jukebox.row.<n>.name` | setting | text | The text key of its name; empty for none. |
| `jukebox.row.<n>.playing` | setting | yes/no | Whether it plays now. |

### `trade_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `trade_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `trade.revision` | setting | number | Goes up each time what is below changes. |
| `trade.phase` | setting | text | The step the trade is on: closed, greeting, list, confirm, choice, thanks, bag_full, farewell or amount. |
| `trade.speaker` | setting | text | The text key of the trader's name; empty while the player chooses. |
| `trade.player` | setting | text | The player's name while the player chooses; empty otherwise. |
| `trade.line_key` | setting | text | The text key of what the trader says, or of the yes-or-no's lines. |
| `trade.offered_key` | setting | text | The text key of the item the line names; empty for none. |
| `trade.label_key` | setting | text | The text key of the two columns' titles. |
| `trade.choice` | setting | number | The answer the cursor is on, from 0. |
| `trade.total` | setting | number | How many trades the list has. |
| `trade.cursor` | setting | number | The trade the cursor is on. |
| `trade.row.<n>.give` | setting | text | The text key of the item the player gives. |
| `trade.row.<n>.get` | setting | text | The text key of the item the player gets. |
| `trade.row.<n>.owned` | setting | yes/no | Whether the player has the item to give. |
| `trade.row.<n>.traded` | setting | yes/no | Whether the trade was already made. |
| `trade.amount.value` | setting | number | The amount chosen. |
| `trade.amount.most` | setting | number | The largest amount. |

### `discard_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `discard_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `discard.revision` | setting | number | Goes up each time what is below changes. |
| `discard.phase` | setting | text | The step the box is on: closed, list, confirm or description. |
| `discard.total` | setting | number | How many items the list has. |
| `discard.top` | setting | number | The first row shown. |
| `discard.cursor` | setting | number | The row of those shown the cursor is on. |
| `discard.choice` | setting | number | The answer the cursor is on: 0 yes, 1 no. |
| `discard.confirm_key` | setting | text | The text key of the yes-or-no: the question, then the two answers on one line. |
| `discard.cancellable` | setting | yes/no | Whether cancel closes the box. |
| `discard.description_key` | setting | text | The text key of the described item's text; empty for none. |
| `discard.description_species_key` | setting | text | The text key of the name that fills {species} in that text; empty for none. |
| `discard.row.<n>.name` | setting | text | The text key of the item in a shown row; empty for none. |
| `discard.row.<n>.count` | setting | number | How many of it the bag holds. |
| `discard.row.<n>.choosable` | setting | yes/no | Whether it can be thrown away. |
| `discard.row.<n>.icon` | setting | text | Its icon image. |
| `discard.row.<n>.icon_rect` | setting | text | The icon's part of that image. |

### `tournament_schedule`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `tournament_schedule_action` | command | text | A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. |
| `tournament_schedule.revision` | setting | number | Goes up each time what is below changes. |
| `tournament_schedule.phase` | setting | text | The step the registration is on: closed, schedule, peek, question or choice. |
| `tournament_schedule.title` | setting | text | The schedule's title, already in the language. |
| `tournament_schedule.pack_cups` | setting | yes/no | Whether the packs add cups, listed on their own page. |
| `tournament_schedule.column` | setting | number | The column the cursor is on. |
| `tournament_schedule.row` | setting | number | The row the cursor is on. |
| `tournament_schedule.day.<n>` | setting | text | The day over a column. |
| `tournament_schedule.cell.<n>.<n>.grade` | setting | text | The grade of the cup in a cell, by column and row; empty for none. |
| `tournament_schedule.cell.<n>.<n>.state` | setting | text | How the cell is: open, closed, overlevel (the partner is too strong) or empty. |
| `tournament_schedule.info.rows` | setting | number | How many lines the box with the cup's text has. |
| `tournament_schedule.info.<n>.runs` | setting | number | How many pieces of one colour a line has. |
| `tournament_schedule.info.<n>.run.<n>.text` | setting | text | A piece's text, already in the language. |
| `tournament_schedule.info.<n>.run.<n>.color` | setting | number | A piece's colour. |
| `tournament_schedule.talk.rows` | setting | number | How many lines the box with the question has. |
| `tournament_schedule.talk.<n>.runs` | setting | number | How many pieces of one colour a line has. |
| `tournament_schedule.talk.<n>.run.<n>.text` | setting | text | A piece's text, already in the language. |
| `tournament_schedule.talk.<n>.run.<n>.color` | setting | number | A piece's colour. |
| `tournament_schedule.talk_cursor` | setting | number | The line of the question the cursor is on; -1 for none. |

### `tournament_bracket`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `tournament_bracket.revision` | setting | number | Goes up each time what is below changes. |
| `tournament_bracket.phase` | setting | text | The step the bracket is on: hidden, intro, board or tail. |
| `tournament_bracket.fade` | setting | number | How dark the board is, from 0 to 128. |
| `tournament_bracket.card` | setting | number | How lit the introduction's card is, from 0 to 128. |
| `tournament_bracket.shade` | setting | number | How dark the introduction's shade is, from 0 to 128. |
| `tournament_bracket.intro` | setting | yes/no | Whether the introduction shows. |
| `tournament_bracket.blackout` | setting | number | How black the screen is, from 0 to 1. |
| `tournament_bracket.board` | setting | text | The board's image. |
| `tournament_bracket.card_src` | setting | text | The card's image; empty for none. |
| `tournament_bracket.cup` | setting | text | The cup's name, already in the language. |
| `tournament_bracket.label` | setting | text | The round's name, already in the language; empty in the introduction. |
| `tournament_bracket.slot.<n>.name` | setting | text | A fighter's species, already in the language. |
| `tournament_bracket.slot.<n>.x` | setting | number | Where its sprite is, across. |
| `tournament_bracket.slot.<n>.y` | setting | number | Where its sprite is, down. |
| `tournament_bracket.slot.<n>.src` | setting | text | The image that holds the sprite. |
| `tournament_bracket.slot.<n>.rect` | setting | text | The sprite's part of that image. |
| `tournament_bracket.slot.<n>.flip` | setting | yes/no | Whether it is drawn mirrored. |
| `tournament_bracket.shots` | setting | number | How many shots fly. |
| `tournament_bracket.shot.<n>.x` | setting | number | Where a shot is, across. |
| `tournament_bracket.shot.<n>.y` | setting | number | Where a shot is, down. |
| `tournament_bracket.shot.<n>.src` | setting | text | The image that holds the shot. |
| `tournament_bracket.shot.<n>.rect` | setting | text | The shot's part of that image. |
| `tournament_bracket.shot.<n>.flip` | setting | yes/no | Whether it is drawn mirrored. |
| `tournament_bracket.shot.<n>.doubled` | setting | yes/no | Whether it is drawn twice as big. |
| `tournament_bracket.flashes` | setting | number | How many flashes show. |
| `tournament_bracket.flash.<n>.x` | setting | number | Where a flash is, across. |
| `tournament_bracket.flash.<n>.y` | setting | number | Where a flash is, down. |
| `tournament_bracket.flash_src` | setting | text | The image that holds the flash. |
| `tournament_bracket.flash_rect` | setting | text | The flash's part of that image. |

### `curling_hud`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `curling_hud.score_0_tens` | setting | number | The tens digit of the player's score. |
| `curling_hud.score_0_units` | setting | number | The units digit of the player's score. |
| `curling_hud.score_1_tens` | setting | number | The tens digit of the rival's score. |
| `curling_hud.score_1_units` | setting | number | The units digit of the rival's score. |
| `curling_hud.second` | setting | number | Whether the match is against the second rival: 1 yes, 0 no. |
| `curling_hud.ready` | setting | number | Whether the start sign shows: 1 yes, 0 no. |
| `curling_hud.gauge_team` | setting | number | The team whose power gauge shows; -1 for none. |
| `curling_hud.chevrons` | setting | number | How many marks of the gauge are lit. |
| `curling_hud.hand_team` | setting | number | The team whose hand points at its stones; -1 for none. |
| `curling_hud.hand_row` | setting | number | The stone it points at. |
| `curling_hud.prompt` | setting | number | The opening question's option: 0 play, 1 rules; -1 when it is closed. |
| `curling_hud.hint_name` | setting | text | The text key of the open page of rules; empty when it is closed. |
| `curling_hud.hint_1` | setting | text | The text key of its first line. |
| `curling_hud.hint_2` | setting | text | The text key of its second line. |
| `curling_hud.hint_3` | setting | text | The text key of its third line. |
| `curling_recruit.revision` | setting | number | Goes up each time the tally below changes. |
| `curling_recruit.shown` | setting | yes/no | Whether the tally shows. |
| `curling_recruit.player` | setting | number | The player's points. |
| `curling_recruit.opponent` | setting | number | The rival's points. |
| `curling_recruit.player_throws` | setting | number | The throws the player has left. |
| `curling_recruit.opponent_throws` | setting | number | The throws the rival has left. |
| `curling_recruit.perfect` | setting | yes/no | Whether a perfect match is still possible. |
| `curling_cup.shown` | setting | yes/no | Whether the match is one of a cup. |
| `curling_cup.standings` | setting | yes/no | Whether the table shows, between two matches. |
| `curling_cup.name` | setting | text | The cup's name, a text key or plain text. |
| `curling_cup.match` | setting | number | The match being played, from 1; between two, how many were played. |
| `curling_cup.matches` | setting | number | How many matches the cup has. |
| `curling_cup.rows` | setting | number | How many teams the table has. |
| `curling_cup.row.<n>.team` | setting | number | A team of the table, from the leader; 0 is the player's. |
| `curling_cup.row.<n>.won` | setting | number | The matches it won. |
| `curling_cup.row.<n>.points` | setting | number | Its points. |
| `curling_cup.result` | setting | text | How the player stands: next, champion or out; empty during a match. |
| `curling_cup.next` | setting | number | The rival team of the next match. |

### `ds_settings`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `ds_select` | command | — | Closes the panel and presses the pad's Select. |

### `touch_layout_editor`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `touch_layout_edit` | command | — | Closes the touch console's settings panel and starts moving the touch controls. |
| `touch_layout_resize` | command | number | Makes the picked control bigger (positive steps) or smaller (negative). |
| `touch_layout_split` | command | — | Splits the picked control's group so each button moves alone, or joins it back. |
| `touch_layout_reset` | command | — | Puts the controls of this orientation back where the game places them. |
| `touch_layout_done` | command | — | Keeps the layout in the settings file and closes the editor. |

### `tamer_look`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `tamer_look.part.<slot>` | setting | text | The text key of the part the slot wears; empty for the base tamer's. |
| `tamer_look.choices.<slot>` | setting | number | How many looks the slot offers, the base tamer's included. |
| `tamer_look_open` | command | — | Opens the look page for the tamer in play. |
| `tamer_look_next` | command | text | Wears the slot's next part (the slot's id); after the last, the base tamer's. |
| `tamer_look_previous` | command | text | Wears the slot's previous part (the slot's id). |
| `tamer_look_done` | command | — | Keeps the look and closes the page. |

### `dev_menu`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `open_dev_menu` | command | — | Closes the touch console's settings panel and opens the developer menu over the game. |
| `dev_menu_run` | command | text | A console line of the menu's own entries; the game runs only those, and only while the menu is open over a game. |
| `dev_menu_close` | command | yes/no | Closes the developer menu. |
| `dev_tools` | option | yes/no | The developer tools: the hidden menu's switch. |
| `free_exploration` | option | yes/no | Free exploration: the hidden menu's switch. |
| `dev_menu.game` | setting | yes/no | Whether a game is open; over the title only the switches show. |
| `dev_menu.<id>.count` | setting | number | How many entries a list has. |
| `dev_menu.<id>.<n>.id` | setting | text | An entry's id. |
| `dev_menu.<id>.<n>.name` | setting | text | The text key of its name. |
| `dev_menu.<id>.<n>.form` | setting | text | The text key that tells the entry from another with its name, with {name} and {number}; empty for the name alone. |
| `dev_menu.<id>.<n>.number` | setting | number | The number that fills {number} in that text key. |
| `dev_assets_banner` | setting | yes/no | Whether the banner that says the game runs on stand-in assets shows. |

### `card_duel_hub`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `entry.mode` | setting | text | The id of the mode the game started in (--mode), whose entry screen this is. |
| `card_duel_hub.cards` | setting | yes/no | Whether the card pack is installed, so the duels and the deck can open. |
| `card_duel_hub_action` | command | text | A button of the hub: duel (a quick duel against the computer), deck (the deck builder, or the starter deck card by card) or quit. |

### `card_duel`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `card_duel.view` | setting | text | What shows: closed, the duel or a deck card by card. |
| `card_duel.stage` | setting | text | The part of the turn the table shows: prepare, evolve, battle or over. |
| `card_duel.step` | setting | text | The step the rules wait on, finer than the stage. |
| `card_duel.turn` | setting | text | Whose turn it is: you or rival. |
| `card_duel.round` | setting | number | The turn's number. |
| `card_duel.wins_needed` | setting | number | The knockouts that win the duel. |
| `card_duel.result` | setting | text | playing, won or lost. |
| `card_duel.table` | setting | text | The picture of the rival's table; empty for the plain one. |
| `card_duel.choosing` | setting | number | Whether the player can choose now: no note is up and the duel goes on; 1 or 0. |
| `card_duel.spot` | setting | text | Where the cursor is: the hand, an attack, the deck or the big button (next); empty while the player cannot choose. |
| `card_duel.spot.slot` | setting | number | The card or the attack under the cursor, from 0; -1 for none. |
| `card_duel.button` | setting | text | What the big button does: attack, skip the support, next, or blocked until a creature is placed; empty while the player cannot choose. |
| `card_duel.goal` | setting | text | What the player still has to do before going on; empty for nothing. |
| `card_duel.can_charge` | setting | number | Whether a card of the hand can give its points; 1 or 0. |
| `card_duel.can_redraw` | setting | number | Whether the hand can be drawn again; 1 or 0. |
| `card_duel.can_draw_support` | setting | number | Whether the deck's first card can be the support; 1 or 0. |
| `card_duel.menu` | setting | number | The entry of the table's menu under the cursor, from 0; -1 while it is closed. |
| `card_duel.ask` | setting | text | The question on the table: leave the duel, end the turn or redraw the hand; empty for none. |
| `card_duel.ask.yes` | setting | number | Whether that question's cursor is on yes; 1 or 0. |
| `card_duel.notes` | setting | number | How many notes on what happened are left to show. |
| `card_duel.note.kind` | setting | text | What the note on the table tells; empty for none. |
| `card_duel.note.side` | setting | text | Whose the note is; empty for none. |
| `card_duel.note.card` | setting | number | The id of the note's card; -1 for none. |
| `card_duel.note.value` | setting | number | The number the note tells: points, damage or health. |
| `card_duel.cursor` | setting | number | The card under the cursor of the deck shown card by card, from 0. |
| `card_duel.details` | setting | number | Whether a card's details are open; 1 or 0. |
| `card_duel.detail.index` | setting | number | That card's place among the ones the details go through, from 0. |
| `card_duel.detail.count` | setting | number | How many cards the details go through. |
| `card_duel.detail.<id>` | setting | number | The card of the details: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.detail.kind` | setting | text | The card of the details: creature, option or evolve. |
| `card_duel.detail.picture` | setting | text | The card of the details: its picture; empty when the pack has none. |
| `card_duel.detail.attack.<n>` | setting | number | The card of the details: the damage of one of its three attacks. |
| `card_duel.hand.<n>.<id>` | setting | number | A card of the player's hand: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.hand.<n>.kind` | setting | text | A card of the player's hand: creature, option or evolve. |
| `card_duel.hand.<n>.picture` | setting | text | A card of the player's hand: its picture; empty when the pack has none. |
| `card_duel.hand.<n>.attack.<n>` | setting | number | A card of the player's hand: the damage of one of its three attacks. |
| `card_duel.hand.<n>.use` | setting | text | What confirming that card does now; empty for nothing. |
| `card_duel.hand.<n>.useful` | setting | number | Whether playing it now helps; 1 or 0. |
| `card_duel.hand.<n>.charge` | setting | number | Whether it can give its points now; 1 or 0. |
| `card_duel.hand.<n>.evolvable` | setting | number | Whether the creature on the field can become it now; 1 or 0. |
| `card_duel.hand.<n>.divisor` | setting | number | What its numbers are divided by if it is placed now, 1 for none. |
| `card_duel.side.<n>.deck_id` | setting | number | The id of a side's deck; -1 for one the player made. |
| `card_duel.side.<n>.back` | setting | text | The back of a side's cards: the name of its picture in the skin. |
| `card_duel.side.<n>.portrait` | setting | text | A side's portrait; empty for none. |
| `card_duel.side.<n>.deck` | setting | number | The cards left in a side's deck. |
| `card_duel.side.<n>.discard` | setting | number | The cards in a side's discard pile. |
| `card_duel.side.<n>.hand` | setting | number | The cards in a side's hand. |
| `card_duel.side.<n>.hp` | setting | number | The health of a side's creature. |
| `card_duel.side.<n>.hp_full` | setting | number | The most health that creature has had: what it was placed with, or more once raised. |
| `card_duel.side.<n>.hp_lost` | setting | number | The health it loses in the note on the table. |
| `card_duel.side.<n>.points` | setting | number | A side's evolution points. |
| `card_duel.side.<n>.wins` | setting | number | The knockouts a side has. |
| `card_duel.side.<n>.choice` | setting | number | The attack a side picked, from 0; -1 for none, or hidden until the battle. |
| `card_duel.side.<n>.first` | setting | number | Whether that side attacks first; 1 or 0. |
| `card_duel.side.<n>.attack.<n>` | setting | number | The damage of an attack of a side's creature as it stands now. |
| `card_duel.side.<n>.attack.<n>.change` | setting | number | How that damage compares with the card's: 1 higher, -1 lower, 0 the same. |
| `card_duel.side.<n>.active.<id>` | setting | number | The creature on a side's field: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.side.<n>.active.kind` | setting | text | The creature on a side's field: creature, option or evolve. |
| `card_duel.side.<n>.active.picture` | setting | text | The creature on a side's field: its picture; empty when the pack has none. |
| `card_duel.side.<n>.active.attack.<n>` | setting | number | The creature on a side's field: the damage of one of its three attacks. |
| `card_duel.side.<n>.played.<id>` | setting | number | The card a side has just played: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.side.<n>.played.kind` | setting | text | The card a side has just played: creature, option or evolve. |
| `card_duel.side.<n>.played.picture` | setting | text | The card a side has just played: its picture; empty when the pack has none. |
| `card_duel.side.<n>.played.attack.<n>` | setting | number | The card a side has just played: the damage of one of its three attacks. |
| `card_duel.side.<n>.discard_top.<id>` | setting | number | The card on top of a side's discard pile: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.side.<n>.discard_top.kind` | setting | text | The card on top of a side's discard pile: creature, option or evolve. |
| `card_duel.side.<n>.discard_top.picture` | setting | text | The card on top of a side's discard pile: its picture; empty when the pack has none. |
| `card_duel.side.<n>.discard_top.attack.<n>` | setting | number | The card on top of a side's discard pile: the damage of one of its three attacks. |
| `card_duel.side.<n>.points_card.count` | setting | number | How many cards a side gave for points. |
| `card_duel.side.<n>.points_card.<n>.<id>` | setting | number | A card a side gave for points: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.side.<n>.points_card.<n>.kind` | setting | text | A card a side gave for points: creature, option or evolve. |
| `card_duel.side.<n>.points_card.<n>.picture` | setting | text | A card a side gave for points: its picture; empty when the pack has none. |
| `card_duel.side.<n>.points_card.<n>.attack.<n>` | setting | number | A card a side gave for points: the damage of one of its three attacks. |
| `card_duel.side.<n>.below.count` | setting | number | How many creatures are under the one on a side's field. |
| `card_duel.side.<n>.below.<n>.<id>` | setting | number | A creature under the one on a side's field, the nearest first: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.side.<n>.below.<n>.kind` | setting | text | A creature under the one on a side's field, the nearest first: creature, option or evolve. |
| `card_duel.side.<n>.below.<n>.picture` | setting | text | A creature under the one on a side's field, the nearest first: its picture; empty when the pack has none. |
| `card_duel.side.<n>.below.<n>.attack.<n>` | setting | number | A creature under the one on a side's field, the nearest first: the damage of one of its three attacks. |
| `card_duel.deck.<n>.<id>` | setting | number | A card of the deck shown card by card: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_duel.deck.<n>.kind` | setting | text | A card of the deck shown card by card: creature, option or evolve. |
| `card_duel.deck.<n>.picture` | setting | text | A card of the deck shown card by card: its picture; empty when the pack has none. |
| `card_duel.deck.<n>.attack.<n>` | setting | number | A card of the deck shown card by card: the damage of one of its three attacks. |
| `card_duel_action` | command | text | What the player asks for: up, down, left, right, confirm, cancel, menu, view, next, charge, redraw, deck, yes, no, card:&lt;slot&gt;, attack:&lt;slot&gt;, entry:&lt;n&gt; or look:&lt;zone&gt;:&lt;side&gt;; the game moves the duel. |

### `card_market`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `card_market_action` | command | text | What the player asks for: up, down, left, right, confirm, cancel, menu, view, all, tab_previous, tab_next, tab:&lt;n&gt;, pack:&lt;n&gt;, amount:&lt;n&gt;, set:&lt;n&gt;, card:&lt;n&gt;, bits, points or deck (the chosen card of an opened pack into the deck in use); the game moves the shop. |
| `card_market.revision` | setting | number | Goes up each time what is below changes. |
| `card_market.view` | setting | text | What is on screen: closed, buy (the rack), pack (what a pack holds), odds (its odds in full), opening, opened (one pack's cards), haul (several packs' cards), sell, album, card (one card up close) or complete (the whole collection). |
| `card_market.shop` | setting | number | The shop's number in the rules. |
| `card_market.exchange` | setting | yes/no | The shop gives chosen cards for points and has no rack. |
| `card_market.money` | setting | number | The player's bits. |
| `card_market.points` | setting | number | The points from spare copies. |
| `card_market.note` | setting | text | What the shop answers: empty, no_money (an order that cannot be paid), empty_spares (nothing marked to hand in), won_only (a pack that is not sold), no_stock (more packs than the shop has left), no_points (a card that cannot be paid) exchanged (the card is the player's) or in_deck (the card went into the deck in use). |
| `card_market.deck` | setting | yes/no | Whether the cards of an opened pack can go into the deck in use. |
| `card_market.place` | setting | text | The name of the map the shop is in; empty when it has none. |
| `card_market.keep` | setting | number | How many copies of a card a deck may use; the ones past them are spares. |
| `card_market.art` | setting | text | The folder of the packs' pictures, &lt;pack&gt;_&lt;front|hero|body|strip&gt;; empty when no pack of content has them. |
| `card_market.pack.count` | setting | number | How many packs the shop shows. |
| `card_market.pack.cursor` | setting | number | The chosen pack. |
| `card_market.pack.<n>.id` | setting | text | A pack's id: its name is card_market.pack.&lt;id&gt;. |
| `card_market.pack.<n>.price` | setting | number | What one costs here; 0 for a pack that is only won. |
| `card_market.pack.<n>.owned` | setting | number | How many different cards of it the player has. |
| `card_market.pack.<n>.total` | setting | number | How many different cards it can give. |
| `card_market.pack.<n>.free` | setting | number | How many of it the player has won and not opened. |
| `card_market.amount.cursor` | setting | number | The chosen amount: 0 one, 1 five, 2 a box. |
| `card_market.amount.<n>.packs` | setting | number | How many packs an amount is; 0 when the chosen pack is not sold that way. |
| `card_market.amount.<n>.price` | setting | number | What it costs. |
| `card_market.amount.<n>.enough` | setting | yes/no | Whether the player can pay it. |
| `card_market.amount.<n>.in_stock` | setting | yes/no | Whether the shop has that many packs left. |
| `card_market.shelf.size` | setting | number | The most packs the shop keeps, all kinds together; 0 when it never runs out. |
| `card_market.shelf.left` | setting | number | How many of them it has left today. |
| `card_market.shelf.per_day` | setting | number | How many more come each day of the game. |
| `card_market.shelf.full_in` | setting | number | The days until the shelf is full; 0 while it is. |
| `card_market.size` | setting | number | How many cards the chosen pack gives. |
| `card_market.always_new` | setting | number | How many of them are always ones the player never had (the original's pack); 0 for the others. |
| `card_market.duel_wins` | setting | number | The duels to win at the hardest level for each of the chosen pack; 0 when duels give none. |
| `card_market.duels_won` | setting | number | The ones won since the last pack they gave. |
| `card_market.slot.count` | setting | number | How many groups of plain cards the pack has before the last one. |
| `card_market.slot.<n>.count` | setting | number | How many cards a group has. |
| `card_market.slot.<n>.chance.<n>` | setting | number | The chance of a rarity in a group's cards, in percent. |
| `card_market.last.<n>` | setting | number | The chance of a rarity for the pack's last card now, in percent. |
| `card_market.long.pack.<n>` | setting | number | Over many packs, how often a rarity is the best card of one, in tenths of a percent. |
| `card_market.long.card.<n>` | setting | number | Over many packs, how often a card is of a rarity, in tenths of a percent. |
| `card_market.shiny_one_in` | setting | number | One card in this many is shiny. |
| `card_market.luck.opened` | setting | number | How many packs of the chosen set the player has opened. |
| `card_market.luck.since_s` | setting | number | How many since the last S or better. |
| `card_market.luck.s_within` | setting | number | A new S comes within this many packs; 0 without that rule. |
| `card_market.luck.since_ss` | setting | number | How many since the last SS. |
| `card_market.luck.ss_from` | setting | number | The pack without an SS from which its chance rises. |
| `card_market.luck.ss_step` | setting | number | How much it rises with each one, in percent. |
| `card_market.luck.ss_base` | setting | number | The chance of an SS before that, in percent. |
| `card_market.luck.ss_at` | setting | number | The pack that has an SS for sure. |
| `card_market.luck.featured_sure` | setting | yes/no | Whether the next SS is the featured card for sure. |
| `card_market.luck.last.count` | setting | number | How many of the last packs are remembered. |
| `card_market.luck.last.<n>` | setting | number | The best rarity of one of the last packs, the oldest first. |
| `card_market.rarity.<n>.owned` | setting | number | How many different cards of a rarity of the shown set the player has. |
| `card_market.rarity.<n>.total` | setting | number | How many it has. |
| `card_market.card.count` | setting | number | How many cards are shown: the featured one (buy, pack), those a purchase gave, the spares, a set's or the one up close. |
| `card_market.card.cursor` | setting | number | The chosen one. |
| `card_market.card.<n>.<id>` | setting | number | A shown card's id (-1: no card, or one of the original's), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_market.card.<n>.kind` | setting | text | Creature, option, evolve or classic (one of the original's cards, whose picture is the whole card). |
| `card_market.card.<n>.picture` | setting | text | Its picture; empty when the pack has none. |
| `card_market.card.<n>.name` | setting | text | The name of one of the original's cards; empty for the others. |
| `card_market.card.<n>.attack.<n>` | setting | number | The damage of one of its three attacks. |
| `card_market.card.<n>.rarity` | setting | number | Its rarity. |
| `card_market.card.<n>.copies` | setting | number | How many copies the player has. |
| `card_market.card.<n>.count` | setting | number | How many of them are new here (haul) or can be handed in (sell). |
| `card_market.card.<n>.worth` | setting | number | What those are worth in bits (sell). |
| `card_market.card.<n>.in_deck` | setting | number | How many copies the deck in use has; -1 when the card is not one a deck may have. |
| `card_market.card.<n>.new` | setting | yes/no | Whether the player had none before. |
| `card_market.card.<n>.shiny` | setting | yes/no | Whether it has the shiny finish. |
| `card_market.card.<n>.featured` | setting | yes/no | Whether it came as the featured card. |
| `card_market.card.<n>.marked` | setting | yes/no | Whether its spares are marked to hand in, or the card is face up (opening). |
| `card_market.look.set` | setting | text | The set of the card up close; empty for one of the original's cards. |
| `card_market.look.points` | setting | number | The points it costs in this shop; 0 where it cannot be chosen. |
| `card_market.look.place` | setting | number | Its place in that set as the album lists it, 1 the first. |
| `card_market.look.total` | setting | number | How many cards that set has. |
| `card_market.open.stage` | setting | text | The step of the opening: sealed, torn, backs (the cards face down) or shown (the SS on its own). |
| `card_market.open.tear` | setting | number | How far the pack is torn, in percent. |
| `card_market.open.light` | setting | number | The light of the pack: 0 two rares, 1 three or more, 2 an S, 3 an SS. |
| `card_market.open.pack` | setting | number | The pack being opened, from 1; one past the order's packs for the box's own card. |
| `card_market.open.packs` | setting | number | How many packs the order has, without the box's own card. |
| `card_market.result.packs` | setting | number | How many packs the purchase opened. |
| `card_market.result.box` | setting | yes/no | Whether it was a box, whose last card is the box's own. |
| `card_market.result.cards` | setting | number | How many cards it gave. |
| `card_market.result.new` | setting | number | How many were new. |
| `card_market.result.before` | setting | number | How many different cards of the pack the player had. |
| `card_market.result.after` | setting | number | How many the player has. |
| `card_market.result.total` | setting | number | How many there are. |
| `card_market.result.spares` | setting | number | How many of the cards are past a deck's four copies. |
| `card_market.result.spare_bits` | setting | number | What those are worth in bits. |
| `card_market.result.spare_points` | setting | number | What those are worth in points. |
| `card_market.result.step` | setting | text | The id of the collection's step the purchase reached; empty for none. |
| `card_market.sell.marked` | setting | number | How many copies are marked. |
| `card_market.sell.bits` | setting | number | What they are worth in bits. |
| `card_market.sell.points` | setting | number | What they are worth in points; the original's cards are worth none. |
| `card_market.sell.focus` | setting | text | Where the cursor is: cards, bits or points. |
| `card_market.sell.top` | setting | number | The first card shown. |
| `card_market.sell.total` | setting | number | How many cards have spare copies. |
| `card_market.sell.rarity.<n>.count` | setting | number | How many copies of a rarity are marked. |
| `card_market.sell.rarity.<n>.bits` | setting | number | What those are worth in bits. |
| `card_market.album.set` | setting | number | The set shown. |
| `card_market.album.missing` | setting | yes/no | Whether only the missing cards are shown. |
| `card_market.album.owned` | setting | number | How many different duel cards the player has. |
| `card_market.album.total` | setting | number | How many there are. |
| `card_market.album.steps_done` | setting | number | How many steps of the collection are done. |
| `card_market.album.steps` | setting | number | How many there are. |
| `card_market.album.choices` | setting | number | How many shiny cards the player may still choose. |
| `card_market.album.set.count` | setting | number | How many sets there are. |
| `card_market.album.set.<n>.id` | setting | text | A set's id: its name is card_market.pack.&lt;id&gt;. |
| `card_market.album.set.<n>.back` | setting | text | The card back a whole set gives. |
| `card_market.album.set.<n>.owned` | setting | number | How many of its cards the player has. |
| `card_market.album.set.<n>.total` | setting | number | How many it has. |
| `card_market.album.step.count` | setting | number | How many steps count cards of the whole collection. |
| `card_market.album.step.<n>.id` | setting | text | Such a step's id: its prize's text is card_market.prize.&lt;id&gt;. |
| `card_market.album.step.<n>.cards` | setting | number | How many different cards it takes. |
| `card_market.album.step.<n>.done` | setting | yes/no | Whether the player has reached it. |

### `card_deck`

| Name | Kind | Value | What it is |
|---|---|---|---|
| `card_deck_action` | command | text | What the player asks for: up, down, left, right, confirm (the cursor's card in or out, or the row), add, remove, side (cards or deck), filters, complete, rename, menu, new, deck_previous, deck_next, page_previous, page_next, erase (a letter of the name), name:&lt;text&gt; (a ready name) or cancel; clicks: deck:&lt;n&gt;, filter:&lt;n&gt;, card:&lt;n&gt;, stack:&lt;n&gt;, pair:&lt;n&gt;, row:&lt;n&gt;. The game moves the builder. |
| `card_deck.revision` | setting | number | Goes up each time what is below changes. |
| `card_deck.open` | setting | yes/no | Whether the builder is open; without it nothing below is written. |
| `card_deck.area` | setting | text | Where the cursor is: the cards owned, the deck or the filters. |
| `card_deck.deck.count` | setting | number | How many decks there are. |
| `card_deck.deck.most` | setting | number | How many there can be. |
| `card_deck.deck.cursor` | setting | number | The deck on the table. |
| `card_deck.deck.in_use` | setting | number | The deck the duels play. |
| `card_deck.deck.<n>.name` | setting | text | A deck's name; empty for one with no name of its own, which is called by its number. |
| `card_deck.deck.<n>.cards` | setting | number | How many cards it has. |
| `card_deck.deck.<n>.ready` | setting | yes/no | Whether it can duel. |
| `card_deck.filter.cursor` | setting | number | The chosen filter: 0 to 4 the types, 5 options and evolve cards, 6 the level, 7 the order. |
| `card_deck.filter.type.<n>` | setting | yes/no | Whether a type is asked for. With no type and no support asked for, every card shows. |
| `card_deck.filter.support` | setting | yes/no | Whether options and evolve cards are asked for. |
| `card_deck.filter.level` | setting | number | The level asked for; -1 for all. |
| `card_deck.filter.order` | setting | text | What the cards are sorted by. |
| `card_deck.cards.total` | setting | number | How many of the cards owned pass the filters. |
| `card_deck.cards.first` | setting | number | How many of them come before the first one that shows. |
| `card_deck.cards.shown` | setting | number | How many show, in rows of five. |
| `card_deck.cards.cursor` | setting | number | The chosen one among the ones that show. |
| `card_deck.card.<n>.<id>` | setting | number | A card owned: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_deck.card.<n>.kind` | setting | text | Creature, option or evolve. |
| `card_deck.card.<n>.picture` | setting | text | Its picture; empty when the pack has none. |
| `card_deck.card.<n>.attack.<n>` | setting | number | The damage of one of its three attacks. |
| `card_deck.card.<n>.id` | setting | number | Its number in the pack, also when the pack lacks it. |
| `card_deck.card.<n>.copies` | setting | number | How many copies the deck has. |
| `card_deck.card.<n>.usable` | setting | number | How many it may have: the copies owned, up to the most of one card. |
| `card_deck.card.<n>.missing` | setting | number | How many of the deck's copies the player does not own or the pack lacks. |
| `card_deck.picked` | setting | yes/no | Whether there is a card under the cursor. |
| `card_deck.picked.<id>` | setting | number | The card under the cursor: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_deck.picked.kind` | setting | text | Creature, option or evolve. |
| `card_deck.picked.picture` | setting | text | Its picture; empty when the pack has none. |
| `card_deck.picked.attack.<n>` | setting | number | The damage of one of its three attacks. |
| `card_deck.picked.id` | setting | number | Its number in the pack, also when the pack lacks it. |
| `card_deck.picked.copies` | setting | number | How many copies the deck has. |
| `card_deck.picked.usable` | setting | number | How many it may have: the copies owned, up to the most of one card. |
| `card_deck.picked.missing` | setting | number | How many of the deck's copies the player does not own or the pack lacks. |
| `card_deck.pair.count` | setting | number | How many cards go well with it. |
| `card_deck.pair.<n>.<id>` | setting | number | A card that goes well with it: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_deck.pair.<n>.kind` | setting | text | Creature, option or evolve. |
| `card_deck.pair.<n>.picture` | setting | text | Its picture; empty when the pack has none. |
| `card_deck.pair.<n>.attack.<n>` | setting | number | The damage of one of its three attacks. |
| `card_deck.pair.<n>.id` | setting | number | Its number in the pack, also when the pack lacks it. |
| `card_deck.pair.<n>.copies` | setting | number | How many copies the deck has. |
| `card_deck.pair.<n>.usable` | setting | number | How many it may have: the copies owned, up to the most of one card. |
| `card_deck.pair.<n>.missing` | setting | number | How many of the deck's copies the player does not own or the pack lacks. |
| `card_deck.pair.<n>.reason` | setting | text | Why: the card under the cursor evolves from it or into it, has its support, or supports it. |
| `card_deck.stack.count` | setting | number | How many different cards the deck has. |
| `card_deck.stack.creatures` | setting | number | How many of them, the first ones, are creatures; the rest are options and evolve cards. |
| `card_deck.stack.columns` | setting | number | How many go in a row so that the deck fits whole; creatures and the rest start rows of their own. |
| `card_deck.stack.cursor` | setting | number | The chosen one. |
| `card_deck.stack.<n>.<id>` | setting | number | A card of the deck: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. |
| `card_deck.stack.<n>.kind` | setting | text | Creature, option or evolve. |
| `card_deck.stack.<n>.picture` | setting | text | Its picture; empty when the pack has none. |
| `card_deck.stack.<n>.attack.<n>` | setting | number | The damage of one of its three attacks. |
| `card_deck.stack.<n>.id` | setting | number | Its number in the pack, also when the pack lacks it. |
| `card_deck.stack.<n>.copies` | setting | number | How many copies the deck has. |
| `card_deck.stack.<n>.usable` | setting | number | How many it may have: the copies owned, up to the most of one card. |
| `card_deck.stack.<n>.missing` | setting | number | How many of the deck's copies the player does not own or the pack lacks. |
| `card_deck.size` | setting | number | How many cards a deck needs to duel. |
| `card_deck.total` | setting | number | How many this one has. |
| `card_deck.creatures` | setting | number | How many of them are creatures. |
| `card_deck.support` | setting | number | How many are options and evolve cards. |
| `card_deck.level.<n>` | setting | number | How many are creatures of a level. |
| `card_deck.type.<n>` | setting | number | How many are creatures of a type. |
| `card_deck.fault` | setting | text | What keeps the deck from a duel; empty when nothing does. |
| `card_deck.fault.card` | setting | number | The card it is about, 0 for none. |
| `card_deck.fault.count` | setting | number | How many cards are too many or missing, or the copies allowed. |
| `card_deck.dialog` | setting | text | What is open over the builder. |
| `card_deck.dialog.cursor` | setting | number | The chosen row of it; of the name, 0 is the box and the ready names follow. |
| `card_deck.name` | setting | text | The name being typed. |
| `card_deck.menu.count` | setting | number | How many rows the deck's menu has. |
| `card_deck.menu.<n>.id` | setting | text | What a row does. |
| `card_deck.menu.<n>.enabled` | setting | yes/no | Whether it can do it now. |
| `card_deck.note` | setting | text | What the last button answered; empty when there is nothing to say. |
| `card_deck.note.card` | setting | number | The card it is about, 0 for none. |
| `card_deck.note.count` | setting | number | Its number: the copies owned or allowed, the cards added or missing. |

<!-- /ui-api:generated -->
