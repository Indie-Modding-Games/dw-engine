// Generated from packages/content/packs/ui/contract.yaml by
// python3 packages/tooling/codegen/ui_contract.py ts: do not edit it by hand.
// A name keeps its placeholders: <n> is a whole number, <id> an identifier.

/** The hash of the contract the ids belong to; a UI built for another hash must not start. */
export type ContractHash = 0x697349EA;

/** The values the game publishes, read by name. */
export interface Settings {
  /** Goes up each time the field state below changes. */
  "hud.revision": number;
  /** Whether the field's status panels are shown. */
  "hud.shown": boolean;
  /** How far the screen's cut-out or a system bar reaches into the window from the left, in pixels; 0 on a desktop. */
  "safe_area.left": number;
  /** The same from the top. */
  "safe_area.top": number;
  /** The same from the right. */
  "safe_area.right": number;
  /** The same from the bottom. */
  "safe_area.bottom": number;
  /** The year of the game clock. */
  "hud.clock.year": number;
  /** The day of the year of the game clock. */
  "hud.clock.day": number;
  /** The hour of the game clock, from 0 to 23. */
  "hud.clock.hour": number;
  /** The minute of the game clock. */
  "hud.clock.minute": number;
  /** Whether it is night: before 6:00 and from 17:00, when the original's clock shows the moon. */
  "hud.clock.night": boolean;
  /** The part of the day: morning, day, late or night (the game's rule, not the interface's). */
  "hud.clock.phase": string;
  /** The text key of a partner meter (happiness, discipline). */
  "hud.meter.<n>.label": string;
  /** The value of a partner meter. */
  "hud.meter.<n>.value": number;
  /** The lowest value of a partner meter. */
  "hud.meter.<n>.min": number;
  /** The highest value of a partner meter. */
  "hud.meter.<n>.max": number;
  /** low below the middle of its range, where the original changes the bar's icon; otherwise high. */
  "hud.meter.<n>.mood": string;
  /** Whether the meter fills toward both sides from its center. */
  "hud.meter.<n>.two_tone": boolean;
  /** The text key of the HP or the MP. */
  "hud.pool.<n>.label": string;
  /** The partner's HP or MP now. */
  "hud.pool.<n>.value": number;
  /** The partner's maximum HP or MP. */
  "hud.pool.<n>.max": number;
  /** The text key of an alert: low HP, low MP, a scold that would count. */
  "hud.alert.<n>.label": string;
  /** Whether the alert holds now. */
  "hud.alert.<n>.active": boolean;
  /** The image of the alert's item icon (low HP and low MP: an item that heals it), empty for none. */
  "hud.alert.<n>.icon": string;
  /** The icon's rectangle in its image, x y width height. */
  "hud.alert.<n>.icon_rect": string;
  /** The rows of the care menu: the partner's needs now. */
  "hud.care.count": number;
  /** A row's need, the most urgent first: hunger, sleep, toilet, tired, injured, sick, low_hp, low_mp or scold. */
  "hud.care.<n>.need": string;
  /** The kind of item that answers it (food, hp, mp, medicine), empty when no item does. */
  "hud.care.<n>.filter": string;
  /** Whether the need is urgent: it does harm within the hour, sickness or low HP. */
  "hud.care.<n>.urgent": boolean;
  /** The bag's slot of the item the row spends at once (a portable toilet), -1 when it spends none. */
  "hud.care.<n>.slot": number;
  /** The text key of that item's name, empty for none. */
  "hud.care.<n>.item": string;
  /** How many of that item the bag has. */
  "hud.care.<n>.item_count": number;
  /** Whether any need is urgent, for the HUD's badge. */
  "hud.care.urgent": boolean;
  /** The text key of a need (hunger, sleep, toilet...). */
  "hud.need.<n>.label": string;
  /** Whether the partner has that need now. */
  "hud.need.<n>.active": boolean;
  /** Its rank among the active needs; 1 is the most urgent. */
  "hud.need.<n>.urgency": number;
  /** The text key of a need meter's need (hunger, toilet, tiredness). */
  "hud.gauge.<n>.label": string;
  /** The place in the hud.need list of the meter's need. */
  "hud.gauge.<n>.need": number;
  /** How far the need has built up: 0 just met, max when it is due. */
  "hud.gauge.<n>.value": number;
  /** The value at which the need is due. */
  "hud.gauge.<n>.max": number;
  /** The meter's bar in whole percent, from 0 to 100. */
  "hud.gauge.<n>.fill": number;
  /** Goes up each time a danger mark below changes. */
  "hud.danger.revision": number;
  /** Whether the wild monster in that map slot shows the danger mark. */
  "hud.danger.<n>.visible": boolean;
  /** Where the mark hangs, as a percentage of the window's width. */
  "hud.danger.<n>.x": number;
  /** Where the mark hangs, as a percentage of the window's height. */
  "hud.danger.<n>.y": number;
  /** Goes up each time the farm bubble below changes. */
  "hud.farm.revision": number;
  /** Whether the meat farmer shows the Meat bubble: a harvest waits. */
  "hud.farm.visible": boolean;
  /** Where the bubble hangs, as a percentage of the window's width. */
  "hud.farm.x": number;
  /** Where the bubble hangs, as a percentage of the window's height. */
  "hud.farm.y": number;
  /** The Meat's icon image. */
  "hud.farm.icon": string;
  /** The Meat's icon cell in that image. */
  "hud.farm.icon_rect": string;
  /** 1 if the partner likes the area, 2 if it dislikes it, 0 if neither. */
  "hud.partner.area": number;
  /** Goes up each time the partner position below changes. */
  "hud.partner.revision": number;
  /** The partner's position in the window, as a percentage of its width. */
  "hud.partner.x": number;
  /** The partner's position in the window, as a percentage of its height. */
  "hud.partner.y": number;
  /** Whether the partner is in the window. */
  "hud.partner.visible": boolean;
  /** Whether the partner is evolving. */
  "hud.partner.evolving": boolean;
  /** False while the minimap is not on screen (battles, scenes). */
  "hud.minimap_allowed": boolean;
  /** True while a window covers the minimap. */
  "hud.minimap_covered": boolean;
  /** The text key of the place the way out beside the player leads to, once they have been there; empty otherwise. */
  "hud.minimap_exit": string;
  /** Whether a battle is in progress. */
  "battle.active": boolean;
  /** How dark the screen fade is, from 0 to 1. */
  "screen_fade": number;
  /** The text key of the map title shown on arrival; empty if there is none. */
  "map_title_key": string;
  /** Whether the shop job bar is shown. */
  "shop_job.shown": boolean;
  /** The shop job's tally so far. */
  "shop_job.tally": number;
  /** The tally from which the shopkeeper joins. */
  "shop_job.goal": number;
  /** The tally from which the pay is better. */
  "shop_job.better_pay": number;
  /** The customers served. */
  "shop_job.customers": number;
  /** The customer being served. */
  "shop_job.customer": number;
  /** The bar's end: the lineup's perfect score in the improved job, the joining tally in the original. */
  "shop_job.top": number;
  /** The tally from which the improved job gives the bonus; 0 if the bar does not reach it. */
  "shop_job.bonus": number;
  /** The image of the bonus icon; empty if there is none. */
  "shop_job.bonus_icon": string;
  /** The part of that image. */
  "shop_job.bonus_icon_rect": string;
  /** The pay reached: lowest, better, joins or bonus. */
  "shop_job.tier": string;
  /** Whether the improved job is played. */
  "shop_job.improved": boolean;
  /** Goes up each time something about the shop job changes. */
  "shop_job.revision": number;
  /** The menu opens over the title screen: only the options. */
  "pause_menu.at_title": boolean;
  /** options when Esc or Select opened the menu on its options page. */
  "pause_menu.start_page": string;
  /** Opens the player page directly (previews). */
  "pause_menu.preview_player": boolean;
  /** Whether the partner can go to sleep now. */
  "pause_menu.sleep_enabled": boolean;
  /** False while the partner takes no praise or scold (a care-free species); unset means true. */
  "pause_menu.praise_enabled": boolean;
  /** 0 without a rod, 1 with a rod but no water, 2 the player can fish. */
  "pause_menu.fishing": number;
  /** The player's position in the window as a percentage, from where the menu's box grows. */
  "field.player_x": number;
  /** The player's position in the window as a percentage, from where the menu's box grows. */
  "field.player_y": number;
  /** Whether the packs have parts to wear (data/tamer_looks), so the player page offers the look page. */
  "tamer_look.offered": boolean;
  /** The current season, when seasons are on. */
  "season": string;
  /** The player's name. */
  "player.name": string;
  /** The player's level. */
  "player.level": number;
  /** The player's money. */
  "player.bits": number;
  /** The time played, in seconds. */
  "player.seconds": number;
  /** The partners raised. */
  "player.raised": number;
  /** The medals earned. */
  "player.medals": number;
  /** Each medal, 1 if held or 0, as a list of numbers. */
  "player.medals.held": string;
  /** The text key of a medal. */
  "player.medal.<n>.name": string;
  /** A line of a medal's description, as a text key. */
  "player.medal.<n>.line.<n>": string;
  /** The key items held, as a list of numbers. */
  "player.items.held": string;
  /** How many tool slots the player page shows (more than four page). */
  "player.tool.count": number;
  /** A tool slot: id, owned, sprite (a skin sprite), icon, icon_rect, gauge ("3/5" or empty), gauge_full. */
  "player.tool.<n>.<id>": unknown;
  /** The copies of each card, as a list of numbers. */
  "player.cards.copies": string;
  /** The palette a card's image is drawn with. */
  "player.card.<n>.palette": number;
  /** The cells of the evolution chart. */
  "player.chart.count": number;
  /** The species of a chart cell. */
  "player.chart.<n>.id": string;
  /** The name of a chart cell. */
  "player.chart.<n>.name": string;
  /** The level of a chart cell. */
  "player.chart.<n>.level": number;
  /** The image of a chart cell. */
  "player.chart.<n>.source": string;
  /** The position of a chart cell, and the rectangle and palette of its image (index, x, y, u, v, palette). */
  "player.chart.<n>.<id>": number;
  /** A cell a chart cell evolves from; -1 if none. */
  "player.chart.<n>.from.<n>": number;
  /** A cell a chart cell evolves into; -1 if none. */
  "player.chart.<n>.to.<n>": number;
  /** The tables of the detail view (lines, colors, sprites, margins). */
  "player.chart.detail.<id>.<n>.<n>": number;
  /** The detail view's tables are published. */
  "player.chart.detail.layout_ready": boolean;
  /** The cells' from and to lists are published. */
  "player.chart.detail.paths_ready": boolean;
  /** The cells raised so far, as a list of numbers. */
  "player.chart.raised": string;
  /** The species of the Mega step, separated by commas. */
  "player.chart.mega": string;
  /** The partner's species number, -1 for none. */
  "player.chart.partner": number;
  /** The partner's species name. */
  "player.chart.partner_name": string;
  /** Opens the player page on the chart (previews). */
  "player.chart.preview": boolean;
  /** The city's residents, as a list. */
  "player.city.species": string;
  /** The residents' levels, as a list. */
  "player.city.levels": string;
  /** The prosperity points each resident adds, as a list. */
  "player.city.points": string;
  /** Which residents have been recruited, as a list. */
  "player.city.recruited": string;
  /** The residents' species ids, as a list; empty where the rules give a number. */
  "player.city.ids": string;
  /** The residents recruited. */
  "player.city.residents": number;
  /** The residents there are. */
  "player.city.total": number;
  /** The city's prosperity. */
  "player.city.prosperity": number;
  /** Whether the ruleset has player level perks (the Perks tab shows). */
  "player.perks.on": boolean;
  /** The perks player level n (1 to 10) gives, as key=value pairs; empty for none. */
  "player.perks.level.<n>": string;
  /** Goes up each time the evolution requirements below change. */
  "evoreq.version": number;
  /** The evolution requirements are published. */
  "evoreq.ready": boolean;
  /** The natural evolution draws among every qualifying target. */
  "evoreq.random": boolean;
  /** The hours of each evolution step. */
  "evoreq.hours": string;
  /** How the partner stands regarding its evolutions. */
  "evoreq.partner": string;
  /** How the partner meets the requirements of an evolution. */
  "evoreq.partner.<id>": string;
  /** A species' evolution requirements, as ranges. */
  "evoreq.req.<id>": string;
  /** The run has touch buttons: the options page lists their size and opacity. */
  "touch.available": boolean;
  /** The screen's refresh rate can be asked for (Android): the options page lists it. */
  "refresh_rate.available": boolean;
  /** The interfaces offered, ids separated by spaces, default first. */
  "ui_addons": string;
  /** The name of an interface, from its addon.yaml. */
  "ui_addon.name.<id>": string;
  /** Safe mode (--safe-ui or Shift at startup): only the game's interface. */
  "ui_addon.safe": boolean;
  /** How many plugins are offered. */
  "ui_plugins.count": number;
  /** How the game draws: card, compatible (the Vulkan 1.2 path) or processor. */
  "graphics.mode": string;
  /** The graphics device's name. */
  "graphics.gpu": string;
  /** Why the automatic quality chose the look: software, integrated, compatible or slow; empty when it does not choose. */
  "graphics.auto_reason": string;
  /** Whether the player has the island notebook; until then the menu has no entry for it. */
  "notebook.owned": boolean;
  /** Why the chosen interface could not be used; empty if it could. */
  "ui_addon.problem": string;
  /** The file the last screenshot went to; empty when it could not be written. */
  "screenshot.file": string;
  /** The effects on the vote, by id, split by |. */
  "stream.choices": string;
  /** Their votes, in the same order, split by |. */
  "stream.tallies": string;
  /** The seconds left on the vote. */
  "stream.seconds": number;
  /** The last effect fired and the viewer who picked it, split by |; empty before the first. */
  "stream.fired": string;
  /** Whether the game draws without a graphics card (software mode); the notice shows once a run. */
  "software_mode": boolean;
  /** software (no graphics card) or compatible (the card in the Vulkan 1.2 mode); styles for the one notice of the two styles (options.style). */
  "software_notice.kind": string;
  /** Why, as a reason code of docs/architecture/graphics-diagnosis.md; empty if unknown. */
  "software_notice.reason": string;
  /** The reason's values: gpu, adapter, dedicated, driver, minimum and api. */
  "software_notice.<value>": string;
  /** The text key of the notice for an item on the ground or in a chest. */
  "field_item_notice.text": string;
  /** The text key of the item's name; empty for an empty chest. */
  "field_item_notice.item": string;
  /** Whether the notice accepts confirm now: sound, quiet (no sound) or empty (not yet). */
  "field_item_notice.answer": string;
  /** open while shown; closing when the player has answered and the notice closes. */
  "field_item_notice.phase": string;
  /** The text key of the notice for a prize or a change of the partner. */
  "award_notice.lines": string;
  /** The color of the name, as a number. */
  "award_notice.color": number;
  /** The name the notice shows. */
  "award_notice.name": string;
  /** The text key of what was caught. */
  "fishing_notice.text": string;
  /** The text key of the name of what was caught. */
  "fishing_notice.item": string;
  /** The size of what was caught. */
  "fishing_notice.size": number;
  /** What the save indicator says (saving, loading...). */
  "save_indicator.text": string;
  /** How visible the indicator is, from 0 to 1. */
  "save_indicator.opacity": number;
  /** How far the indicator has risen on appearing, from 0 to 1. */
  "save_indicator.lift": number;
  /** Whether the indicator shows the spinning figure. */
  "save_indicator.figure": boolean;
  /** Whether the saving sign shows. */
  "save_indicator.shown": boolean;
  /** Whether the prompt to hold cancel and stop the evolution shows. */
  "evolution_notice.cancel": boolean;
  /** How far the cancel hold has filled, from 0 to 1. */
  "evolution_notice.fill": number;
  /** Whether the once-a-day warning that the partner has little life left shows. */
  "evolution_notice.life": boolean;
  /** The stage of the new form once the evolution scene draws it (1 Fresh to 6 Mega); 0 otherwise. */
  "evolution_notice.stage": number;
  /** Whether the partner is evolving now. */
  "evolution.active": boolean;
  /** Whether the other co-op player's name shows over their head (they are in the window and the field runs). */
  "coop_hud.tag.visible": boolean;
  /** Where the point over the other player's head is, in percent of the window's width. */
  "coop_hud.tag.x": number;
  /** Where the point over the other player's head is, in percent of the window's height. */
  "coop_hud.tag.y": number;
  /** The other player's own name; empty when they are named by a text key. */
  "coop_hud.tag.name": string;
  /** The text key that names the other player without a name of their own (the host, or a guest by number). */
  "coop_hud.tag.name_key": string;
  /** The number that fills {number} in the name's text key. */
  "coop_hud.tag.number": number;
  /** Goes up each time the tag's values change: the tag is drawn again. */
  "coop_hud.tag.revision": number;
  /** Whether the other player can be asked for a trade now (the trade key's hint under the name). */
  "coop_hud.tag.trade": boolean;
  /** Whether the other player's partner is training at the gym now (a line under the name). */
  "coop_hud.tag.training": boolean;
  /** In a room of more than two, whether the tag over another player shows (n 2 and 3; coop_hud.tag.revision redraws them too). */
  "coop_hud.tag.<n>.visible": boolean;
  /** Where that tag's anchor is across the window, in percent. */
  "coop_hud.tag.<n>.x": number;
  /** Where that tag's anchor is down the window, in percent. */
  "coop_hud.tag.<n>.y": number;
  /** That player's own name, or empty. */
  "coop_hud.tag.<n>.name": string;
  /** The text key that names that player when it has no name of its own. */
  "coop_hud.tag.<n>.name_key": string;
  /** The number that fills {number} in that name's text key. */
  "coop_hud.tag.<n>.number": number;
  /** Whether that player can be asked for a trade now (the trade key's hint under the name). */
  "coop_hud.tag.<n>.trade": boolean;
  /** Whether that player's partner is training at the gym now. */
  "coop_hud.tag.<n>.training": boolean;
  /** Whether a co-op notice shows (a few seconds each). */
  "coop_hud.notice.shown": boolean;
  /** The notice's text key; {name} in it stands for the player it is about. */
  "coop_hud.notice.text": string;
  /** The own name of the player the notice is about; empty when named by a text key. */
  "coop_hud.notice.name": string;
  /** The text key that names the player the notice is about, if they have no name. */
  "coop_hud.notice.name_key": string;
  /** The number that fills {number} in that text key. */
  "coop_hud.notice.number": number;
  /** Goes up with each notice and when it goes: the notice is drawn again. */
  "coop_hud.notice.revision": number;
  /** The text key of the zone that {zone} in the notice stands for, or empty. */
  "coop_hud.notice.zone_key": string;
  /** In free roam, whether row n (1 to 3) of the players on other maps shows. */
  "coop_hud.away.<n>.visible": boolean;
  /** That player's own name, or empty. */
  "coop_hud.away.<n>.name": string;
  /** The text key that names that player when it has no name of its own. */
  "coop_hud.away.<n>.name_key": string;
  /** The number that fills {number} in that name's text key. */
  "coop_hud.away.<n>.number": number;
  /** The text key of the name of the map that player stands on. */
  "coop_hud.away.<n>.zone_key": string;
  /** Goes up each time the list of players on other maps changes. */
  "coop_hud.away.revision": number;
  /** Whether the host's battle shows on this co-op guest's screen. */
  "coop_battle.shown": boolean;
  /** This player's part in it: starter (their partner fights and takes their orders), ally (their partner fights beside the starter's and takes their orders) or helper (they help with items and cheers). */
  "coop_battle.role": string;
  /** Where the battle is: intro, fight, victory, end (the end box) or closing. */
  "coop_battle.phase": string;
  /** The order this player's partner follows now (the fighting one's for a helper; a command's number). */
  "coop_battle.command": number;
  /** Whether an item can be thrown now. */
  "coop_battle.bag": boolean;
  /** How many fighters there are: the partner first, then the enemies, then the allies. */
  "coop_battle.fighter_count": number;
  /** The text key of a fighter's species name. */
  "coop_battle.fighter.<n>.name_key": string;
  /** A fighter's HP now. */
  "coop_battle.fighter.<n>.hp": number;
  /** A fighter's most HP. */
  "coop_battle.fighter.<n>.max_hp": number;
  /** Whether a fighter is beaten. */
  "coop_battle.fighter.<n>.down": boolean;
  /** A fighter's MP now. */
  "coop_battle.fighter.<n>.mp": number;
  /** A fighter's most MP. */
  "coop_battle.fighter.<n>.max_mp": number;
  /** Whose side a fighter is on: partner (a player's partner) or enemy. */
  "coop_battle.fighter.<n>.side": string;
  /** Whether a fighter is this player's own partner. */
  "coop_battle.fighter.<n>.mine": boolean;
  /** A fallen partner's revive countdown in seconds; -1 without one. */
  "coop_battle.fighter.<n>.revive_seconds": number;
  /** The fighter this player's items fly to (a partner's number, picked with coop_battle_target); -1 for its own partner (the fighting one for a helper). */
  "coop_battle.target": number;
  /** How many orders this player can give its partner now (none for the helper). */
  "coop_battle.order_count": number;
  /** An order's command number, sent with coop_battle_order. */
  "coop_battle.order.<n>.command": number;
  /** The text key of an order's name. */
  "coop_battle.order.<n>.label_key": string;
  /** How many kinds of items of this player's bag can be thrown in a battle. */
  "coop_battle.item_count": number;
  /** An item's id, sent with coop_battle_item. */
  "coop_battle.item.<n>.id": string;
  /** The text key of an item's name. */
  "coop_battle.item.<n>.name_key": string;
  /** How many of an item this player has. */
  "coop_battle.item.<n>.count": number;
  /** Whether the end box is up and this player waits on the starter to close it. */
  "coop_battle.waiting": boolean;
  /** How the battle ended, for the end box: victory, fled or defeat; empty before it ends. */
  "coop_battle.outcome": string;
  /** The name of the player who started the battle; empty when it has none. */
  "coop_battle.starter.name": string;
  /** Without a name, the text key that names the starter (Host, Guest {number}). */
  "coop_battle.starter.name_key": string;
  /** The number in the starter's name_key text. */
  "coop_battle.starter.number": number;
  /** Goes up each time the values above change: the screen is drawn again. */
  "coop_battle.revision": number;
  /** Whether an item trade with another co-op player shows (an ask or the trade itself). */
  "coop_trade.shown": boolean;
  /** Where the trade is: asking (this player waits for the answer), invited (the other player asks this one), open (both choose) or executing (both are ready: the items change hands). */
  "coop_trade.phase": string;
  /** The other player's own name; empty when named by a text key. */
  "coop_trade.other.name": string;
  /** The text key that names the other player without a name of their own. */
  "coop_trade.other.name_key": string;
  /** The number that fills {number} in that text key. */
  "coop_trade.other.number": number;
  /** How many kinds of items this player's bag holds. */
  "coop_trade.bag_count": number;
  /** A bag item's id, sent with coop_trade_add. */
  "coop_trade.bag.<n>.id": string;
  /** The text key of a bag item's name. */
  "coop_trade.bag.<n>.name_key": string;
  /** How many of a bag item are left out of the offer. */
  "coop_trade.bag.<n>.count": number;
  /** How many of a bag item this player offers. */
  "coop_trade.bag.<n>.offered": number;
  /** Whether a bag item can be given (what can be thrown away). */
  "coop_trade.bag.<n>.tradeable": boolean;
  /** A bag item's use: 0 field, 1 battle, 2 both, 255 none. */
  "coop_trade.bag.<n>.item_color": number;
  /** A bag item's icon image. */
  "coop_trade.bag.<n>.icon": string;
  /** The icon's part of that image. */
  "coop_trade.bag.<n>.icon_rect": string;
  /** How many kinds of items this player offers. */
  "coop_trade.own_count": number;
  /** An offered item's id, sent with coop_trade_take. */
  "coop_trade.own.<n>.id": string;
  /** The text key of an offered item's name. */
  "coop_trade.own.<n>.name_key": string;
  /** How many of an item this player offers. */
  "coop_trade.own.<n>.count": number;
  /** An offered item's use: 0 field, 1 battle, 2 both, 255 none. */
  "coop_trade.own.<n>.item_color": number;
  /** An offered item's icon image. */
  "coop_trade.own.<n>.icon": string;
  /** The icon's part of that image. */
  "coop_trade.own.<n>.icon_rect": string;
  /** How many kinds of items the other player offers. */
  "coop_trade.their_count": number;
  /** An item the other player offers: its id. */
  "coop_trade.their.<n>.id": string;
  /** The text key of that item's name. */
  "coop_trade.their.<n>.name_key": string;
  /** How many of it the other player offers. */
  "coop_trade.their.<n>.count": number;
  /** That item's use: 0 field, 1 battle, 2 both, 255 none. */
  "coop_trade.their.<n>.item_color": number;
  /** That item's icon image. */
  "coop_trade.their.<n>.icon": string;
  /** The icon's part of that image. */
  "coop_trade.their.<n>.icon_rect": string;
  /** Whether this player is ready to trade what is on the table. */
  "coop_trade.own_confirmed": boolean;
  /** Whether the other player is ready; any change of an offer takes both back. */
  "coop_trade.their_confirmed": boolean;
  /** Whether this player can say ready now (something is on the table and its own last change reached the host). */
  "coop_trade.can_confirm": boolean;
  /** Goes up each time the values above change: the screen is drawn again. */
  "coop_trade.revision": number;
  /** Whether a friendly duel's box or the duel's banner shows. */
  "coop_duel.shown": boolean;
  /** What shows: menu (the menu next to another player), asking (this player waits for the answer), invited (another player challenges this one) or watching (the host watches two guests duel). */
  "coop_duel.phase": string;
  /** The other player's own name; empty when named by a text key. */
  "coop_duel.other.name": string;
  /** The text key that names the other player without a name of their own. */
  "coop_duel.other.name_key": string;
  /** The number that fills {number} in that text key. */
  "coop_duel.other.number": number;
  /** The seconds left to answer a challenge before it declines by itself. */
  "coop_duel.seconds": number;
  /** While watching: the first duelist's own name; empty when named by a text key. */
  "coop_duel.first.name": string;
  /** The text key that names the first duelist without a name of their own. */
  "coop_duel.first.name_key": string;
  /** The number that fills {number} in that text key. */
  "coop_duel.first.number": number;
  /** While watching: the second duelist's own name; empty when named by a text key. */
  "coop_duel.second.name": string;
  /** The text key that names the second duelist without a name of their own. */
  "coop_duel.second.name_key": string;
  /** The number that fills {number} in that text key. */
  "coop_duel.second.number": number;
  /** Goes up each time the values above change: the box is drawn again. */
  "coop_duel.revision": number;
  /** The player's money. */
  "money_box.money": number;
  /** The text key of the currency's name. */
  "money_box.bits_key": string;
  /** Goes up each time the values above change: the box is drawn again. */
  "money_box.revision": number;
  /** Where the talk with the carrier is: greeting, list, confirm, choice or farewell. */
  "bird.phase": string;
  /** The text key of the carrier's name; empty on the yes-or-no. */
  "bird.speaker": string;
  /** The player's name, on the yes-or-no. */
  "bird.player": string;
  /** The text key of what the carrier says, or of the yes-or-no's lines. */
  "bird.line_key": string;
  /** The text key of the currency's name. */
  "bird.bits_key": string;
  /** The player's money. */
  "bird.money": number;
  /** The yes-or-no's answer: 0 yes, 1 no. */
  "bird.choice": number;
  /** The destination row the cursor is on. */
  "bird.cursor": number;
  /** How many destinations the list has. */
  "bird.total": number;
  /** The text key of a destination's name. */
  "bird.row.<n>.name": string;
  /** What the trip there costs. */
  "bird.row.<n>.cost": number;
  /** Whether the player can pay for it and the story lets them go (white, not red). */
  "bird.row.<n>.affordable": boolean;
  /** Goes up each time the values above change: the screen is drawn again. */
  "bird.revision": number;
  /** Whether the lives box is opening or closing (the border only). */
  "lives_box.outline": boolean;
  /** How far the border has grown, from 0 to 1. */
  "lives_box.grow": number;
  /** Where it grows from, from 0 to 1 horizontally (the partner). */
  "lives_box.anchor_x": number;
  /** Where it grows from, from 0 to 1 vertically. */
  "lives_box.anchor_y": number;
  /** The lives the partner has left. */
  "lives_box.lives": number;
  /** How many lives fit in the box. */
  "lives_box.slots": number;
  /** Whether the life being lost is still drawn full (it blinks as it is lost). */
  "lives_box.lost_full": boolean;
  /** Goes up each time the values above change. */
  "lives_box.revision": number;
  /** Whether the lives box shows. */
  "lives_box.shown": boolean;
  /** The page the menu opens on: items or status. */
  "partner_menu.start_page": string;
  /** In the field, the kind of item the bag lists (food, hp, mp, medicine; the care menu's rows); empty for every item. */
  "partner_menu.filter": string;
  /** battle for the player's bag in a battle; shortcut when opened from a shortcut (Cancel goes back to the field); empty in the field. */
  "partner_menu.context": string;
  /** The presses of the extra button while the menu is open. */
  "partner_menu.extra_presses": number;
  /** Goes up each time the partner settings below change. */
  "partner.revision": number;
  /** The text key of the species' name. */
  "partner.name": string;
  /** The partner's name. */
  "partner.nickname": string;
  /** Its age in days. */
  "partner.age": number;
  /** Its weight. */
  "partner.weight": number;
  /** The lives it has left. */
  "partner.lives": number;
  /** Its HP now. */
  "partner.hp": number;
  /** Its maximum HP. */
  "partner.max_hp": number;
  /** Its MP now. */
  "partner.mp": number;
  /** Its maximum MP. */
  "partner.max_mp": number;
  /** The HP or MP bar: label, value, min, max. */
  "partner.pool.<n>.<id>": unknown;
  /** The bar of a stat: label, value, min, max. */
  "partner.stat.<n>.<id>": unknown;
  /** The bar of a meter: label, value, min, max, two_tone. */
  "partner.meter.<n>.<id>": unknown;
  /** The conditions in the list. */
  "partner.condition.count": number;
  /** The text key of a condition. */
  "partner.condition.<n>.key": string;
  /** The tiredness bar (status extras): label, value, min, max. */
  "partner.tiredness.<id>": unknown;
  /** Care mistakes (status extras). */
  "partner.care_mistakes": number;
  /** Battles fought (status extras). */
  "partner.battles": number;
  /** Hours lived. */
  "partner.lifetime_hours": number;
  /** Hours since it last changed level. */
  "partner.evolution.hours": number;
  /** Hours from which its level checks for an evolution; -1 if never. */
  "partner.evolution.check_hours": number;
  /** Hours left until its level checks for an evolution, 0 once due; -1 if never. */
  "partner.evolution.hours_left": number;
  /** Its life left is under a day or shorter than the evolution's wait. */
  "partner.life_short": boolean;
  /** Its wake-up and sleep hour and minute (status extras). */
  "partner.awake.<id>": number;
  /** The text key of its favorite food's name. */
  "partner.favorite_food": string;
  /** The weather its species likes (clear, heavy_rain...); empty with weather_effects off. */
  "partner.weather.likes": string;
  /** The weather its species dislikes; empty with weather_effects off. */
  "partner.weather.dislikes": string;
  /** Whether the ruleset has traits; the traits page shows only then. */
  "partner.traits.on": boolean;
  /** The traits in force: those of the forms of its current life while their level limit holds. */
  "partner.trait.count": number;
  /** The trait's id. */
  "partner.trait.<n>.id": string;
  /** The text key of the trait's name (trait_names.<id>, from a pack). */
  "partner.trait.<n>.name": string;
  /** The text key of the trait's description (trait_descs.<id>, from a pack). */
  "partner.trait.<n>.description": string;
  /** The text key of the name of the form it comes from. */
  "partner.trait.<n>.species": string;
  /** Its type. */
  "partner.profile.type": number;
  /** Its species' stage: 1 Fresh, 2 In-Training, 3 Rookie, 4 Champion, 5 Ultimate, 6 Mega. */
  "partner.profile.level": number;
  /** Its activity pattern. */
  "partner.profile.active": number;
  /** A special type; -1 if none. */
  "partner.profile.special.<n>": number;
  /** An equipped move: empty, name, power, mp, range, effect, boosted. */
  "partner.technique.<n>.<id>": unknown;
  /** A move of the grid: name, available, equipped, known, power, mp, range, effect, slot, special, boosted. */
  "partner.technique.choice.<n>.<id>": unknown;
  /** The grid's pages of 56 cells: 1 for the original's; each more holds the techniques packs add (cells 56 onwards). */
  "partner.technique.pages": number;
  /** The specialty of a row past the first page (rows 7 onwards); -1 for an empty row. */
  "partner.technique.row.<n>.special": number;
  /** A specialty a pack's ruleset adds (7 onwards): name (a text key) and icon (an image path, or empty). */
  "partner.specialty.<n>.<id>": string;
  /** Whether the move editing can finish (a damage move is left). */
  "partner.technique.can_finish": boolean;
  /** The text key of the last change's message; empty if there is none. */
  "partner.technique.result": string;
  /** The text key of the last praise or scolding's message. */
  "partner.care_result": string;
  /** Goes up each time the bag settings below change. */
  "bag.revision": number;
  /** The player's money. */
  "bag.money": number;
  /** The bag's slots. */
  "bag.slot.count": number;
  /** A slot: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite, care (the kinds of care it answers: food, hp, mp, medicine). */
  "bag.slot.<n>.<id>": unknown;
  /** The text key of the last bag action's message. */
  "bag.result": string;
  /** The item of the last bag action. */
  "bag.result_item": string;
  /** Whether this bag is a co-op guest's battle bag, whose tab_previous and tab_next pick the partner its item flies to. */
  "bag.throw_pick": boolean;
  /** How many need meters the partner has. */
  "partner.meter.count": number;
  /** Goes up each time the text box below changes. */
  "story_textbox.revision": number;
  /** Whether a text box is open. */
  "story_textbox.open": boolean;
  /** speech (the speaker's box) or sized (a box of its own size). */
  "story_textbox.kind": string;
  /** The text columns of the box of its own size. */
  "story_textbox.columns": number;
  /** The text rows of the box of its own size. */
  "story_textbox.rows": number;
  /** How far the box has opened, from 0 to 1; the text shows at 1. */
  "story_textbox.opening": number;
  /** Where the box grows from, as a fraction of the window's width; -1 if it appears without growing. */
  "story_textbox.origin_x": number;
  /** Where the box grows from, as a fraction of the window's height; -1 if it appears without growing. */
  "story_textbox.origin_y": number;
  /** Whether the page waits for confirmation and shows its prompt. */
  "story_textbox.prompt": boolean;
  /** The row the cursor of a choice is on, from 0; -1 without a choice. */
  "story_textbox.cursor_row": number;
  /** The characters the bar of a choice spans; -1 without a choice. */
  "story_textbox.cursor_columns": number;
  /** How many rows the page has. */
  "story_textbox.row_count": number;
  /** Whether the box is at the top of the window instead of the bottom. */
  "story_textbox.top": boolean;
  /** How many runs of one color a row has. */
  "story_textbox.row.<n>.runs": number;
  /** The text of a run, already in the player's language. */
  "story_textbox.row.<n>.run.<n>.text": string;
  /** The font color of a run, from 0 to 10. */
  "story_textbox.row.<n>.run.<n>.color": number;
  /** The speaker's name (also in the first row); empty if nobody speaks. */
  "story_textbox.speaker": string;
  /** Who speaks: none, player, partner, character or special. */
  "story_textbox.speaker_kind": string;
  /** How many options the visible choice has; 0 without a choice. */
  "story_textbox.options": number;
  /** The row of the choice's first option. */
  "story_textbox.first_option": number;
  /** What the box waits for from the player: page, choice or empty. */
  "story_textbox.input": string;
  /** Counts the pages that have appeared: it changes with each new page. */
  "story_textbox.page": number;
  /** Goes up each time the dialog below changes. */
  "dialog.revision": number;
  /** The text key of what the dialog says. */
  "dialog.text": string;
  /** The save file it talks about and, when a game did not start, why, or empty. */
  "dialog.file": string;
  /** Whether it is a question (yes or no); otherwise a notice (accept). */
  "dialog.question": boolean;
  /** Whether the question starts on yes, like the original's new game one. */
  "dialog.start_on_yes": boolean;
  /** Whether the title screen shows it. */
  "dialog.at_title": boolean;
  /** Goes up each time the naming box below changes. */
  "naming_box.revision": number;
  /** The text key of who is being named. */
  "naming_box.title": string;
  /** The letters the name can have. */
  "naming_box.length": number;
  /** A letter of the typed name; empty if there is none. */
  "naming_box.name.<n>": string;
  /** The rows of the letter grid. */
  "naming_box.rows": number;
  /** The columns of the letter grid. */
  "naming_box.columns": number;
  /** The letter of a grid cell; a space if it is empty. */
  "naming_box.cell.<n>.<n>": string;
  /** The cursor's row in the grid; -1 on a button. */
  "naming_box.cursor_row": number;
  /** The cursor's column in the grid; -1 on a button. */
  "naming_box.cursor_column": number;
  /** The cursor's button: 0 Back, 1 Accept; -1 in the grid. */
  "naming_box.cursor_button": number;
  /** The pages of letters the player's language has (its own, then the Latin one). */
  "naming_box.pages": number;
  /** The page of letters shown, from 0. */
  "naming_box.page": number;
  /** The text key of the shown page's name. */
  "naming_box.page_name": string;
  /** The numbers drawn last, seven values each: the anchor's x and y in percent of the window, the first digit's offset from it in pixels (x, y), the value, the colour and the icon. */
  "field.numbers": string;
  /** Goes up each time those numbers change. */
  "field.numbers.revision": number;
  /** The card's own icon; empty for the game's. */
  "player.card.<n>.icon": string;
  /** The name key of the game variant being played; empty at the title. See options.variant(). */
  "options.variant": string;
  /** Whether the game being played fixes the option. Read it with options.locked(name). */
  "options.locked.<name>": boolean;
  /** Whether the option is fixed at the co-op host's value. Read it with options.follows_host(name). */
  "options.host.<name>": boolean;
  /** Whether the content an option switches is installed; unset for the options that need none. Read it with options.available(name). */
  "options.available.<name>": boolean;
  /** Goes up each time the fighters, the command strip, the finisher or the bag change. */
  "battle.revision": number;
  /** The phase: intro (the opening), fight, victory (the poses), end (the end box) or closing (the strip goes up). */
  "battle.phase": string;
  /** How long a battle frame lasts, for the pace of the end box. */
  "battle.frame_seconds": number;
  /** Whether the battle runs at double speed. */
  "battle.fast": boolean;
  /** How many commands the strip has. */
  "battle.menu.count": number;
  /** The command's number (1 run... 8 to 11 the moves, 12 the finisher). */
  "battle.menu.<n>.command": number;
  /** The text key of the command's or move's name. */
  "battle.menu.<n>.label": string;
  /** The command's icon in the skin's sheets; empty for the finisher. */
  "battle.menu.<n>.icon": string;
  /** Whether the command can be given now. */
  "battle.menu.<n>.available": boolean;
  /** Whether it is the command the partner follows now. */
  "battle.menu.<n>.current": boolean;
  /** The MP the move costs the partner now; 0 for the other commands. */
  "battle.menu.<n>.mp_cost": number;
  /** In a folder battle, the text key of why the move cannot be ordered now (not enough MP, finisher not ready...); empty when it can. */
  "battle.menu.<n>.problem": string;
  /** In a folder battle, a technique's area: around_self, around_target or global; empty when it reaches its target alone. */
  "battle.menu.<n>.area": string;
  /** In a folder battle, whether the technique also hits the partner's own side. */
  "battle.menu.<n>.friendly_fire": boolean;
  /** A technique of a pack's added specialty: that specialty's icon (an image path) to draw instead of the icon's sprite; empty otherwise. */
  "battle.menu.<n>.icon_image": string;
  /** Goes up each time the strip or the partner's bars move, or the icon under the cursor blinks. */
  "battle.menu.motion": number;
  /** The strip's top edge, in lines from the screen's center. */
  "battle.menu.top": number;
  /** The strip's bottom edge. */
  "battle.menu.bottom": number;
  /** Whether the icon under the cursor shows its second frame. */
  "battle.menu.blink": boolean;
  /** The left edge of the partner's HP bar while it enters or leaves. */
  "battle.bars.hp_x": number;
  /** The left edge of the partner's MP bar while it enters or leaves. */
  "battle.bars.mp_x": number;
  /** How many fighters there are: the partner (0, in co-op this player's own) and the enemies. */
  "battle.fighter.count": number;
  /** The text key of its name. */
  "battle.fighter.<n>.name": string;
  /** The text key of its status ailment, or empty. */
  "battle.fighter.<n>.status": string;
  /** A fighter's HP. */
  "battle.fighter.<n>.hp": number;
  /** A fighter's maximum HP. */
  "battle.fighter.<n>.max_hp": number;
  /** A fighter's MP. */
  "battle.fighter.<n>.mp": number;
  /** A fighter's maximum MP. */
  "battle.fighter.<n>.max_mp": number;
  /** Whether it has fainted. */
  "battle.fighter.<n>.fainted": boolean;
  /** Whether its HP bar is shown now (an enemy's, for a while after taking damage). */
  "battle.fighter.<n>.hp_bar": boolean;
  /** Its number in the battle, the one battle.hp_bars names an enemy by. */
  "battle.fighter.<n>.id": number;
  /** A foe's letter (A, B...) when another foe is of its species; empty otherwise. */
  "battle.fighter.<n>.tag": string;
  /** In a Folder battle, whether the next orders aim at this foe. */
  "battle.fighter.<n>.targeted": boolean;
  /** In a Folder battle, whether the active or a waiting order aims at this foe. */
  "battle.fighter.<n>.queued": boolean;
  /** How many other players' partners fight beside the partner (co-op; 0 otherwise). */
  "battle.ally.count": number;
  /** The text key of an ally's name. */
  "battle.ally.<n>.name": string;
  /** The text key of an ally's status ailment, or empty. */
  "battle.ally.<n>.status": string;
  /** An ally's HP. */
  "battle.ally.<n>.hp": number;
  /** An ally's maximum HP. */
  "battle.ally.<n>.max_hp": number;
  /** An ally's MP. */
  "battle.ally.<n>.mp": number;
  /** An ally's maximum MP. */
  "battle.ally.<n>.max_mp": number;
  /** Whether an ally has fainted. */
  "battle.ally.<n>.fainted": boolean;
  /** Always on for an ally. */
  "battle.ally.<n>.hp_bar": boolean;
  /** The countdown to revive a fainted ally; -1 without one. */
  "battle.ally.<n>.revive_seconds": number;
  /** The text key of an ally's current order: its command, its Folder move or stance. */
  "battle.ally.<n>.order": string;
  /** In a co-op guest's battle, whether its next thrown item flies to this ally (tab_previous and tab_next pick it while the bag is open). */
  "battle.ally.<n>.throw_target": boolean;
  /** How much the finisher gauge has charged. */
  "battle.finisher.progress": number;
  /** How much it has to charge to be full. */
  "battle.finisher.goal": number;
  /** Whether the finisher is ready. */
  "battle.finisher.ready": boolean;
  /** Whether the aura, in which each press charges the finisher, lasts. */
  "battle.finisher.charging": boolean;
  /** The aura's charge, as a percentage. */
  "battle.finisher.charge": number;
  /** The charge gauge over the partner during the aura: its top-left corner (x, y as percentages), or empty. */
  "battle.finisher.gauge": string;
  /** The countdown to revive the fainted partner; -1 without one. */
  "battle.revive_seconds": number;
  /** The clock of a cup battle; -1 in the other battles. */
  "battle.match_seconds": number;
  /** The field's weather in this battle (the weather_effects option): clear, cloudy, light_rain, heavy_rain, light_snow, heavy_snow, fog, storm or wind; empty without weather (a map without it, an arena, a cup or a versus battle). */
  "battle.weather.kind": string;
  /** How many specialties the weather favours. */
  "battle.weather.up.count": number;
  /** The name key of a specialty the weather favours (battle.specialty.<n> for a base one). */
  "battle.weather.up.<n>.name": string;
  /** How many specialties the weather hinders. */
  "battle.weather.down.count": number;
  /** The name key of a specialty the weather hinders. */
  "battle.weather.down.<n>.name": string;
  /** Whether the bag can be opened. */
  "battle.bag.available": boolean;
  /** Whether the bag is open over the battle. */
  "battle.bag.open": boolean;
  /** Whether the battle is a Folder battle: the strip gives orders and stances. */
  "battle.folder.active": boolean;
  /** The text key of the active order's move, or empty. */
  "battle.folder.move": string;
  /** The active order's phase: processing, positioning, preparing, executing, recovering or empty. */
  "battle.folder.phase": string;
  /** How far a timed phase is, in percent. */
  "battle.folder.phase_percent": number;
  /** How many orders wait. */
  "battle.folder.queue.count": number;
  /** The text key of a waiting order's move, the next first. */
  "battle.folder.queue.<n>.move": string;
  /** The name key of the foe a waiting order aims at; empty when it aims at none. */
  "battle.folder.queue.<n>.target": string;
  /** The letter of the foe a waiting order aims at (battle.fighter.<n>.tag). */
  "battle.folder.queue.<n>.tag": string;
  /** The name key of the foe the active order aims at; empty when it aims at none. */
  "battle.folder.active_target": string;
  /** The letter of the foe the active order aims at. */
  "battle.folder.active_tag": string;
  /** Whether the active order's technique has thrown what lands: a hit no longer stops it. */
  "battle.folder.committed": boolean;
  /** The stance the partner moves by now: aggressive, hold, distance or guard (hold while the defense is broken). */
  "battle.folder.stance": string;
  /** The seconds the broken defense lasts yet. */
  "battle.folder.broken_seconds": number;
  /** The seconds before another change of stance may apply (0 when none waits); a technique fired from Guard starts it. */
  "battle.folder.stance_delay_seconds": number;
  /** The partner's defense bar: the damage taken lately. */
  "battle.folder.bar": number;
  /** The defense bar's capacity; full, the defense breaks. */
  "battle.folder.bar_max": number;
  /** Whether the partner's defense is broken now. */
  "battle.folder.broken": boolean;
  /** The name key of the foe the next orders aim at; empty without one. */
  "battle.folder.target": string;
  /** The letter of the foe the next orders aim at. */
  "battle.folder.target_tag": string;
  /** For a few seconds after an order ends other than done, the text key of how (cancelled, interrupted, invalid, replaced); empty otherwise. */
  "battle.folder.notice": string;
  /** The move name key of the order the notice tells about. */
  "battle.folder.notice_move": string;
  /** The text key of why that order ended; empty when the ending says it all. */
  "battle.folder.notice_reason": string;
  /** A replaced order's notice: the move name key of the order that took its place. */
  "battle.folder.notice_by": string;
  /** Whether a thrown item is on its way to the partner. */
  "battle.item_in_flight": boolean;
  /** The text key of the result in the end box. */
  "battle.end.outcome": string;
  /** How many lines the end box has. */
  "battle.end.count": number;
  /** The pieces of a line, separated by |: text keys or marks in braces. */
  "battle.end.<n>.parts": string;
  /** The text key of the line's name ({name}). */
  "battle.end.<n>.name": string;
  /** The text key of who it refers to ({subject}). */
  "battle.end.<n>.subject": string;
  /** The line's number ({amount}). */
  "battle.end.<n>.amount": number;
  /** A stat before the gain (HP, MP, attack, defense, speed, brain). */
  "battle.end.stat.<n>.value": number;
  /** That stat's cap. */
  "battle.end.stat.<n>.max": number;
  /** How much that stat goes up. */
  "battle.end.gain.<n>.value": number;
  /** The bits earned. */
  "battle.end.bits": number;
  /** The money with the bits already in. */
  "battle.end.money": number;
  /** The frames before the stats start to go up. */
  "battle.end.count_delay_frames": number;
  /** The frames each line of the end box waits. */
  "battle.end.wait_frames": number;
  /** Goes up each time the battle's opening changes. */
  "battle.intro.revision": number;
  /** The opening's step: anger, banner, burst or done. */
  "battle.intro.step": string;
  /** Whether the anger mark over an enemy is shown. */
  "battle.intro.anger.<n>.shown": boolean;
  /** Where that mark is, as a percentage of the width. */
  "battle.intro.anger.<n>.x": number;
  /** Where that mark is, as a percentage of the height. */
  "battle.intro.anger.<n>.y": number;
  /** The size of the marks, as a percentage. */
  "battle.intro.anger.scale": number;
  /** Whether the mark over a fleeing character is shown. */
  "battle.intro.flee.<n>.shown": boolean;
  /** Where it is, as a percentage of the width. */
  "battle.intro.flee.<n>.x": number;
  /** Where it is, as a percentage of the height. */
  "battle.intro.flee.<n>.y": number;
  /** The banner's flash, from 0 to 2. */
  "battle.intro.flash": number;
  /** The banner's pieces: seven numbers each (x, y, width, height, texture, trail, left). */
  "battle.intro.pieces": string;
  /** Goes up each time the numbers over the fighters change. */
  "battle.damage.revision": number;
  /** The numbers over the fighters: seven values each (x, y, dx, dy, value, color, icon). */
  "battle.damage.numbers": string;
  /** One value per number, in the same order: how its hit's specialty fared (2, 1, 0, -1, -2). */
  "battle.damage.advantages": string;
  /** Goes up each time the enemies' health bars, the markers or the fainted partner's countdown change. */
  "battle.hp_bars.revision": number;
  /** Whether the enemies' health bars are shown for the whole battle. */
  "battle.hp_bars.always": boolean;
  /** The enemies' health bars: nine values each. */
  "battle.hp_bars": string;
  /** The 1P and COM markers of a cup battle between two of the same species: three values each. */
  "battle.markers": string;
  /** The countdown over the fainted partner: seven values, or empty. */
  "battle.death_countdown": string;
  /** The stun signs over the fighters: four values each (left, top, width, height as percentages). */
  "battle.stun_signs": string;
  /** Goes up each time the player's shout changes. */
  "battle.shout.revision": number;
  /** Whether the player's shout is shown. */
  "battle.shout.shown": boolean;
  /** The text key of the shout. */
  "battle.shout.text": string;
  /** Where the shout is anchored, as a percentage of the width. */
  "battle.shout.anchor_x": number;
  /** Where the shout is anchored, as a percentage of the height. */
  "battle.shout.anchor_y": number;
  /** The partner's point from the screen's center. */
  "battle.shout.node_x": number;
  /** The partner's point from the screen's center. */
  "battle.shout.node_y": number;
  /** The shout's line. */
  "battle.shout.y": number;
  /** The shout's hop. */
  "battle.shout.hop": number;
  /** The shout's size. */
  "battle.shout.scale": number;
  /** Goes up each time what is below changes. */
  "tournament_match.revision": number;
  /** Whether it is shown. */
  "tournament_match.shown": boolean;
  /** The name of the fighter in the introduction, as much of it as has come in (already in the language). */
  "tournament_match.name": string;
  /** The name's row. */
  "tournament_match.name_y": number;
  /** Whether the stats box is shown. */
  "tournament_match.stats": boolean;
  /** Whether its numbers are shown. */
  "tournament_match.counted": boolean;
  /** The name of a stat. */
  "tournament_match.stat.<n>.label": string;
  /** The value of a stat. */
  "tournament_match.stat.<n>.value": number;
  /** The width of its bar. */
  "tournament_match.stat.<n>.width": number;
  /** Whether the time-up notice is shown. */
  "tournament_match.time_up": boolean;
  /** The text of that notice. */
  "tournament_match.time_up_label": string;
  /** Whether the damage box is shown. */
  "tournament_match.box": boolean;
  /** The partner's name. */
  "tournament_match.partner": string;
  /** The rival's name. */
  "tournament_match.rival": string;
  /** The title of the damage box. */
  "tournament_match.damage_label": string;
  /** The damage dealt. */
  "tournament_match.dealt": number;
  /** The damage taken. */
  "tournament_match.taken": number;
  /** The height of one of the curtain's 32 columns, from 0 to 240. */
  "tournament_match.wipe.<n>": number;
  /** Goes up each time the versus changes. */
  "versus.revision": number;
  /** The view: menu, host_setup, hosting, join_entry, joining, save_pick, lineup, waiting_lineup, match, intermission, result or error. */
  "versus.view": string;
  /** The row with the focus, or in a battle the command pointed at. */
  "versus.cursor": number;
  /** How many battles the series has. */
  "versus.battles": number;
  /** The row of the chosen series length. */
  "versus.choice": number;
  /** How many series lengths there are. */
  "versus.choices": number;
  /** The number of the chosen arena (its text is versus.arena.<n>). */
  "versus.arena": number;
  /** The row of the chosen arena. */
  "versus.arena_choice": number;
  /** How many arenas there are. */
  "versus.arenas": number;
  /** The room code; empty until there is one. */
  "versus.code": string;
  /** How the connection stands: creating, waiting or connecting. */
  "versus.stage": string;
  /** The code typed so far. */
  "versus.typed": string;
  /** Whether the last code was not valid. */
  "versus.bad_entry": boolean;
  /** How many saves there are to choose from. */
  "versus.saves": number;
  /** The name of the save's player. */
  "versus.save.<n>.player": string;
  /** The partner's name. */
  "versus.save.<n>.nickname": string;
  /** How many partners it has. */
  "versus.save.<n>.partners": number;
  /** Whether it has partners for the whole series. */
  "versus.save.<n>.usable": boolean;
  /** How many partners there are to choose from. */
  "versus.partners": number;
  /** The partner's name. */
  "versus.partner.<n>.name": string;
  /** The text key of its species. */
  "versus.partner.<n>.species": string;
  /** Its stats in a text. */
  "versus.partner.<n>.stats": string;
  /** Whether it is already chosen. */
  "versus.partner.<n>.picked": boolean;
  /** How many partners are chosen. */
  "versus.picks": number;
  /** The name of a chosen one, in order. */
  "versus.pick.<n>.name": string;
  /** The player's side: 0 the host's, 1 the guest's. */
  "versus.local": number;
  /** The battle being shown, from 1. */
  "versus.round": number;
  /** The wins of each side (0 and 1). */
  "versus.wins.<n>": number;
  /** The seconds on the battle's clock. */
  "versus.clock": number;
  /** Whether the rival has sent nothing for a while. */
  "versus.stalled": boolean;
  /** Whether another cancel leaves the versus. */
  "versus.leave_asked": boolean;
  /** Whether the icon pointed at shows its second frame. */
  "versus.blink": boolean;
  /** The HP of a side (0 and 1). */
  "versus.f.<n>.hp": number;
  /** Its maximum HP. */
  "versus.f.<n>.max_hp": number;
  /** Its MP. */
  "versus.f.<n>.mp": number;
  /** Its maximum MP. */
  "versus.f.<n>.max_mp": number;
  /** The lit letters of the finisher, from 0 to 6. */
  "versus.f.<n>.segments": number;
  /** Whether the finisher is ready. */
  "versus.f.<n>.finisher_ready": boolean;
  /** How many commands its strip has. */
  "versus.f.<n>.menu": number;
  /** The command pointed at in its strip (the rival's, its current command). */
  "versus.f.<n>.hover": number;
  /** The icon of a strip command; empty for the finisher. */
  "versus.f.<n>.menu.<n>.icon": string;
  /** The image of a strip technique's added specialty (a pack's), or empty. */
  "versus.f.<n>.menu.<n>.icon_image": string;
  /** The text key of the command pointed at, or empty. */
  "versus.f.<n>.command_name": string;
  /** How many lines what has happened has. */
  "versus.log": number;
  /** The text key of the line. */
  "versus.log.<n>.key": string;
  /** Who. */
  "versus.log.<n>.who": string;
  /** The text key of the move, or empty. */
  "versus.log.<n>.what": string;
  /** How much. */
  "versus.log.<n>.amount": number;
  /** How many battles have been played. */
  "versus.results": number;
  /** How the player did: won, lost or draw. */
  "versus.result.<n>.outcome": string;
  /** Who won the series at the end: you, rival or draw. */
  "versus.winner": string;
  /** The text key of why it stopped. */
  "versus.error_key": string;
  /** The error in its own words. */
  "versus.error_detail": string;
  /** The name of the installed species the error is about, or empty. */
  "versus.error_species": string;
  /** What the arena shows: banner, fight, ending, score or nothing; not present without an arena. */
  "versus.show": string;
  /** The row of the score screen that moves. */
  "versus.score.round": number;
  /** How far it has moved, in the original's pixels. */
  "versus.score.offset": number;
  /** Whether the row's flash is shown. */
  "versus.score.flash": boolean;
  /** The opacity of the fade to black, from 0 to 1. */
  "versus.score.black": number;
  /** How many battles have a result. */
  "versus.score.results": number;
  /** Who won a battle: host, guest or draw. */
  "versus.score.result.<n>": string;
  /** The wins of each side. */
  "versus.score.wins.<n>": number;
  /** The losses of each side. */
  "versus.score.losses.<n>": number;
  /** The face of a side's fighter in a battle (by its species' number). */
  "versus.score.face.<n>.<n>": number;
  /** Goes up each time the online state changes. */
  "online.revision": number;
  /** Whether the rooms screens are open. */
  "online.open": boolean;
  /** Whether the list and the room are the development sample's. */
  "online.sample": boolean;
  /** Whether the switch to the sample rooms is offered (the developer tools are on). */
  "online.sample_offered": boolean;
  /** The public room list: loading, ready or unavailable. */
  "online.list.state": string;
  /** Why the list is unavailable (an error code), or empty. */
  "online.list.error": string;
  /** How many rooms the list has. */
  "online.rooms": number;
  /** The room's id in the list. */
  "online.room.<n>.id": string;
  /** The name its host gave it, or empty. */
  "online.room.<n>.name": string;
  /** The text key of its name when it has no name of its own (the sample rooms). */
  "online.room.<n>.name_key": string;
  /** Its game mode: campaign, versus, training or free. */
  "online.room.<n>.mode": string;
  /** How many players are in it. */
  "online.room.<n>.players": number;
  /** How many players fit. */
  "online.room.<n>.capacity": number;
  /** The round trip to it in milliseconds; -1 when not measured. */
  "online.room.<n>.ping": number;
  /** Whether it can be joined now (waiting, not full, a mode this game plays in rooms). */
  "online.room.<n>.joinable": boolean;
  /** Its join code. */
  "online.room.<n>.code": string;
  /** The host's message, or empty. */
  "online.room.<n>.message": string;
  /** The host's name, or empty. */
  "online.room.<n>.host_name": string;
  /** waiting, full, starting or in_progress (a game under way that takes players). */
  "online.room.<n>.state": string;
  /** The text field taking the keyboard: filter, code, name, or empty. */
  "online.field": string;
  /** What is typed in the room search. */
  "online.filter": string;
  /** What is typed in the room code field. */
  "online.code": string;
  /** How many characters a room code has. */
  "online.code_length": number;
  /** none when the quick match found no room to join; else empty. */
  "online.quick": string;
  /** A step the game did not take (a notice code), or empty. */
  "online.notice": string;
  /** Whether online_retry has a room to ask for again (one was asked for). */
  "online.can_retry": boolean;
  /** The name the other players see (kept in the game's settings). */
  "online.profile.name": string;
  /** Whether the player chose that name (false while it is the default one). */
  "online.profile.named": boolean;
  /** The profile's icon id. */
  "online.profile.icon": string;
  /** Online versus matches won. */
  "online.profile.wins": number;
  /** Online versus matches lost. */
  "online.profile.losses": number;
  /** The name being typed on the profile screen. */
  "online.profile.draft": string;
  /** Rooms connect through the server's relay only, hiding this machine's address. */
  "online.profile.relay_only": boolean;
  /** How many icons a profile can pick from. */
  "online.icons": number;
  /** An icon's id, in the screens' order. */
  "online.icon.<n>.id": string;
  /** How many game modes a room lists. */
  "online.modes": number;
  /** A mode's id, in the screens' order. */
  "online.mode.<n>.id": string;
  /** Whether the mode can be played in rooms now. */
  "online.mode.<n>.available": boolean;
  /** Whether the player is in a room. */
  "online.current.active": boolean;
  /** The room's code; empty until it has one. */
  "online.current.code": string;
  /** The room's name, or empty. */
  "online.current.name": string;
  /** The text key of its name when it has no name of its own. */
  "online.current.name_key": string;
  /** Whether this player hosts it. */
  "online.current.host": boolean;
  /** Whether it is public (in the list) rather than private (by code only). */
  "online.current.listed": boolean;
  /** connecting, open, connected, ready, playing or closed. */
  "online.current.phase": string;
  /** The room's game mode. */
  "online.current.mode": string;
  /** How many players fit. */
  "online.current.capacity": number;
  /** Why it closed or a step failed (an error code or the game's words), or empty. */
  "online.current.error": string;
  /** Whether the host can start now. */
  "online.current.can_start": boolean;
  /** Whether this guest can mark itself ready now. */
  "online.current.can_ready": boolean;
  /** Whether this player is ready. */
  "online.current.ready": boolean;
  /** How many players are in the room. */
  "online.current.members": number;
  /** Whether the room's game is under way (a guest that readies joins it). */
  "online.current.in_progress": boolean;
  /** Whether the room's game, once under way, takes new players (guests coming back to their seat always get in). */
  "online.current.open_to_join": boolean;
  /** The host's co-op difficulty: off, standard, hard, or empty until it is known. */
  "online.current.coop_difficulty": string;
  /** The room's roam: together, free, or empty until it is known. */
  "online.current.coop_roam": string;
  /** The names of the installed species in play that some player lacks or has another version of, or empty. */
  "online.current.species": string;
  /** Whether the host was told of those species, so that its next start plays with them anyway. */
  "online.current.start_anyway": boolean;
  /** A member's name, or empty. */
  "online.member.<n>.name": string;
  /** The text key of a member's name when it has none of its own. */
  "online.member.<n>.name_key": string;
  /** The member's profile icon id, or empty when it has not sent one. */
  "online.member.<n>.icon": string;
  /** Whether the member hosts the room. */
  "online.member.<n>.host": boolean;
  /** Whether the member is ready. */
  "online.member.<n>.ready": boolean;
  /** Whether the member is the player at this machine. */
  "online.member.<n>.local": boolean;
  /** Whether the member's seat is taken while its connection is still being set up. */
  "online.member.<n>.arriving": boolean;
  /** The page the co-op lobby is on: closed, menu, join_entry, hosting, joining, connected or error. */
  "coop.view": "closed" | "menu" | "join_entry" | "hosting" | "joining" | "connected" | "error";
  /** The code of the game this player hosts or joins. */
  "coop.code": string;
  /** The part of a code typed so far. */
  "coop.typed": string;
  /** Why the connection failed, as the id of its message; empty for no failure. */
  "coop.error": string;
  /** Who this player is: host or guest. */
  "coop.role": "host" | "guest";
  /** Whether the players are connected. */
  "coop.connected": boolean;
  /** Whether this player is ready. */
  "coop.local_ready": boolean;
  /** Whether the host is ready, or every guest for the host. */
  "coop.remote_ready": boolean;
  /** Whether the host can start: every guest is ready. */
  "coop.can_start": boolean;
  /** Whether the game has already started. */
  "coop.in_progress": boolean;
  /** Whether new players can still join. */
  "coop.open_to_join": boolean;
  /** Goes up each time the score, the bag or the achievements change. */
  "poop_care.revision": number;
  /** Whether the poop cleanup is on (the poop_cleanup option). */
  "poop_care.on": boolean;
  /** Whether the player has the bag and scoop. */
  "poop_care.kit": boolean;
  /** What the action key does here: scoop next to a pile, throw next to a bin, or empty. */
  "poop_care.prompt": string;
  /** Where the pile or bin of the prompt is, as a fraction of the window's width, or -1. */
  "poop_care.prompt_x": number;
  /** Where the pile or bin of the prompt is, as a fraction of the window's height, or -1. */
  "poop_care.prompt_y": number;
  /** Where the field hint points while no prompt is up: pile (the nearest pile, while the bag has room), bin (the nearest bin, while the bag holds any) or empty. */
  "poop_care.hint": string;
  /** Where the hint's arrow goes, on a ring around the player, as a fraction of the window's width, or -1. */
  "poop_care.hint_x": number;
  /** Where the hint's arrow goes as a fraction of the window's height, or -1. */
  "poop_care.hint_y": number;
  /** The hint's direction on the window, in degrees clockwise from the right. */
  "poop_care.hint_angle": number;
  /** How many piles the bag holds now. */
  "poop_care.bag": number;
  /** How many piles the bag holds at most. */
  "poop_care.capacity": number;
  /** The carer score, never below 0. */
  "poop_care.score": number;
  /** The text key of the carer level. */
  "poop_care.level": string;
  /** The carer level, from 0 (novice) to 4 (master carer). */
  "poop_care.level_index": number;
  /** The score the current level starts at. */
  "poop_care.level_from": number;
  /** The score the next level starts at, or -1 at the top level. */
  "poop_care.level_next": number;
  /** How far the score is toward the next level, from 0 to 100. */
  "poop_care.progress": number;
  /** Whether the player holds the master title. */
  "poop_care.title": boolean;
  /** The last points won (positive) or lost (negative). */
  "poop_care.popup": number;
  /** Goes up each time points are won or lost. */
  "poop_care.popup_revision": number;
  /** How many achievements there are. */
  "poop_care.achievement.count": number;
  /** The achievement's id. */
  "poop_care.achievement.<n>.id": string;
  /** Whether the achievement is unlocked. */
  "poop_care.achievement.<n>.held": boolean;
  /** Whether it is the partner's own, of its current life. */
  "poop_care.achievement.<n>.partner": boolean;
  /** How far the counter of an achievement that counts something is, capped at its goal; -1 for one without a counter. */
  "poop_care.achievement.<n>.progress": number;
  /** The count that unlocks it (piles, bags emptied in File City, clean days, or the piles the partner left for Always Clean); -1 for one without a counter. */
  "poop_care.achievement.<n>.goal": number;
  /** How many fixed items the achievement's reward has (0 without a reward). */
  "poop_care.achievement.<n>.reward.count": number;
  /** The text key of a reward item. */
  "poop_care.achievement.<n>.reward.<i>.name": string;
  /** How many of that item. */
  "poop_care.achievement.<n>.reward.<i>.count": number;
  /** How many surprise gifts the reward draws. */
  "poop_care.achievement.<n>.reward.gifts": number;
  /** The bits the reward pays the player. */
  "poop_care.achievement.<n>.reward.bits": number;
  /** The happiness the reward gives the partner. */
  "poop_care.achievement.<n>.reward.happiness": number;
  /** How many achievements earlier partners kept. */
  "poop_care.legacy.count": number;
  /** The text key of the earlier partner's species. */
  "poop_care.legacy.<n>.species": string;
  /** Which life it was, from 1. */
  "poop_care.legacy.<n>.life": number;
  /** The achievement's id. */
  "poop_care.legacy.<n>.id": string;
  /** The clean streak: the days in a row with none of the partner's poop left on the ground. */
  "poop_care.streak": number;
  /** The days of the next streak prize, or -1 past the last one. */
  "poop_care.streak_next": number;
  /** The text key of the next carer level, whose prize the rest tell, or empty at the top level. */
  "poop_care.next_reward.level": string;
  /** How many fixed items the next level's prize has. */
  "poop_care.next_reward.count": number;
  /** The text key of the prize's item. */
  "poop_care.next_reward.<n>.name": string;
  /** How many of that item. */
  "poop_care.next_reward.<n>.count": number;
  /** How many surprise gifts the prize draws (a missing card, an evolution item or a rare item). */
  "poop_care.next_reward.gifts": number;
  /** The bits the prize pays the player. */
  "poop_care.next_reward.bits": number;
  /** The happiness the prize gives the partner. */
  "poop_care.next_reward.happiness": number;
  /** The bag's new size from that level on, or 0 when it stays. */
  "poop_care.next_reward.bag_size": number;
  /** Whether that level gives the carer title. */
  "poop_care.next_reward.title": boolean;
  /** Whether a notice is shown now. */
  "poop_care.toast.shown": boolean;
  /** The notice's text key. */
  "poop_care.toast.key": string;
  /** The text key the notice's {name} stands for, or empty. */
  "poop_care.toast.name": string;
  /** The text key the notice's {thing} stands for, or empty. */
  "poop_care.toast.thing": string;
  /** The notice's {number}. */
  "poop_care.toast.number": number;
  /** Goes up each time a new notice is shown. */
  "poop_care.toast.revision": number;
  /** Goes up each time the title's settings change. */
  "save.revision": number;
  /** Whether there is a save to continue. */
  "save.can_continue": boolean;
  /** Whether a save has finished the story, so a new game plus can start. */
  "save.cleared": boolean;
  /** Whether the title starts at its first screen, which waits for a button. */
  "title.boot": boolean;
  /** Whether it asks for an interface before that screen. */
  "title.skin_first": boolean;
  /** Whether that question was just answered, so the first screen shows at once. */
  "title.after_skin_picker": boolean;
  /** Whether it asks for the language before that screen. */
  "title.language_first": boolean;
  /** Whether the title comes right after the story's ending. */
  "title.after_ending": boolean;
  /** The hour of the player's computer as the title shows, 0 to 23. */
  "title.hour": number;
  /** Whether the title opens to go back to the co-op lobby. */
  "title.resume_coop": boolean;
  /** How the last save in the game ended: saved, not_saved or failed; empty while there is none. */
  "save.last_result": string;
  /** Goes up each time the list changes. */
  "save.slots.revision": number;
  /** What the slots are listed for: new, erase or continue. */
  "save.slots.mode": "new" | "erase" | "continue";
  /** How many slots the list has. */
  "save.slots": number;
  /** How many of the slots are the player's. */
  "save.slots.manual": number;
  /** How many of the slots are recovery points or old autosaves. */
  "save.slots.autosave": number;
  /** The slot saved last, from 0; -1 for none. */
  "save.slots.newest": number;
  /** Whether it is a slot of the player's or an autosave. */
  "save.slot.<n>.kind": "slot" | "autosave";
  /** The slot's number among its kind. */
  "save.slot.<n>.number": number;
  /** What it holds: empty, damaged, newer (from a newer version), saved or pack (its packs are missing). */
  "save.slot.<n>.state": "empty" | "damaged" | "newer" | "saved" | "pack";
  /** The id of the missing pack; empty for none. */
  "save.slot.<n>.pack": string;
  /** The partner's own name. */
  "save.slot.<n>.nickname": string;
  /** The id of the partner's species. */
  "save.slot.<n>.species": string;
  /** The text key of that species. */
  "save.slot.<n>.species_key": string;
  /** The id of the map it was saved on. */
  "save.slot.<n>.map": string;
  /** The text key of that map. */
  "save.slot.<n>.map_key": string;
  /** The id of its game mode. */
  "save.slot.<n>.mode": string;
  /** The text key of that mode. */
  "save.slot.<n>.mode_key": string;
  /** The code of its randomized run; empty for none. */
  "save.slot.<n>.randomizer": string;
  /** How long it was played. */
  "save.slot.<n>.play_seconds": number;
  /** The day it was saved, as YYYY-MM-DD. */
  "save.slot.<n>.updated": string;
  /** Goes up each time the list changes. */
  "new_game_mode.revision": number;
  /** How many modes there are to choose. */
  "new_game_mode.count": number;
  /** The mode's id, sent with new_game_mode. */
  "new_game_mode.<n>.id": string;
  /** The text key of its name. */
  "new_game_mode.<n>.name": string;
  /** The text key of its description. */
  "new_game_mode.<n>.description": string;
  /** Goes up each time what is below changes. */
  "new_game_rules.revision": number;
  /** Whether the page offers the sixth stage. */
  "new_game_rules.mega": boolean;
  /** Whether the page offers every species as a partner. */
  "new_game_rules.all": boolean;
  /** Goes up each time what is below changes. */
  "new_game_randomizer.revision": number;
  /** Whether anything of the run is randomized. */
  "new_game_randomizer.active": boolean;
  /** Whether the evolutions are. */
  "new_game_randomizer.evolutions": boolean;
  /** The chance to learn a move after a battle: original, 25, 50, 75 or 100. */
  "new_game_randomizer.learn": string;
  /** Whether the first partner is random. */
  "new_game_randomizer.starter": boolean;
  /** Whether the enemies are. */
  "new_game_randomizer.enemies": boolean;
  /** Whether the items on the ground are. */
  "new_game_randomizer.items": boolean;
  /** Whether the enemies' drops are. */
  "new_game_randomizer.drops": boolean;
  /** The run's seed. */
  "new_game_randomizer.seed": string;
  /** The code that gives the same run to someone else. */
  "new_game_randomizer.code": string;
  /** Whether the seed takes the letters the player types. */
  "new_game_randomizer.editing": boolean;
  /** The seed as typed so far. */
  "new_game_randomizer.draft": string;
  /** Whether what was pasted is not a seed or a code. */
  "new_game_randomizer.invalid": boolean;
  /** Whether the player waits for the co-op game's morning instead of choosing. */
  "sleep_menu.waiting": boolean;
  /** How long until that morning; -1 when it is not known. */
  "sleep_menu.wait_seconds": number;
  /** Goes up each time what is below changes. */
  "gym.revision": number;
  /** What shows: 0 nothing, 1 the outline growing or shrinking, 2 the box. */
  "gym.box.state": number;
  /** The outline's left side. */
  "gym.box.x": number;
  /** The outline's top side. */
  "gym.box.y": number;
  /** The outline's width. */
  "gym.box.w": number;
  /** The outline's height. */
  "gym.box.h": number;
  /** The text key of a stat's name. */
  "gym.stat.<n>.label": string;
  /** The stat as it counts up. */
  "gym.stat.<n>.value": number;
  /** What is left to count into it. */
  "gym.stat.<n>.gain": number;
  /** Whether the session changed it: 1 yes, 0 no. */
  "gym.stat.<n>.changed": number;
  /** The value of a full bar. */
  "gym.stat.<n>.max": number;
  /** How many lines the box under it has. */
  "gym.notice.count": number;
  /** Whether that box says a move was learned: 1 yes, 0 no. */
  "gym.notice.move": number;
  /** The text key of a line. */
  "gym.notice.<n>.text": string;
  /** How far down the box it is. */
  "gym.notice.<n>.row": number;
  /** Whether it is an order's words: 1 yes, 0 no. */
  "gym.notice.<n>.order": number;
  /** Goes up each time a training session ends. */
  "gym.session.revision": number;
  /** How many sessions ended since the game started. */
  "gym.session.count": number;
  /** The id of the course. */
  "gym.session.course": string;
  /** How long the session took. */
  "gym.session.frames": number;
  /** How far the partner got from its spot. */
  "gym.session.max_offset": number;
  /** How far the partner walked. */
  "gym.session.path": number;
  /** What the session gave to a stat. */
  "gym.session.gain.<id>": number;
  /** Goes up each time what is below changes. */
  "gym.slots.revision": number;
  /** What shows: 0 nothing, 1 the outline growing or shrinking, 2 the machine. */
  "gym.slots.box.state": number;
  /** The outline's left side. */
  "gym.slots.box.x": number;
  /** The outline's top side. */
  "gym.slots.box.y": number;
  /** The outline's width. */
  "gym.slots.box.w": number;
  /** The outline's height. */
  "gym.slots.box.h": number;
  /** The symbol a reel shows two cells above the line, from 1 to 7. */
  "gym.slots.<n>.row0": number;
  /** The symbol above the line. */
  "gym.slots.<n>.row1": number;
  /** The symbol on the line. */
  "gym.slots.<n>.row2": number;
  /** The symbol below the line. */
  "gym.slots.<n>.row3": number;
  /** How far down the reel is drawn. */
  "gym.slots.<n>.offset": number;
  /** What the reels multiply the gains by, in tenths; -1 until they stop. */
  "gym.slots.payout": number;
  /** Goes up each time what is below changes. */
  "save_machine.revision": number;
  /** The view the machine is on: closed, register, slots, confirm_register, no_slot, in_training, devolve, rite, intro, save_question or save_dialog. */
  "save_machine.view": "closed" | "register" | "slots" | "confirm_register" | "no_slot" | "in_training" | "devolve" | "rite" | "intro" | "save_question" | "save_dialog";
  /** The registration slot chosen last, from 0. */
  "save_machine.chosen_slot": number;
  /** How many registration slots there are. */
  "save_machine.slots": number;
  /** The partner's own name. */
  "save_machine.name": string;
  /** The text key of the partner's species. */
  "save_machine.species": string;
  /** Its HP as it would be registered. */
  "save_machine.hp": number;
  /** Its MP. */
  "save_machine.mp": number;
  /** Its offense. */
  "save_machine.offense": number;
  /** Its defense. */
  "save_machine.defense": number;
  /** The text key of one of its equipped moves; empty for none. */
  "save_machine.technique.<n>.name": string;
  /** The text key of the form the devolve view goes back to; empty for none. */
  "save_machine.devolve_species": string;
  /** Whether a registration slot is taken. */
  "save_machine.slot.<n>.taken": boolean;
  /** The name of the partner registered in it. */
  "save_machine.slot.<n>.name": string;
  /** The text key of that partner's species. */
  "save_machine.slot.<n>.species": string;
  /** The text key of the line of the save_dialog and intro views. */
  "save_machine.dialog_text": string;
  /** The name of the save the line speaks of. */
  "save_machine.dialog_file": string;
  /** Whether the line is a yes-or-no question. */
  "save_machine.dialog_question": boolean;
  /** Whether the cursor starts on yes. */
  "save_machine.dialog_start_on_yes": boolean;
  /** How many eggs the box has, at most 8. */
  "egg_box_eggs": number;
  /** The base egg the first egg looks like, from 0 to 3. */
  "egg_box_egg_1_shell": number;
  /** The first egg's own icon; empty for none. */
  "egg_box_egg_1_icon": string;
  /** The base egg the second egg looks like, from 0 to 3. */
  "egg_box_egg_2_shell": number;
  /** The second egg's own icon; empty for none. */
  "egg_box_egg_2_icon": string;
  /** The base egg the third egg looks like, from 0 to 3. */
  "egg_box_egg_3_shell": number;
  /** The third egg's own icon; empty for none. */
  "egg_box_egg_3_icon": string;
  /** The base egg the fourth egg looks like, from 0 to 3. */
  "egg_box_egg_4_shell": number;
  /** The fourth egg's own icon; empty for none. */
  "egg_box_egg_4_icon": string;
  /** The base egg the fifth egg looks like, from 0 to 3. */
  "egg_box_egg_5_shell": number;
  /** The fifth egg's own icon; empty for none. */
  "egg_box_egg_5_icon": string;
  /** The base egg the sixth egg looks like, from 0 to 3. */
  "egg_box_egg_6_shell": number;
  /** The sixth egg's own icon; empty for none. */
  "egg_box_egg_6_icon": string;
  /** The base egg the seventh egg looks like, from 0 to 3. */
  "egg_box_egg_7_shell": number;
  /** The seventh egg's own icon; empty for none. */
  "egg_box_egg_7_icon": string;
  /** The base egg the eighth egg looks like, from 0 to 3. */
  "egg_box_egg_8_shell": number;
  /** The eighth egg's own icon; empty for none. */
  "egg_box_egg_8_icon": string;
  /** How many medals data/medals lists, the packs' ones included. */
  "collections.medals.count": number;
  /** Which medals the player holds, in the table's order: 1 held, 0 not ("1,0,0"). */
  "collections.medals.held": string;
  /** How many cups the list shows with the current filter. */
  "collections.cups.count": number;
  /** The cup list's filter: all, today, not_won, added or curling. */
  "collections.cups.filter": string;
  /** The text key of the receptionist's line when the counter turns a cup down; empty for none. */
  "collections.notice": string;
  /** How many times the counter turned a cup down: a new line shows when it grows. */
  "collections.notice_count": number;
  /** The medal's name, a text key or plain text. */
  "collections.medal.<n>.name": string;
  /** One of the three lines of its description, a text key or plain text. */
  "collections.medal.<n>.line.<n>": string;
  /** Its picture; empty for a base medal, which the game turns in 3D. */
  "collections.medal.<n>.picture": string;
  /** Whether a pack adds it. */
  "collections.medal.<n>.added": boolean;
  /** The base medal's number, from 0; -1 for an added one. */
  "collections.medal.<n>.index": number;
  /** Whether it stays secret until it is held. */
  "collections.medal.<n>.hidden": boolean;
  /** The hint a secret medal shows, a text key or plain text; empty for none. */
  "collections.medal.<n>.hint": string;
  /** How far its conditions are, as kind=done/goal joined by commas. */
  "collections.medal.<n>.progress": string;
  /** How far its tiers are, as id=done/goal joined by commas; empty for none. */
  "collections.medal.<n>.tiers": string;
  /** The tint of the highest tier reached; empty for none. */
  "collections.medal.<n>.tint": string;
  /** The cup's id, sent with collections_enter_cup. */
  "collections.cup.<n>.id": string;
  /** Its name, a text key or plain text. */
  "collections.cup.<n>.name": string;
  /** Its grade. */
  "collections.cup.<n>.grade": string;
  /** Its banner image; empty for none. */
  "collections.cup.<n>.banner": string;
  /** Whether a pack adds it. */
  "collections.cup.<n>.added": boolean;
  /** Whether the player won it. */
  "collections.cup.<n>.won": boolean;
  /** Whether it is held today. */
  "collections.cup.<n>.today": boolean;
  /** Whether it is held tomorrow. */
  "collections.cup.<n>.tomorrow": boolean;
  /** Whether the partner may enter it now. */
  "collections.cup.<n>.admits": boolean;
  /** Whether it says who may enter. */
  "collections.cup.<n>.entry": boolean;
  /** The stages it admits, joined by commas; empty for all. */
  "collections.cup.<n>.stages": string;
  /** The attributes it admits, joined by commas; empty for all. */
  "collections.cup.<n>.attributes": string;
  /** The specialties it admits, joined by commas; empty for all. */
  "collections.cup.<n>.specialties": string;
  /** How many species it names as admitted; 0 for no limit. */
  "collections.cup.<n>.species": number;
  /** Whether it is played as curling. */
  "collections.cup.<n>.curling": boolean;
  /** The curling match it plays: singles, doubles, free_for_all or empty. */
  "collections.cup.<n>.mode": string;
  /** How many teams its curling has; 0 for none. */
  "collections.cup.<n>.teams": number;
  /** Goes up each time what is below changes. */
  "calendar.revision": number;
  /** Whether the city has its arena; before that, only the known cups held elsewhere are listed. */
  "calendar.arena_open": boolean;
  /** The name of the partner's species. */
  "calendar.partner": string;
  /** How many days the year has. */
  "calendar.days": number;
  /** The cups held on a day of the year, from 1: their numbers in the list below, joined by commas; empty for none. */
  "calendar.day.<n>.cups": string;
  /** How many cups the list has, the packs' ones included. */
  "calendar.cups": number;
  /** What the player knows of a cup: unknown (nothing else of it is told), closed, open or won. */
  "calendar.cup.<n>.state": string;
  /** Its name, a text key or plain text. */
  "calendar.cup.<n>.name": string;
  /** The base cup's number, from 0, for its emblem; -1 for a pack's cup or an unknown one. */
  "calendar.cup.<n>.index": number;
  /** Its grade. */
  "calendar.cup.<n>.grade": string;
  /** A pack's cup's banner image; empty for none. */
  "calendar.cup.<n>.banner": string;
  /** Whether the partner's species may enter it, open or not. */
  "calendar.cup.<n>.admits": boolean;
  /** How many of its rivals live in the city. */
  "calendar.cup.<n>.rivals": number;
  /** How many it asks for before it opens; 0 when it asks for none. */
  "calendar.cup.<n>.rivals_needed": number;
  /** How many of the residents it asks for by name live in the city. */
  "calendar.cup.<n>.recruits": number;
  /** How many of those it asks for; 0 when it asks for none. */
  "calendar.cup.<n>.recruits_needed": number;
  /** Whether it asks for the Grade A cup won. */
  "calendar.cup.<n>.grade_a_needed": boolean;
  /** Whether that cup is won. */
  "calendar.cup.<n>.grade_a_won": boolean;
  /** The cup the partner is entered in, by its number in the list; -1 for none. */
  "calendar.signed": number;
  /** The day of the year of that entry, from 1; 0 for none. */
  "calendar.signed_day": number;
  /** The last minute of the day that takes entries for that day's cups; from then on the entered one goes in. The day before takes them at any time. */
  "calendar.sign_up_until": number;
  /** The last minute of the day the entered one can go in. */
  "calendar.enter_until": number;
  /** Goes up each time what is below changes. */
  "notebook.revision": number;
  /** The notebook's own title. */
  "notebook.title": string;
  /** The line for an entry that still has a hint to ask for. */
  "notebook.ask": string;
  /** The picture of the map the entries are placed on. */
  "notebook.map": string;
  /** The map's title. */
  "notebook.map_title": string;
  /** How many goals the notebook has now. */
  "notebook.goals": number;
  /** The goal it is open at, from 1; the settings below are that goal's. */
  "notebook.goal": number;
  /** The small light drawing of each goal, from 1, for the tab that opens it; empty for none. */
  "notebook.tab.<n>.icon": string;
  /** The goal's title. */
  "notebook.goal.title": string;
  /** The word stamped on a finished entry. */
  "notebook.goal.stamp": string;
  /** A picture of the goal itself; empty for none. */
  "notebook.goal.picture": string;
  /** The goal itself is reached; it can take more than its entries. */
  "notebook.goal.finished": boolean;
  /** How many of its entries are finished. */
  "notebook.done": number;
  /** How many counts the goal has. */
  "notebook.tallies": number;
  /** What a count is of, from 1. */
  "notebook.tally.<n>.label": string;
  /** Where the count is; it can go past its goal. */
  "notebook.tally.<n>.count": number;
  /** The number the count must reach; 1 is a condition that holds or not. */
  "notebook.tally.<n>.goal": number;
  /** How many entries the goal has, up to 6, the most important first. */
  "notebook.entries": number;
  /** An entry's id, from 1. */
  "notebook.entry.<n>.id": string;
  /** What is known of it: 0 nothing (a question mark), 1 a rumour (pencil), 2 where (ink), 3 what to do (colour), 4 finished (colour and stamp). */
  "notebook.entry.<n>.level": number;
  /** The level the player last saw here; below the level, the page plays the change once. */
  "notebook.entry.<n>.seen": number;
  /** Its name, from level 3; empty before. */
  "notebook.entry.<n>.name": string;
  /** The name of its place, from level 2; empty before. */
  "notebook.entry.<n>.place": string;
  /** The hints written down, 1 to 3; empty for one not told. A finished entry has the three. */
  "notebook.entry.<n>.note.<n>": string;
  /** The common name of its drawings: add _pen, _ink, _col, _sil, _head, _pola, _foto or _acu and .webp. */
  "notebook.entry.<n>.drawing": string;
  /** Its place on the map's picture, 0 at the left to 1 at the right. */
  "notebook.entry.<n>.x": number;
  /** Its place on the map's picture, 0 at the top to 1 at the bottom. */
  "notebook.entry.<n>.y": number;
  /** How many places there are to choose. */
  "exploration_places": number;
  /** The place the story takes now, from 0; -1 for none. */
  "exploration_story": number;
  /** The text key of a place's name. */
  "exploration_place_name.<n>": string;
  /** The id of its map. */
  "exploration_place_map.<n>": string;
  /** How many baits the list has. */
  "fishing_baits": number;
  /** The text key of a bait's name. */
  "fishing_bait_name.<n>": string;
  /** How many of it the bag holds. */
  "fishing_bait_count.<n>": number;
  /** How tight the line is, from 0 (slack) to 1 (about to break). */
  "fishing_hud.tension": number;
  /** Goes up each time what is below changes. */
  "world_map.revision": number;
  /** How many times the map was opened. */
  "world_map.opened": number;
  /** The painted map. */
  "world_map.image": string;
  /** The image's width over its height. */
  "world_map.aspect": number;
  /** The text key of the place the player is in. */
  "world_map.here_key": string;
  /** The text key of the area it belongs to; empty for none. */
  "world_map.area_key": string;
  /** Whether the player's marker shows. */
  "world_map.marker": boolean;
  /** Where the marker is, across the map. */
  "world_map.marker_x": number;
  /** Where the marker is, down the map. */
  "world_map.marker_y": number;
  /** How many areas the map has. */
  "world_map.regions": number;
  /** The text key of an area's name. */
  "world_map.region.<n>.name": string;
  /** Where its name goes, across the map. */
  "world_map.region.<n>.x": number;
  /** Where its name goes, down the map. */
  "world_map.region.<n>.y": number;
  /** Whether the player has been there. */
  "world_map.region.<n>.known": boolean;
  /** Whether the player is there. */
  "world_map.region.<n>.here": boolean;
  /** Whether an exit of the player's place leads there. */
  "world_map.region.<n>.exit": boolean;
  /** How many exits the player's place has. */
  "world_map.exits": number;
  /** The text key of the place an exit leads to. */
  "world_map.exit.<n>.name": string;
  /** The text key of that place's area; empty when it is this one or has the same name. */
  "world_map.exit.<n>.area": string;
  /** How many players of the co-op game the map shows. */
  "world_map.players": number;
  /** The player's id, sent with world_map_go_to. */
  "world_map.player.<n>.id": number;
  /** The player's own name; empty when named by a text key. */
  "world_map.player.<n>.name": string;
  /** The text key that names a player without a name of their own. */
  "world_map.player.<n>.name_key": string;
  /** The number that fills {number} in that text key. */
  "world_map.player.<n>.number": number;
  /** Where the player is, across the map. */
  "world_map.player.<n>.x": number;
  /** Where the player is, down the map. */
  "world_map.player.<n>.y": number;
  /** Whether the player is in a battle. */
  "world_map.player.<n>.fighting": boolean;
  /** Whether this player may go to that one now. */
  "world_map.player.<n>.go": boolean;
  /** What the map shows: the lands, the zones of one or the places of a zone. */
  "world_map.level": "world" | "island" | "zone";
  /** Whether there is more than one land to see. */
  "world_map.world": boolean;
  /** The text key of the land the player is on. */
  "world_map.land_key": string;
  /** The text key of the zone in view; empty when the player has not been there. */
  "world_map.zone_key": string;
  /** Goes up each time the names or the marks over the map change; world_map.pan_x and pan_y move them all. */
  "world_map.view_revision": number;
  /** How far down the document the map starts; under zero with the menus in a panel of their own. */
  "world_map.top": number;
  /** Where the corner of the chart is, across the screen: the names and marks go from there. */
  "world_map.pan_x": number;
  /** Where the corner of the chart is, down the screen. */
  "world_map.pan_y": number;
  /** How many names the map shows. */
  "world_map.labels": number;
  /** The text key of a name. */
  "world_map.label.<n>.name": string;
  /** Whether it names a zone. */
  "world_map.label.<n>.zone": boolean;
  /** Where its middle is, across from the chart's corner. */
  "world_map.label.<n>.x": number;
  /** Where its middle is, down from the chart's corner. */
  "world_map.label.<n>.y": number;
  /** How tall its letters are. */
  "world_map.label.<n>.size": number;
  /** Whether what the player looks for leaves it out. */
  "world_map.label.<n>.dim": boolean;
  /** How many services the map marks over its points. */
  "world_map.badges": number;
  /** The service a badge stands for. */
  "world_map.badge.<n>.service": "toilet" | "shop" | "save" | "bird" | "arena" | "restaurant" | "cards" | "training" | "boat" | "drinks" | "fishing" | "play" | "visited";
  /** Where its middle is, across from the chart's corner. */
  "world_map.badge.<n>.x": number;
  /** Where its middle is, down from the chart's corner. */
  "world_map.badge.<n>.y": number;
  /** Whether it is one the player looks for. */
  "world_map.badge.<n>.found": boolean;
  /** The species of the player's partner, whose portrait marks where the player is; empty for none. */
  "world_map.partner": string;
  /** The text key of where the player is, as the level names it. */
  "world_map.me_key": string;
  /** Whether the player's plate says it whole; it shrinks to the name after a while. */
  "world_map.me_full": boolean;
  /** Whether the player's plate shows: not while the pointed point's takes its place or no side of the mark is free. */
  "world_map.me_plate": boolean;
  /** Where the player's plate goes, across from the chart's corner: its top left corner, on the free side of the mark. */
  "world_map.me_plate_x": number;
  /** Where the player's plate goes, down from the chart's corner: its top left corner, on the free side of the mark. */
  "world_map.me_plate_y": number;
  /** Where the player is, across from the chart's corner. */
  "world_map.me_x": number;
  /** Where the player is, down from the chart's corner. */
  "world_map.me_y": number;
  /** Whether the player has set a goal. */
  "world_map.goal": boolean;
  /** Where the goal is, across from the chart's corner. */
  "world_map.goal_x": number;
  /** Where the goal is, down from the chart's corner. */
  "world_map.goal_y": number;
  /** Whether a plate tells of the pointed point: not when its card is open or there is no room. */
  "world_map.plate": boolean;
  /** Where it goes, across from the chart's corner: its top left corner, clear of the panels. */
  "world_map.plate_x": number;
  /** Where it goes, down from the chart's corner: its top left corner, clear of the panels. */
  "world_map.plate_y": number;
  /** The text key of the pointed point's name; empty when it is not known. */
  "world_map.plate_key": string;
  /** What is told under the name. */
  "world_map.plate_note": "land" | "visited" | "all_visited" | "some" | "plain" | "next" | "unknown" | "unvisited" | "below" | "inside";
  /** How many of its places, or of its zones, the player has been to. */
  "world_map.plate_done": number;
  /** How many it has. */
  "world_map.plate_total": number;
  /** The services the player knows there, with commas between. */
  "world_map.plate_services": string;
  /** The text key of the place it lies under or inside, or of its zone; empty for none. */
  "world_map.plate_of": string;
  /** What the open card tells of. */
  "world_map.card": "none" | "land" | "zone" | "place";
  /** The text key of the card's name; empty when it is not known. */
  "world_map.card_key": string;
  /** What is told under the name. */
  "world_map.card_note": "land" | "visited" | "all_visited" | "some" | "plain" | "next" | "unknown" | "unvisited" | "below" | "inside";
  /** How many of its places, or of its zones, the player has been to. */
  "world_map.card_done": number;
  /** How many it has. */
  "world_map.card_total": number;
  /** The services the player knows there, with commas between. */
  "world_map.card_services": string;
  /** The text key of the place it lies under or inside, or of its zone; empty for none. */
  "world_map.card_of": string;
  /** The text key of the card's description; empty for none. */
  "world_map.card_about": string;
  /** How many maps the card's place has. */
  "world_map.card_maps": number;
  /** What the card's goal button does. */
  "world_map.card_goal": "none" | "set" | "clear";
  /** Whether the card has a button to go in. */
  "world_map.card_enter": boolean;
  /** The row of the player of the co-op game who is there; -1 for none. */
  "world_map.card_player": number;
  /** Whether the bird flies to the card's place. */
  "world_map.card_bird": boolean;
  /** How many exits the card's place has. */
  "world_map.ways": number;
  /** The text key of where an exit leads; empty when it is not known. */
  "world_map.way.<n>.name": string;
  /** How the exit goes. */
  "world_map.way.<n>.kind": "walk" | "maze" | "mine" | "tunnel" | "boat" | "bird" | "lift" | "fall" | "inside";
  /** The side it leaves by. */
  "world_map.way.<n>.side": "east" | "southeast" | "south" | "southwest" | "west" | "northwest" | "north" | "northeast";
  /** Whether there is a way to the goal. */
  "world_map.route": boolean;
  /** The text key of the goal's name; empty when it is not known. */
  "world_map.route_key": string;
  /** How many screens away the goal is. */
  "world_map.route_steps": number;
  /** The ways the route takes other than on foot, with commas between. */
  "world_map.route_kinds": string;
  /** Whether the filters are open. */
  "world_map.filters_open": boolean;
  /** How many filters there are. */
  "world_map.filters": number;
  /** What a filter looks for. */
  "world_map.filter.<n>.id": "toilet" | "shop" | "save" | "bird" | "arena" | "restaurant" | "cards" | "training" | "boat" | "drinks" | "fishing" | "play" | "visited";
  /** How many of the places the player knows have it. */
  "world_map.filter.<n>.count": number;
  /** Whether it is on. */
  "world_map.filter.<n>.on": boolean;
  /** Whether the keys are on it. */
  "world_map.filter.<n>.focus": boolean;
  /** Whether the search is open. */
  "world_map.search_open": boolean;
  /** What the player wrote in the search. */
  "world_map.search_text": string;
  /** How many places the search found. */
  "world_map.results": number;
  /** The text key of a place it found. */
  "world_map.result.<n>.name": string;
  /** The text key of its zone; empty when it is a zone. */
  "world_map.result.<n>.zone": string;
  /** Whether the keys are on it. */
  "world_map.result.<n>.focus": boolean;
  /** How many letters are shown to write with the pad: those that may come next. */
  "world_map.letters": number;
  /** One of the letters; it may be a space. */
  "world_map.letter.<n>.text": string;
  /** Whether the pad is on it. */
  "world_map.letter.<n>.focus": boolean;
  /** Whether the legend is open. */
  "world_map.legend_open": boolean;
  /** Whether some place lies below another one, for the legend. */
  "world_map.below": boolean;
  /** The text key of a line to show for a moment. */
  "world_map.notice": string;
  /** How many of those there have been. */
  "world_map.notices": number;
  /** How many names the document measures (world_map.names). */
  "world_map.names": number;
  /** The id of a zone, a place or a service. */
  "world_map.name.<n>.id": string;
  /** The text key of its name. */
  "world_map.name.<n>.key": string;
  /** The species of the player's partner; empty when it is not known. */
  "world_map.player.<n>.partner": string;
  /** Whether the map shows where the player is at this level. */
  "world_map.player.<n>.shown": boolean;
  /** Whether confirm goes to that player. */
  "world_map.player.<n>.picked": boolean;
  /** Where the player is, across from the chart's corner. */
  "world_map.player.<n>.left": number;
  /** Where the player is, down from the chart's corner. */
  "world_map.player.<n>.top": number;
  /** Goes up each time what is below changes. */
  "shop.revision": number;
  /** The step the shop is on: closed, talk, choice, list, amount or description. */
  "shop.phase": "closed" | "talk" | "choice" | "list" | "amount" | "description";
  /** What the list does: buy or sell. */
  "shop.mode": "buy" | "sell";
  /** The text key of the shopkeeper's line. */
  "shop.line_key": string;
  /** How many answers the shopkeeper's question has: 3, or 2 in a shop that only buys. */
  "shop.choice_count": number;
  /** The text key of the currency's name. */
  "shop.bits_key": string;
  /** The money the player has. */
  "shop.money": number;
  /** Whether the money box shows. */
  "shop.bits_shown": boolean;
  /** The money the partner's discount saved. */
  "shop.saved": number;
  /** The row whose description box is up; -1 for none. */
  "shop.described": number;
  /** How many rows the list has. */
  "shop.rows": number;
  /** The text key of a row's item. */
  "shop.row.<n>.name": string;
  /** What one costs, or what the shop gives for it. */
  "shop.row.<n>.price": number;
  /** How many of it the bag holds in the sell list; 0 in the buy list. */
  "shop.row.<n>.count": number;
  /** How many of it the bag holds. */
  "shop.row.<n>.owned": number;
  /** Whether it can be bought or sold now. */
  "shop.row.<n>.enabled": boolean;
  /** Whether it is the partner's favourite food. */
  "shop.row.<n>.favorite": boolean;
  /** The text key of its description. */
  "shop.row.<n>.description": string;
  /** The text key of the name that fills {species} in its description; empty for none. */
  "shop.row.<n>.description_species": string;
  /** The text key of the item in the amount box. */
  "shop.amount.name": string;
  /** What one of it costs or gives. */
  "shop.amount.price": number;
  /** The amount chosen. */
  "shop.amount.value": number;
  /** The largest amount. */
  "shop.amount.max": number;
  /** How much a big step changes the amount. */
  "shop.amount.step": number;
  /** What the amount costs or gives. */
  "shop.amount.total": number;
  /** How many of it the bag holds. */
  "shop.amount.owned": number;
  /** The money left after the trade. */
  "shop.amount.money_after": number;
  /** Goes up each time what is below changes. */
  "shop_haggle.revision": number;
  /** Whether a customer is at the counter; the customer's values below come only then. */
  "shop_haggle.shown": boolean;
  /** The profit made so far. */
  "shop_haggle.tally": number;
  /** The profit of a perfect line. */
  "shop_haggle.goal": number;
  /** The profit from which the job pays better. */
  "shop_haggle.better_pay": number;
  /** The profit from which the shopkeeper joins the city. */
  "shop_haggle.joins": number;
  /** The profit from which the job gives its bonus item. */
  "shop_haggle.bonus": number;
  /** The customer at the counter, from 0. */
  "shop_haggle.customer": number;
  /** How many customers the job has. */
  "shop_haggle.customers": number;
  /** The text key of the customer's species. */
  "shop_haggle.species": string;
  /** The image that holds the customer's sprite. */
  "shop_haggle.species_icon": string;
  /** The sprite's part of that image. */
  "shop_haggle.species_icon_rect": string;
  /** The text key of the customer's character. */
  "shop_haggle.character": string;
  /** The character's id, for the skins' classes. */
  "shop_haggle.character_name": string;
  /** The text key of the customer's mood. */
  "shop_haggle.mood": string;
  /** The mood's id, for the skins' classes. */
  "shop_haggle.mood_name": string;
  /** The offers the customer still takes. */
  "shop_haggle.patience": number;
  /** The patience the customer came with. */
  "shop_haggle.patience_max": number;
  /** Whether the player already chatted with the customer. */
  "shop_haggle.talked": boolean;
  /** Whether the player can chat with the customer now. */
  "shop_haggle.can_talk": boolean;
  /** The text key of the item the customer wants. */
  "shop_haggle.item": string;
  /** The item's icon image. */
  "shop_haggle.item_icon": string;
  /** The icon's part of that image. */
  "shop_haggle.item_icon_rect": string;
  /** The row of the regular price. */
  "shop_haggle.regular_level": number;
  /** The item's regular price. */
  "shop_haggle.regular_price": number;
  /** The face the last offer got; -1 before the first. */
  "shop_haggle.face": number;
  /** The id of the reaction the last offer got; empty before the first. */
  "shop_haggle.reaction": string;
  /** How many prices the item has. */
  "shop_haggle.rows": number;
  /** A price, from the dearest. */
  "shop_haggle.row.<n>.price": number;
  /** What selling at it adds to the profit. */
  "shop_haggle.row.<n>.profit": number;
  /** How likely the customer is to take it. */
  "shop_haggle.row.<n>.chance": number;
  /** The id of the likely reaction. */
  "shop_haggle.row.<n>.reaction": string;
  /** The likely reaction's face. */
  "shop_haggle.row.<n>.face": number;
  /** Whether it was already offered and refused. */
  "shop_haggle.row.<n>.offered": boolean;
  /** How many offers this customer got. */
  "shop_haggle.offers": number;
  /** The price of an offer. */
  "shop_haggle.offer.<n>.price": number;
  /** The id of the reaction it got. */
  "shop_haggle.offer.<n>.reaction": string;
  /** That reaction's face. */
  "shop_haggle.offer.<n>.face": number;
  /** Goes up each time what is below changes. */
  "shop_job_rules.revision": number;
  /** Whether the job is the improved one, with haggling. */
  "shop_job_rules.improved": boolean;
  /** How many customers the job has. */
  "shop_job_rules.customers": number;
  /** The patience the customer must have left to chat. */
  "shop_job_rules.talk_needs": number;
  /** The profit from which the job pays better. */
  "shop_job_rules.better_pay": number;
  /** The profit from which the shopkeeper joins the city. */
  "shop_job_rules.joins": number;
  /** The profit from which the job gives its bonus item; 0 for no bonus. */
  "shop_job_rules.bonus": number;
  /** The text key of the bonus item; empty for none. */
  "shop_job_rules.bonus_item": string;
  /** The bonus item's icon image. */
  "shop_job_rules.bonus_icon": string;
  /** The icon's part of that image. */
  "shop_job_rules.bonus_icon_rect": string;
  /** Goes up each time what is below changes. */
  "card_shop.revision": number;
  /** The step the card shop is on: closed, talk, list, confirm, amount, packs (how many packs) or summary (the cards they gave). */
  "card_shop.phase": "closed" | "talk" | "list" | "confirm" | "amount" | "packs" | "summary";
  /** What the shop does: buy, sell or packs (several packs at once). */
  "card_shop.mode": "buy" | "sell" | "packs";
  /** The text key of the shopkeeper's name. */
  "card_shop.speaker": string;
  /** The text key of what the shopkeeper says. */
  "card_shop.line_key": string;
  /** The text key of the yes-or-no: the question, then the two answers on one line. */
  "card_shop.confirm_key": string;
  /** The answer the cursor is on: 0 yes, 1 no. */
  "card_shop.choice": number;
  /** How many rows the list has. */
  "card_shop.total": number;
  /** The first row shown. */
  "card_shop.top": number;
  /** The row of those shown the cursor is on. */
  "card_shop.cursor": number;
  /** The card's name in a shown row, already in the language; empty past the end. */
  "card_shop.row.<n>.name": string;
  /** What it costs or gives. */
  "card_shop.row.<n>.price": number;
  /** How many the player has. */
  "card_shop.row.<n>.count": number;
  /** The card's rarity; -1 for an empty row. */
  "card_shop.row.<n>.rarity": number;
  /** How the row is written: new, stuck (it cannot be picked) or empty. */
  "card_shop.row.<n>.ink": string;
  /** The card in the amount box, already in the language. */
  "card_shop.amount.name": string;
  /** Its rarity. */
  "card_shop.amount.rarity": number;
  /** What one gives. */
  "card_shop.amount.price": number;
  /** The amount chosen. */
  "card_shop.amount.value": number;
  /** What the amount gives. */
  "card_shop.amount.total": number;
  /** How many packs are chosen. */
  "card_shop.packs.value": number;
  /** The most packs the player can buy. */
  "card_shop.packs.most": number;
  /** What a pack costs. */
  "card_shop.packs.price": number;
  /** What the packs cost. */
  "card_shop.packs.total": number;
  /** How many packs were opened. */
  "card_shop.packs.opened": number;
  /** How many cards they gave. */
  "card_shop.packs.cards": number;
  /** How many of those cards are new. */
  "card_shop.packs.new": number;
  /** Goes up each time what is below changes. */
  "merit_shop.revision": number;
  /** The step the exchange is on: closed, greeting, choice, card_list, card_worth, card_choice, item_list, item_choice, card_amount or item_amount. */
  "merit_shop.phase": "closed" | "greeting" | "choice" | "card_list" | "card_worth" | "card_choice" | "item_list" | "item_choice" | "card_amount" | "item_amount";
  /** What the list shows: cards, items or empty for no list. */
  "merit_shop.list": string;
  /** The text key of the shopkeeper's name; empty while the player chooses. */
  "merit_shop.speaker": string;
  /** The player's name while the player chooses; empty otherwise. */
  "merit_shop.player": string;
  /** The text key of what is said. */
  "merit_shop.line_key": string;
  /** What the picked card is worth, for the line's {shopvar}. */
  "merit_shop.shopvar": number;
  /** The answer the cursor is on, from 0. */
  "merit_shop.choice": number;
  /** Whether the points box shows. */
  "merit_shop.points_shown": boolean;
  /** The text key of the points' name. */
  "merit_shop.points_key": string;
  /** The merit points the player has. */
  "merit_shop.points": number;
  /** How many rows the list has. */
  "merit_shop.total": number;
  /** How many of those rows hold a card or an item. */
  "merit_shop.held": number;
  /** The first row shown. */
  "merit_shop.top": number;
  /** The row of those shown the cursor is on. */
  "merit_shop.cursor": number;
  /** What a shown row holds: a card's name, already in the language, or an item's text key. */
  "merit_shop.row.<n>.name": string;
  /** How many copies of the card the player has, or the item's price in points. */
  "merit_shop.row.<n>.value": number;
  /** The card's rarity; -1 for none. */
  "merit_shop.row.<n>.rarity": number;
  /** Whether it cannot be picked. */
  "merit_shop.row.<n>.stuck": boolean;
  /** The item's icon image; empty for none. */
  "merit_shop.row.<n>.icon": string;
  /** The icon's part of that image. */
  "merit_shop.row.<n>.icon_rect": string;
  /** What the amount box trades, as in the rows. */
  "merit_shop.amount.name": string;
  /** The amount chosen. */
  "merit_shop.amount.value": number;
  /** The largest amount. */
  "merit_shop.amount.most": number;
  /** Goes up each time what is below changes. */
  "item_keeper.revision": number;
  /** The step the keeper is on: closed, ask, choice, windows, description or farewell. */
  "item_keeper.phase": "closed" | "ask" | "choice" | "windows" | "description" | "farewell";
  /** The text key of the keeper's name; empty for none. */
  "item_keeper.speaker": string;
  /** The text key of what the keeper says. */
  "item_keeper.line_key": string;
  /** The text key of the yes-or-no's line. */
  "item_keeper.choices_key": string;
  /** The answer the cursor is on, from 0. */
  "item_keeper.choice": number;
  /** The window the cursor is on: 0 the keeper's, 1 the bag's. */
  "item_keeper.side": number;
  /** The text key of the described item's text; empty for none. */
  "item_keeper.description_key": string;
  /** The text key of the name that fills {species} in that text; empty for none. */
  "item_keeper.description_species_key": string;
  /** How many rows the keeper's window has. */
  "item_keeper.kept.total": number;
  /** Its first row shown. */
  "item_keeper.kept.top": number;
  /** The row of those shown its cursor is on. */
  "item_keeper.kept.cursor": number;
  /** The text key of the item in a shown row of the keeper's window; empty for none. */
  "item_keeper.kept.<n>.name": string;
  /** How many of it the keeper holds. */
  "item_keeper.kept.<n>.count": number;
  /** Whether it can go to the bag. */
  "item_keeper.kept.<n>.movable": boolean;
  /** Its icon image. */
  "item_keeper.kept.<n>.icon": string;
  /** The icon's part of that image. */
  "item_keeper.kept.<n>.icon_rect": string;
  /** How many rows the bag's window has. */
  "item_keeper.bag.total": number;
  /** Its first row shown. */
  "item_keeper.bag.top": number;
  /** The row of those shown its cursor is on. */
  "item_keeper.bag.cursor": number;
  /** The text key of the item in a shown row of the bag's window; empty for none. */
  "item_keeper.bag.<n>.name": string;
  /** How many of it the bag holds. */
  "item_keeper.bag.<n>.count": number;
  /** Whether it can go to the keeper. */
  "item_keeper.bag.<n>.movable": boolean;
  /** Its icon image. */
  "item_keeper.bag.<n>.icon": string;
  /** The icon's part of that image. */
  "item_keeper.bag.<n>.icon_rect": string;
  /** Goes up each time what is below changes. */
  "jukebox.revision": number;
  /** The step the jukebox is on: closed, greeting, list or farewell. */
  "jukebox.phase": "closed" | "greeting" | "list" | "farewell";
  /** The text key of the owner's name; empty for none. */
  "jukebox.speaker": string;
  /** The text key of what the owner says. */
  "jukebox.line_key": string;
  /** The text key of the song that plays, for the owner's line; empty for none. */
  "jukebox.chosen_key": string;
  /** How many songs the list has. */
  "jukebox.total": number;
  /** The first row shown. */
  "jukebox.top": number;
  /** The row of those shown the cursor is on. */
  "jukebox.cursor": number;
  /** The song's number in a shown row; 0 for none. */
  "jukebox.row.<n>.number": number;
  /** The text key of its name; empty for none. */
  "jukebox.row.<n>.name": string;
  /** Whether it plays now. */
  "jukebox.row.<n>.playing": boolean;
  /** Goes up each time what is below changes. */
  "trade.revision": number;
  /** The step the trade is on: closed, greeting, list, confirm, choice, thanks, bag_full, farewell or amount. */
  "trade.phase": "closed" | "greeting" | "list" | "confirm" | "choice" | "thanks" | "bag_full" | "farewell" | "amount";
  /** The text key of the trader's name; empty while the player chooses. */
  "trade.speaker": string;
  /** The player's name while the player chooses; empty otherwise. */
  "trade.player": string;
  /** The text key of what the trader says, or of the yes-or-no's lines. */
  "trade.line_key": string;
  /** The text key of the item the line names; empty for none. */
  "trade.offered_key": string;
  /** The text key of the two columns' titles. */
  "trade.label_key": string;
  /** The answer the cursor is on, from 0. */
  "trade.choice": number;
  /** How many trades the list has. */
  "trade.total": number;
  /** The trade the cursor is on. */
  "trade.cursor": number;
  /** The text key of the item the player gives. */
  "trade.row.<n>.give": string;
  /** The text key of the item the player gets. */
  "trade.row.<n>.get": string;
  /** Whether the player has the item to give. */
  "trade.row.<n>.owned": boolean;
  /** Whether the trade was already made. */
  "trade.row.<n>.traded": boolean;
  /** The amount chosen. */
  "trade.amount.value": number;
  /** The largest amount. */
  "trade.amount.most": number;
  /** Goes up each time what is below changes. */
  "discard.revision": number;
  /** The step the box is on: closed, list, confirm or description. */
  "discard.phase": "closed" | "list" | "confirm" | "description";
  /** How many items the list has. */
  "discard.total": number;
  /** The first row shown. */
  "discard.top": number;
  /** The row of those shown the cursor is on. */
  "discard.cursor": number;
  /** The answer the cursor is on: 0 yes, 1 no. */
  "discard.choice": number;
  /** The text key of the yes-or-no: the question, then the two answers on one line. */
  "discard.confirm_key": string;
  /** Whether cancel closes the box. */
  "discard.cancellable": boolean;
  /** The text key of the described item's text; empty for none. */
  "discard.description_key": string;
  /** The text key of the name that fills {species} in that text; empty for none. */
  "discard.description_species_key": string;
  /** The text key of the item in a shown row; empty for none. */
  "discard.row.<n>.name": string;
  /** How many of it the bag holds. */
  "discard.row.<n>.count": number;
  /** Whether it can be thrown away. */
  "discard.row.<n>.choosable": boolean;
  /** Its icon image. */
  "discard.row.<n>.icon": string;
  /** The icon's part of that image. */
  "discard.row.<n>.icon_rect": string;
  /** Goes up each time what is below changes. */
  "tournament_schedule.revision": number;
  /** The step the registration is on: closed, schedule, peek, question or choice. */
  "tournament_schedule.phase": "closed" | "schedule" | "peek" | "question" | "choice";
  /** The schedule's title, already in the language. */
  "tournament_schedule.title": string;
  /** Whether the packs add cups, listed on their own page. */
  "tournament_schedule.pack_cups": boolean;
  /** The column the cursor is on. */
  "tournament_schedule.column": number;
  /** The row the cursor is on. */
  "tournament_schedule.row": number;
  /** The day over a column. */
  "tournament_schedule.day.<n>": string;
  /** The grade of the cup in a cell, by column and row; empty for none. */
  "tournament_schedule.cell.<n>.<n>.grade": string;
  /** How the cell is: open, closed, overlevel (the partner is too strong) or empty. */
  "tournament_schedule.cell.<n>.<n>.state": string;
  /** How many lines the box with the cup's text has. */
  "tournament_schedule.info.rows": number;
  /** How many pieces of one colour a line has. */
  "tournament_schedule.info.<n>.runs": number;
  /** A piece's text, already in the language. */
  "tournament_schedule.info.<n>.run.<n>.text": string;
  /** A piece's colour. */
  "tournament_schedule.info.<n>.run.<n>.color": number;
  /** How many lines the box with the question has. */
  "tournament_schedule.talk.rows": number;
  /** How many pieces of one colour a line has. */
  "tournament_schedule.talk.<n>.runs": number;
  /** A piece's text, already in the language. */
  "tournament_schedule.talk.<n>.run.<n>.text": string;
  /** A piece's colour. */
  "tournament_schedule.talk.<n>.run.<n>.color": number;
  /** The line of the question the cursor is on; -1 for none. */
  "tournament_schedule.talk_cursor": number;
  /** Goes up each time what is below changes. */
  "tournament_bracket.revision": number;
  /** The step the bracket is on: hidden, intro, board or tail. */
  "tournament_bracket.phase": "hidden" | "intro" | "board" | "tail";
  /** How dark the board is, from 0 to 128. */
  "tournament_bracket.fade": number;
  /** How lit the introduction's card is, from 0 to 128. */
  "tournament_bracket.card": number;
  /** How dark the introduction's shade is, from 0 to 128. */
  "tournament_bracket.shade": number;
  /** Whether the introduction shows. */
  "tournament_bracket.intro": boolean;
  /** How black the screen is, from 0 to 1. */
  "tournament_bracket.blackout": number;
  /** The board's image. */
  "tournament_bracket.board": string;
  /** The card's image; empty for none. */
  "tournament_bracket.card_src": string;
  /** The cup's name, already in the language. */
  "tournament_bracket.cup": string;
  /** The round's name, already in the language; empty in the introduction. */
  "tournament_bracket.label": string;
  /** A fighter's species, already in the language. */
  "tournament_bracket.slot.<n>.name": string;
  /** Where its sprite is, across. */
  "tournament_bracket.slot.<n>.x": number;
  /** Where its sprite is, down. */
  "tournament_bracket.slot.<n>.y": number;
  /** The image that holds the sprite. */
  "tournament_bracket.slot.<n>.src": string;
  /** The sprite's part of that image. */
  "tournament_bracket.slot.<n>.rect": string;
  /** Whether it is drawn mirrored. */
  "tournament_bracket.slot.<n>.flip": boolean;
  /** How many shots fly. */
  "tournament_bracket.shots": number;
  /** Where a shot is, across. */
  "tournament_bracket.shot.<n>.x": number;
  /** Where a shot is, down. */
  "tournament_bracket.shot.<n>.y": number;
  /** The image that holds the shot. */
  "tournament_bracket.shot.<n>.src": string;
  /** The shot's part of that image. */
  "tournament_bracket.shot.<n>.rect": string;
  /** Whether it is drawn mirrored. */
  "tournament_bracket.shot.<n>.flip": boolean;
  /** Whether it is drawn twice as big. */
  "tournament_bracket.shot.<n>.doubled": boolean;
  /** How many flashes show. */
  "tournament_bracket.flashes": number;
  /** Where a flash is, across. */
  "tournament_bracket.flash.<n>.x": number;
  /** Where a flash is, down. */
  "tournament_bracket.flash.<n>.y": number;
  /** The image that holds the flash. */
  "tournament_bracket.flash_src": string;
  /** The flash's part of that image. */
  "tournament_bracket.flash_rect": string;
  /** The tens digit of the player's score. */
  "curling_hud.score_0_tens": number;
  /** The units digit of the player's score. */
  "curling_hud.score_0_units": number;
  /** The tens digit of the rival's score. */
  "curling_hud.score_1_tens": number;
  /** The units digit of the rival's score. */
  "curling_hud.score_1_units": number;
  /** Whether the match is against the second rival: 1 yes, 0 no. */
  "curling_hud.second": number;
  /** Whether the start sign shows: 1 yes, 0 no. */
  "curling_hud.ready": number;
  /** The team whose power gauge shows; -1 for none. */
  "curling_hud.gauge_team": number;
  /** How many marks of the gauge are lit. */
  "curling_hud.chevrons": number;
  /** The team whose hand points at its stones; -1 for none. */
  "curling_hud.hand_team": number;
  /** The stone it points at. */
  "curling_hud.hand_row": number;
  /** The opening question's option: 0 play, 1 rules; -1 when it is closed. */
  "curling_hud.prompt": number;
  /** The text key of the open page of rules; empty when it is closed. */
  "curling_hud.hint_name": string;
  /** The text key of its first line. */
  "curling_hud.hint_1": string;
  /** The text key of its second line. */
  "curling_hud.hint_2": string;
  /** The text key of its third line. */
  "curling_hud.hint_3": string;
  /** Goes up each time the tally below changes. */
  "curling_recruit.revision": number;
  /** Whether the tally shows. */
  "curling_recruit.shown": boolean;
  /** The player's points. */
  "curling_recruit.player": number;
  /** The rival's points. */
  "curling_recruit.opponent": number;
  /** The throws the player has left. */
  "curling_recruit.player_throws": number;
  /** The throws the rival has left. */
  "curling_recruit.opponent_throws": number;
  /** Whether a perfect match is still possible. */
  "curling_recruit.perfect": boolean;
  /** Whether the match is one of a cup. */
  "curling_cup.shown": boolean;
  /** Whether the table shows, between two matches. */
  "curling_cup.standings": boolean;
  /** The cup's name, a text key or plain text. */
  "curling_cup.name": string;
  /** The match being played, from 1; between two, how many were played. */
  "curling_cup.match": number;
  /** How many matches the cup has. */
  "curling_cup.matches": number;
  /** How many teams the table has. */
  "curling_cup.rows": number;
  /** A team of the table, from the leader; 0 is the player's. */
  "curling_cup.row.<n>.team": number;
  /** The matches it won. */
  "curling_cup.row.<n>.won": number;
  /** Its points. */
  "curling_cup.row.<n>.points": number;
  /** How the player stands: next, champion or out; empty during a match. */
  "curling_cup.result": string;
  /** The rival team of the next match. */
  "curling_cup.next": number;
  /** The text key of the part the slot wears; empty for the base tamer's. */
  "tamer_look.part.<slot>": string;
  /** How many looks the slot offers, the base tamer's included. */
  "tamer_look.choices.<slot>": number;
  /** The page's rows in order, each as group/action (movement/move_up), separated by spaces. */
  "controls.actions": string;
  /** The action's keys and mouse buttons (key:space mouse:middle), the one the prompts show first; empty for none. */
  "controls.keyboard.<action>": string;
  /** The action's gamepad controls (gamepad:south gamepad:left_stick_up), the one the prompts show first. */
  "controls.gamepad.<action>": string;
  /** Whether the player changed the action's controls. */
  "controls.changed.<action>": boolean;
  /** Whether any action's controls differ from the game's. */
  "controls.any_changed": boolean;
  /** The action waiting for its new control, while the next key or button is taken for it; empty otherwise. */
  "controls.capture": string;
  /** The column that waits: keyboard or gamepad. */
  "controls.capture_side": string;
  /** The whole seconds left before the wait ends by itself. */
  "controls.capture_seconds": number;
  /** The control just pressed that something else has; empty when there is nothing to tell. */
  "controls.taken": string;
  /** The actions that have it, separated by spaces; empty for a control the game keeps for itself. */
  "controls.taken_by": string;
  /** Whether those actions can take the old control in exchange (controls_swap). */
  "controls.can_swap": boolean;
  /** Whether a game is open; over the title only the switches show. */
  "dev_menu.game": boolean;
  /** How many entries a list has. */
  "dev_menu.<id>.count": number;
  /** An entry's id. */
  "dev_menu.<id>.<n>.id": string;
  /** The text key of its name. */
  "dev_menu.<id>.<n>.name": string;
  /** The text key that tells the entry from another with its name, with {name} and {number}; empty for the name alone. */
  "dev_menu.<id>.<n>.form": string;
  /** The number that fills {number} in that text key. */
  "dev_menu.<id>.<n>.number": number;
  /** Whether the banner that says the game runs on stand-in assets shows. */
  "dev_assets_banner": boolean;
  /** What was written to filter the lists by. */
  "dev_menu.filter": string;
  /** Whether the keyboard writes the filter now. */
  "dev_menu.filtering": boolean;
  /** Counts up when one of the game's values the menu shows changed. */
  "dev_menu.revision": number;
  /** Counts up once the game ran the lines sent and every value below is the one they left. */
  "dev_menu.answer": number;
  /** The entry's picture; empty for none. */
  "dev_menu.<id>.<n>.picture": string;
  /** The part of the picture that is the entry's; empty for all of it. */
  "dev_menu.<id>.<n>.picture_rect": string;
  /** The group the page picks by: an item's category (0 to 5) or a species' level. */
  "dev_menu.<id>.<n>.group": number;
  /** The day of the year, from 1. */
  "dev_menu.day": number;
  /** The year, from 1. */
  "dev_menu.year": number;
  /** How many days a year has. */
  "dev_menu.days_per_year": number;
  /** The hour of the day. */
  "dev_menu.hour": number;
  /** The minute of the hour. */
  "dev_menu.minute": number;
  /** How many times faster than normal the clock runs. */
  "dev_menu.clock_speed": number;
  /** Whether the date may be moved: not in a game whose clock other players share. */
  "dev_menu.can_jump": boolean;
  /** The money the player has. */
  "dev_menu.money": number;
  /** The id of the map the player is on. */
  "dev_menu.map": string;
  /** The day of the year of the next cup the player may enter; 0 for none. */
  "dev_menu.next_cup": number;
  /** The text key of the cup held that day of the year (from 1), one the player may enter before any other; empty for none. */
  "dev_menu.days.<n>.cup": string;
  /** Whether the player may enter a cup that day. */
  "dev_menu.days.<n>.open": boolean;
  /** The name the player gave the partner; empty for none. */
  "dev_menu.partner.name": string;
  /** The id of the partner's species. */
  "dev_menu.partner.species": string;
  /** Its level, from 1. */
  "dev_menu.partner.level": number;
  /** Its maximum HP. */
  "dev_menu.partner.hp": number;
  /** Its maximum MP. */
  "dev_menu.partner.mp": number;
  /** Its offense. */
  "dev_menu.partner.offense": number;
  /** Its defense. */
  "dev_menu.partner.defense": number;
  /** Its speed. */
  "dev_menu.partner.speed": number;
  /** Its brains. */
  "dev_menu.partner.brains": number;
  /** Its happiness. */
  "dev_menu.partner.happiness": number;
  /** Its discipline. */
  "dev_menu.partner.discipline": number;
  /** Its tiredness. */
  "dev_menu.partner.tiredness": number;
  /** Its weight. */
  "dev_menu.partner.weight": number;
  /** Its care mistakes. */
  "dev_menu.partner.care": number;
  /** Its lives left. */
  "dev_menu.partner.lives": number;
  /** The id of the mode the game started in (--mode), whose entry screen this is. */
  "entry.mode": string;
  /** Whether the card pack is installed, so the duels and the deck can open. */
  "card_duel_hub.cards": boolean;
  /** Whether the player has not opened a duel, the lesson or How to play yet, so the lesson comes first. */
  "card_duel_hub.new": boolean;
  /** What shows: closed, the duel, a deck card by card or How to play. */
  "card_duel.view": "closed" | "duel" | "deck" | "guide";
  /** The part of the turn the table shows: prepare, evolve, battle or over. */
  "card_duel.stage": "prepare" | "evolve" | "battle" | "over";
  /** The step the rules wait on, finer than the stage. */
  "card_duel.step": "redraw" | "place" | "charge" | "evolve_card" | "evolve_target" | "evolve" | "attack" | "support" | "over";
  /** Whose turn it is: you or rival. */
  "card_duel.turn": "you" | "rival";
  /** The turn's number. */
  "card_duel.round": number;
  /** The knockouts that win the duel. */
  "card_duel.wins_needed": number;
  /** playing, won or lost. */
  "card_duel.result": "playing" | "won" | "lost";
  /** The picture of the rival's table; empty for the plain one. */
  "card_duel.table": string;
  /** Whether the player can choose now: no note is up and the duel goes on; 1 or 0. */
  "card_duel.choosing": number;
  /** Where the cursor is: the hand, an attack, the deck or the big button (next); empty while the player cannot choose. */
  "card_duel.spot": "hand" | "attack" | "deck" | "next";
  /** The card or the attack under the cursor, from 0; -1 for none. */
  "card_duel.spot.slot": number;
  /** What the big button does: attack, skip the support, next, or blocked until a creature is placed; empty while the player cannot choose. */
  "card_duel.button": "attack" | "blocked" | "skip" | "next";
  /** What the player still has to do before going on; empty for nothing. */
  "card_duel.goal": "evolve" | "battle" | "support" | "strike";
  /** Whether a card of the hand can give its points; 1 or 0. */
  "card_duel.can_charge": number;
  /** Whether the hand can be drawn again; 1 or 0. */
  "card_duel.can_redraw": number;
  /** Whether the deck's first card can be the support; 1 or 0. */
  "card_duel.can_draw_support": number;
  /** The entry of the table's menu under the cursor: 0 resume, 1 the cards, 2 leave, 3 How to play (it stands before leave, and only after guide_ready); -1 while it is closed. */
  "card_duel.menu": number;
  /** The question on the table: leave the duel, end the turn or redraw the hand; empty for none. */
  "card_duel.ask": "leave" | "end" | "redraw";
  /** Whether that question's cursor is on yes; 1 or 0. */
  "card_duel.ask.yes": number;
  /** How many notes on what happened are left to show. */
  "card_duel.notes": number;
  /** What the note on the table tells; empty for none. */
  "card_duel.note.kind": "rival_redrew" | "rival_placed" | "rival_charged" | "rival_evolved" | "rival_support" | "you_evolved" | "support_failed" | "strike" | "knockout" | "revived" | "over" | "stage" | "rival_turn";
  /** Whose the note is; empty for none. */
  "card_duel.note.side": "you" | "rival";
  /** The id of the note's card; -1 for none. */
  "card_duel.note.card": number;
  /** The number the note tells: points, damage or health. */
  "card_duel.note.value": number;
  /** The card under the cursor of the deck shown card by card, from 0. */
  "card_duel.cursor": number;
  /** Whether a card's details are open; 1 or 0. */
  "card_duel.details": number;
  /** That card's place among the ones the details go through, from 0. */
  "card_duel.detail.index": number;
  /** How many cards the details go through. */
  "card_duel.detail.count": number;
  /** The card of the details: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.detail.<id>": number;
  /** The card of the details: creature, option or evolve. */
  "card_duel.detail.kind": "creature" | "option" | "evolve";
  /** The card of the details: its picture; empty when the pack has none. */
  "card_duel.detail.picture": string;
  /** The card of the details: the damage of one of its three attacks. */
  "card_duel.detail.attack.<n>": number;
  /** A card of the player's hand: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.hand.<n>.<id>": number;
  /** A card of the player's hand: creature, option or evolve. */
  "card_duel.hand.<n>.kind": "creature" | "option" | "evolve";
  /** A card of the player's hand: its picture; empty when the pack has none. */
  "card_duel.hand.<n>.picture": string;
  /** A card of the player's hand: the damage of one of its three attacks. */
  "card_duel.hand.<n>.attack.<n>": number;
  /** What confirming that card does now; empty for nothing. */
  "card_duel.hand.<n>.use": "place" | "evolve_card" | "evolve" | "support";
  /** Whether playing it now helps; 1 or 0. */
  "card_duel.hand.<n>.useful": number;
  /** Whether it can give its points now; 1 or 0. */
  "card_duel.hand.<n>.charge": number;
  /** Whether the creature on the field can become it now; 1 or 0. */
  "card_duel.hand.<n>.evolvable": number;
  /** What its numbers are divided by if it is placed now, 1 for none. */
  "card_duel.hand.<n>.divisor": number;
  /** The id of a side's deck; -1 for one the player made. */
  "card_duel.side.<n>.deck_id": number;
  /** The back of a side's cards: the name of its picture in the skin. */
  "card_duel.side.<n>.back": string;
  /** A side's portrait; empty for none. */
  "card_duel.side.<n>.portrait": string;
  /** The cards left in a side's deck. */
  "card_duel.side.<n>.deck": number;
  /** The cards in a side's discard pile. */
  "card_duel.side.<n>.discard": number;
  /** The cards in a side's hand. */
  "card_duel.side.<n>.hand": number;
  /** The health of a side's creature. */
  "card_duel.side.<n>.hp": number;
  /** The most health that creature has had: what it was placed with, or more once raised. */
  "card_duel.side.<n>.hp_full": number;
  /** The health it loses in the note on the table. */
  "card_duel.side.<n>.hp_lost": number;
  /** A side's evolution points. */
  "card_duel.side.<n>.points": number;
  /** The knockouts a side has. */
  "card_duel.side.<n>.wins": number;
  /** The attack a side picked, from 0; -1 for none, or hidden until the battle. */
  "card_duel.side.<n>.choice": number;
  /** Whether that side attacks first; 1 or 0. */
  "card_duel.side.<n>.first": number;
  /** The damage of an attack of a side's creature as it stands now. */
  "card_duel.side.<n>.attack.<n>": number;
  /** How that damage compares with the card's: 1 higher, -1 lower, 0 the same. */
  "card_duel.side.<n>.attack.<n>.change": number;
  /** The creature on a side's field: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.side.<n>.active.<id>": number;
  /** The creature on a side's field: creature, option or evolve. */
  "card_duel.side.<n>.active.kind": "creature" | "option" | "evolve";
  /** The creature on a side's field: its picture; empty when the pack has none. */
  "card_duel.side.<n>.active.picture": string;
  /** The creature on a side's field: the damage of one of its three attacks. */
  "card_duel.side.<n>.active.attack.<n>": number;
  /** The card a side has just played: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.side.<n>.played.<id>": number;
  /** The card a side has just played: creature, option or evolve. */
  "card_duel.side.<n>.played.kind": "creature" | "option" | "evolve";
  /** The card a side has just played: its picture; empty when the pack has none. */
  "card_duel.side.<n>.played.picture": string;
  /** The card a side has just played: the damage of one of its three attacks. */
  "card_duel.side.<n>.played.attack.<n>": number;
  /** The card on top of a side's discard pile: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.side.<n>.discard_top.<id>": number;
  /** The card on top of a side's discard pile: creature, option or evolve. */
  "card_duel.side.<n>.discard_top.kind": "creature" | "option" | "evolve";
  /** The card on top of a side's discard pile: its picture; empty when the pack has none. */
  "card_duel.side.<n>.discard_top.picture": string;
  /** The card on top of a side's discard pile: the damage of one of its three attacks. */
  "card_duel.side.<n>.discard_top.attack.<n>": number;
  /** How many cards a side gave for points. */
  "card_duel.side.<n>.points_card.count": number;
  /** A card a side gave for points: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.side.<n>.points_card.<n>.<id>": number;
  /** A card a side gave for points: creature, option or evolve. */
  "card_duel.side.<n>.points_card.<n>.kind": "creature" | "option" | "evolve";
  /** A card a side gave for points: its picture; empty when the pack has none. */
  "card_duel.side.<n>.points_card.<n>.picture": string;
  /** A card a side gave for points: the damage of one of its three attacks. */
  "card_duel.side.<n>.points_card.<n>.attack.<n>": number;
  /** How many creatures are under the one on a side's field. */
  "card_duel.side.<n>.below.count": number;
  /** A creature under the one on a side's field, the nearest first: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.side.<n>.below.<n>.<id>": number;
  /** A creature under the one on a side's field, the nearest first: creature, option or evolve. */
  "card_duel.side.<n>.below.<n>.kind": "creature" | "option" | "evolve";
  /** A creature under the one on a side's field, the nearest first: its picture; empty when the pack has none. */
  "card_duel.side.<n>.below.<n>.picture": string;
  /** A creature under the one on a side's field, the nearest first: the damage of one of its three attacks. */
  "card_duel.side.<n>.below.<n>.attack.<n>": number;
  /** A card of the deck shown card by card: its id (-1: no card, and none of the fields below), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.deck.<n>.<id>": number;
  /** A card of the deck shown card by card: creature, option or evolve. */
  "card_duel.deck.<n>.kind": "creature" | "option" | "evolve";
  /** A card of the deck shown card by card: its picture; empty when the pack has none. */
  "card_duel.deck.<n>.picture": string;
  /** A card of the deck shown card by card: the damage of one of its three attacks. */
  "card_duel.deck.<n>.attack.<n>": number;
  /** 1 while How to play shows, alone or over the duel. The UI turns its pages; cancel, or any action sent, closes it. */
  "card_duel.guide": number;
  /** A card How to play draws its pages with (0 a creature, 1 the one it evolves into, 2 a rival's, 3 an option): its id, level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_duel.guide.<n>.<id>": number;
  /** A card of How to play: creature, option or evolve. */
  "card_duel.guide.<n>.kind": "creature" | "option" | "evolve";
  /** A card of How to play: its picture; empty when the pack has none. */
  "card_duel.guide.<n>.picture": string;
  /** A card of How to play: the damage of one of its three attacks. */
  "card_duel.guide.<n>.attack.<n>": number;
  /** The line the lesson says now (card_duel.lesson.<line> of the texts); empty without one. */
  "card_duel.lesson.line": string;
  /** The part of the table the lesson's line speaks of; empty for none. */
  "card_duel.lesson.zone": "gems" | "hand" | "piles" | "numbers" | "points" | "creature" | "rival" | "attacks" | "clash";
  /** What the lesson's line asks for: read (confirm goes on) or the one move the duel takes until it is made. */
  "card_duel.lesson.do": "read" | "place" | "charge" | "evolve" | "attack" | "support";
  /** The step of the lesson's line, 1 for the first; 0 without a line. */
  "card_duel.lesson.step": number;
  /** How many steps the lesson has; 0 in a duel that does not teach. */
  "card_duel.lesson.steps": number;
  /** The teacher's portrait; empty when the pack has none. */
  "card_duel.lesson.portrait": string;
  /** The live picture of the creature on a side of the table (0 the player's), drawn from figures_ready on; empty when the painted one stays. */
  "card_duel.side.<n>.figure": string;
  /** Where that picture starts, from the left, on a table of 1920 x 1080. */
  "card_duel.side.<n>.figure.left": number;
  /** Where that picture starts, from the top, on a table of 1920 x 1080. */
  "card_duel.side.<n>.figure.top": number;
  /** How wide that picture is, on a table of 1920 x 1080. */
  "card_duel.side.<n>.figure.width": number;
  /** How tall that picture is, on a table of 1920 x 1080. */
  "card_duel.side.<n>.figure.height": number;
  /** Goes up each time what is below changes. */
  "card_market.revision": number;
  /** What is on screen: closed, buy (the rack), pack (what a pack holds), odds (its odds in full), opening, opened (one pack's cards), haul (several packs' cards), sell, album, card (one card up close) or complete (the whole collection). */
  "card_market.view": "closed" | "buy" | "pack" | "odds" | "opening" | "opened" | "haul" | "sell" | "album" | "card" | "complete";
  /** The shop's number in the rules. */
  "card_market.shop": number;
  /** The shop gives chosen cards for points and has no rack. */
  "card_market.exchange": boolean;
  /** The player's bits. */
  "card_market.money": number;
  /** The points from spare copies. */
  "card_market.points": number;
  /** What the shop answers: empty, no_money (an order that cannot be paid), empty_spares (nothing marked to hand in), won_only (a pack that is not sold), no_stock (more packs than the shop has left), no_points (a card that cannot be paid) exchanged (the card is the player's) or in_deck (the card went into the deck in use). */
  "card_market.note": "no_money" | "empty_spares" | "won_only" | "no_stock" | "no_points" | "exchanged" | "in_deck";
  /** Whether the cards of an opened pack can go into the deck in use. */
  "card_market.deck": boolean;
  /** The name of the map the shop is in; empty when it has none. */
  "card_market.place": string;
  /** How many copies of a card a deck may use; the ones past them are spares. */
  "card_market.keep": number;
  /** The folder of the packs' pictures, <pack>_<front|hero|body|strip>; empty when no pack of content has them. */
  "card_market.art": string;
  /** How many packs the shop shows. */
  "card_market.pack.count": number;
  /** The chosen pack. */
  "card_market.pack.cursor": number;
  /** A pack's id: its name is card_market.pack.<id>. */
  "card_market.pack.<n>.id": string;
  /** What one costs here; 0 for a pack that is only won. */
  "card_market.pack.<n>.price": number;
  /** How many different cards of it the player has. */
  "card_market.pack.<n>.owned": number;
  /** How many different cards it can give. */
  "card_market.pack.<n>.total": number;
  /** How many of it the player has won and not opened. */
  "card_market.pack.<n>.free": number;
  /** The chosen amount: 0 one, 1 five, 2 a box. */
  "card_market.amount.cursor": number;
  /** How many packs an amount is; 0 when the chosen pack is not sold that way. */
  "card_market.amount.<n>.packs": number;
  /** What it costs. */
  "card_market.amount.<n>.price": number;
  /** Whether the player can pay it. */
  "card_market.amount.<n>.enough": boolean;
  /** Whether the shop has that many packs left. */
  "card_market.amount.<n>.in_stock": boolean;
  /** The most packs the shop keeps, all kinds together; 0 when it never runs out. */
  "card_market.shelf.size": number;
  /** How many of them it has left today. */
  "card_market.shelf.left": number;
  /** How many more come each day of the game. */
  "card_market.shelf.per_day": number;
  /** The days until the shelf is full; 0 while it is. */
  "card_market.shelf.full_in": number;
  /** How many cards the chosen pack gives. */
  "card_market.size": number;
  /** How many of them are always ones the player never had (the original's pack); 0 for the others. */
  "card_market.always_new": number;
  /** The duels to win at the hardest level for each of the chosen pack; 0 when duels give none. */
  "card_market.duel_wins": number;
  /** The ones won since the last pack they gave. */
  "card_market.duels_won": number;
  /** How many groups of plain cards the pack has before the last one. */
  "card_market.slot.count": number;
  /** How many cards a group has. */
  "card_market.slot.<n>.count": number;
  /** The chance of a rarity in a group's cards, in percent. */
  "card_market.slot.<n>.chance.<n>": number;
  /** The chance of a rarity for the pack's last card now, in percent. */
  "card_market.last.<n>": number;
  /** Over many packs, how often a rarity is the best card of one, in tenths of a percent. */
  "card_market.long.pack.<n>": number;
  /** Over many packs, how often a card is of a rarity, in tenths of a percent. */
  "card_market.long.card.<n>": number;
  /** One card in this many is shiny. */
  "card_market.shiny_one_in": number;
  /** How many packs of the chosen set the player has opened. */
  "card_market.luck.opened": number;
  /** How many since the last S or better. */
  "card_market.luck.since_s": number;
  /** A new S comes within this many packs; 0 without that rule. */
  "card_market.luck.s_within": number;
  /** How many since the last SS. */
  "card_market.luck.since_ss": number;
  /** The pack without an SS from which its chance rises. */
  "card_market.luck.ss_from": number;
  /** How much it rises with each one, in percent. */
  "card_market.luck.ss_step": number;
  /** The chance of an SS before that, in percent. */
  "card_market.luck.ss_base": number;
  /** The pack that has an SS for sure. */
  "card_market.luck.ss_at": number;
  /** Whether the next SS is the featured card for sure. */
  "card_market.luck.featured_sure": boolean;
  /** How many of the last packs are remembered. */
  "card_market.luck.last.count": number;
  /** The best rarity of one of the last packs, the oldest first. */
  "card_market.luck.last.<n>": number;
  /** How many different cards of a rarity of the shown set the player has. */
  "card_market.rarity.<n>.owned": number;
  /** How many it has. */
  "card_market.rarity.<n>.total": number;
  /** How many cards are shown: the featured one (buy, pack), those a purchase gave, the spares, a set's or the one up close. */
  "card_market.card.count": number;
  /** The chosen one. */
  "card_market.card.cursor": number;
  /** A shown card's id (-1: no card, or one of the original's), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_market.card.<n>.<id>": number;
  /** Creature, option, evolve or classic (one of the original's cards, whose picture is the whole card). */
  "card_market.card.<n>.kind": "creature" | "option" | "evolve" | "classic";
  /** Its picture; empty when the pack has none. */
  "card_market.card.<n>.picture": string;
  /** The name of one of the original's cards; empty for the others. */
  "card_market.card.<n>.name": string;
  /** The damage of one of its three attacks. */
  "card_market.card.<n>.attack.<n>": number;
  /** Its rarity. */
  "card_market.card.<n>.rarity": number;
  /** How many copies the player has. */
  "card_market.card.<n>.copies": number;
  /** How many of them are new here (haul) or can be handed in (sell). */
  "card_market.card.<n>.count": number;
  /** What those are worth in bits (sell). */
  "card_market.card.<n>.worth": number;
  /** How many copies the deck in use has; -1 when the card is not one a deck may have. */
  "card_market.card.<n>.in_deck": number;
  /** Whether the player had none before. */
  "card_market.card.<n>.new": boolean;
  /** Whether it has the shiny finish. */
  "card_market.card.<n>.shiny": boolean;
  /** Whether it came as the featured card. */
  "card_market.card.<n>.featured": boolean;
  /** Whether its spares are marked to hand in, or the card is face up (opening). */
  "card_market.card.<n>.marked": boolean;
  /** The set of the card up close; empty for one of the original's cards. */
  "card_market.look.set": string;
  /** The points it costs in this shop; 0 where it cannot be chosen. */
  "card_market.look.points": number;
  /** Its place in that set as the album lists it, 1 the first. */
  "card_market.look.place": number;
  /** How many cards that set has. */
  "card_market.look.total": number;
  /** The step of the opening: sealed, torn, backs (the cards face down) or shown (the SS on its own). */
  "card_market.open.stage": "sealed" | "torn" | "backs" | "shown";
  /** How far the pack is torn, in percent. */
  "card_market.open.tear": number;
  /** The light of the pack: 0 two rares, 1 three or more, 2 an S, 3 an SS. */
  "card_market.open.light": number;
  /** The pack being opened, from 1; one past the order's packs for the box's own card. */
  "card_market.open.pack": number;
  /** How many packs the order has, without the box's own card. */
  "card_market.open.packs": number;
  /** How many packs the purchase opened. */
  "card_market.result.packs": number;
  /** Whether it was a box, whose last card is the box's own. */
  "card_market.result.box": boolean;
  /** How many cards it gave. */
  "card_market.result.cards": number;
  /** How many were new. */
  "card_market.result.new": number;
  /** How many different cards of the pack the player had. */
  "card_market.result.before": number;
  /** How many the player has. */
  "card_market.result.after": number;
  /** How many there are. */
  "card_market.result.total": number;
  /** How many of the cards are past a deck's four copies. */
  "card_market.result.spares": number;
  /** What those are worth in bits. */
  "card_market.result.spare_bits": number;
  /** What those are worth in points. */
  "card_market.result.spare_points": number;
  /** The id of the collection's step the purchase reached; empty for none. */
  "card_market.result.step": string;
  /** How many copies are marked. */
  "card_market.sell.marked": number;
  /** What they are worth in bits. */
  "card_market.sell.bits": number;
  /** What they are worth in points; the original's cards are worth none. */
  "card_market.sell.points": number;
  /** Where the cursor is: cards, bits or points. */
  "card_market.sell.focus": "cards" | "bits" | "points";
  /** The first card shown. */
  "card_market.sell.top": number;
  /** How many cards have spare copies. */
  "card_market.sell.total": number;
  /** How many copies of a rarity are marked. */
  "card_market.sell.rarity.<n>.count": number;
  /** What those are worth in bits. */
  "card_market.sell.rarity.<n>.bits": number;
  /** The set shown. */
  "card_market.album.set": number;
  /** Whether only the missing cards are shown. */
  "card_market.album.missing": boolean;
  /** How many different duel cards the player has. */
  "card_market.album.owned": number;
  /** How many there are. */
  "card_market.album.total": number;
  /** How many steps of the collection are done. */
  "card_market.album.steps_done": number;
  /** How many there are. */
  "card_market.album.steps": number;
  /** How many shiny cards the player may still choose. */
  "card_market.album.choices": number;
  /** How many sets there are. */
  "card_market.album.set.count": number;
  /** A set's id: its name is card_market.pack.<id>. */
  "card_market.album.set.<n>.id": string;
  /** The card back a whole set gives. */
  "card_market.album.set.<n>.back": string;
  /** How many of its cards the player has. */
  "card_market.album.set.<n>.owned": number;
  /** How many it has. */
  "card_market.album.set.<n>.total": number;
  /** How many steps count cards of the whole collection. */
  "card_market.album.step.count": number;
  /** Such a step's id: its prize's text is card_market.prize.<id>. */
  "card_market.album.step.<n>.id": string;
  /** How many different cards it takes. */
  "card_market.album.step.<n>.cards": number;
  /** Whether the player has reached it. */
  "card_market.album.step.<n>.done": boolean;
  /** Goes up each time what is below changes. */
  "card_deck.revision": number;
  /** Whether the builder is open; without it nothing below is written. */
  "card_deck.open": boolean;
  /** Where the cursor is: the cards owned, the deck or the filters. */
  "card_deck.area": "cards" | "deck" | "filters";
  /** How many decks there are. */
  "card_deck.deck.count": number;
  /** How many there can be. */
  "card_deck.deck.most": number;
  /** The deck on the table. */
  "card_deck.deck.cursor": number;
  /** The deck the duels play. */
  "card_deck.deck.in_use": number;
  /** A deck's name; empty for one with no name of its own, which is called by its number. */
  "card_deck.deck.<n>.name": string;
  /** How many cards it has. */
  "card_deck.deck.<n>.cards": number;
  /** Whether it can duel. */
  "card_deck.deck.<n>.ready": boolean;
  /** The chosen filter: 0 to 4 the types, 5 options and evolve cards, 6 the level, 7 the order. */
  "card_deck.filter.cursor": number;
  /** Whether a type is asked for. With no type and no support asked for, every card shows. */
  "card_deck.filter.type.<n>": boolean;
  /** Whether options and evolve cards are asked for. */
  "card_deck.filter.support": boolean;
  /** The level asked for; -1 for all. */
  "card_deck.filter.level": number;
  /** What the cards are sorted by. */
  "card_deck.filter.order": "hp" | "attack" | "level" | "number";
  /** How many of the cards owned pass the filters. */
  "card_deck.cards.total": number;
  /** How many of them come before the first one that shows. */
  "card_deck.cards.first": number;
  /** How many show, in rows of five. */
  "card_deck.cards.shown": number;
  /** The chosen one among the ones that show. */
  "card_deck.cards.cursor": number;
  /** A card owned: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_deck.card.<n>.<id>": number;
  /** Creature, option or evolve. */
  "card_deck.card.<n>.kind": "creature" | "option" | "evolve";
  /** Its picture; empty when the pack has none. */
  "card_deck.card.<n>.picture": string;
  /** The damage of one of its three attacks. */
  "card_deck.card.<n>.attack.<n>": number;
  /** Its number in the pack, also when the pack lacks it. */
  "card_deck.card.<n>.id": number;
  /** How many copies the deck has. */
  "card_deck.card.<n>.copies": number;
  /** How many it may have: the copies owned, up to the most of one card. */
  "card_deck.card.<n>.usable": number;
  /** How many of the deck's copies the player does not own or the pack lacks. */
  "card_deck.card.<n>.missing": number;
  /** Whether there is a card under the cursor. */
  "card_deck.picked": boolean;
  /** The card under the cursor: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_deck.picked.<id>": number;
  /** Creature, option or evolve. */
  "card_deck.picked.kind": "creature" | "option" | "evolve";
  /** Its picture; empty when the pack has none. */
  "card_deck.picked.picture": string;
  /** The damage of one of its three attacks. */
  "card_deck.picked.attack.<n>": number;
  /** Its number in the pack, also when the pack lacks it. */
  "card_deck.picked.id": number;
  /** How many copies the deck has. */
  "card_deck.picked.copies": number;
  /** How many it may have: the copies owned, up to the most of one card. */
  "card_deck.picked.usable": number;
  /** How many of the deck's copies the player does not own or the pack lacks. */
  "card_deck.picked.missing": number;
  /** How many cards go well with it. */
  "card_deck.pair.count": number;
  /** A card that goes well with it: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_deck.pair.<n>.<id>": number;
  /** Creature, option or evolve. */
  "card_deck.pair.<n>.kind": "creature" | "option" | "evolve";
  /** Its picture; empty when the pack has none. */
  "card_deck.pair.<n>.picture": string;
  /** The damage of one of its three attacks. */
  "card_deck.pair.<n>.attack.<n>": number;
  /** Its number in the pack, also when the pack lacks it. */
  "card_deck.pair.<n>.id": number;
  /** How many copies the deck has. */
  "card_deck.pair.<n>.copies": number;
  /** How many it may have: the copies owned, up to the most of one card. */
  "card_deck.pair.<n>.usable": number;
  /** How many of the deck's copies the player does not own or the pack lacks. */
  "card_deck.pair.<n>.missing": number;
  /** Why: the card under the cursor evolves from it or into it, has its support, or supports it. */
  "card_deck.pair.<n>.reason": "evolves_from" | "evolves_into" | "support" | "supports";
  /** How many different cards the deck has. */
  "card_deck.stack.count": number;
  /** How many of them, the first ones, are creatures; the rest are options and evolve cards. */
  "card_deck.stack.creatures": number;
  /** How many go in a row so that the deck fits whole; creatures and the rest start rows of their own. */
  "card_deck.stack.columns": number;
  /** The chosen one. */
  "card_deck.stack.cursor": number;
  /** A card of the deck: its number (-1 for no card, or one the pack lacks), level, specialty, health, points, evolution cost, and the numbers of its cross and evolution effects. */
  "card_deck.stack.<n>.<id>": number;
  /** Creature, option or evolve. */
  "card_deck.stack.<n>.kind": "creature" | "option" | "evolve";
  /** Its picture; empty when the pack has none. */
  "card_deck.stack.<n>.picture": string;
  /** The damage of one of its three attacks. */
  "card_deck.stack.<n>.attack.<n>": number;
  /** Its number in the pack, also when the pack lacks it. */
  "card_deck.stack.<n>.id": number;
  /** How many copies the deck has. */
  "card_deck.stack.<n>.copies": number;
  /** How many it may have: the copies owned, up to the most of one card. */
  "card_deck.stack.<n>.usable": number;
  /** How many of the deck's copies the player does not own or the pack lacks. */
  "card_deck.stack.<n>.missing": number;
  /** How many cards a deck needs to duel. */
  "card_deck.size": number;
  /** How many this one has. */
  "card_deck.total": number;
  /** How many of them are creatures. */
  "card_deck.creatures": number;
  /** How many are options and evolve cards. */
  "card_deck.support": number;
  /** How many are creatures of a level. */
  "card_deck.level.<n>": number;
  /** How many are creatures of a type. */
  "card_deck.type.<n>": number;
  /** What keeps the deck from a duel; empty when nothing does. */
  "card_deck.fault": "not_owned" | "too_many_copies" | "too_many" | "too_few" | "no_creature";
  /** The card it is about, 0 for none. */
  "card_deck.fault.card": number;
  /** How many cards are too many or missing, or the copies allowed. */
  "card_deck.fault.count": number;
  /** What is open over the builder. */
  "card_deck.dialog": "none" | "menu" | "name" | "delete";
  /** The chosen row of it; of the name, 0 is the box and the ready names follow. */
  "card_deck.dialog.cursor": number;
  /** The name being typed. */
  "card_deck.name": string;
  /** How many rows the deck's menu has. */
  "card_deck.menu.count": number;
  /** What a row does. */
  "card_deck.menu.<n>.id": "use" | "complete" | "rename" | "copy" | "new" | "delete";
  /** Whether it can do it now. */
  "card_deck.menu.<n>.enabled": boolean;
  /** What the last button answered; empty when there is nothing to say. */
  "card_deck.note": "not_owned" | "too_many_copies" | "deck_full" | "unfinished" | "no_room" | "deck_in_use" | "completed" | "nothing_to_add" | "now_in_use";
  /** The card it is about, 0 for none. */
  "card_deck.note.card": number;
  /** Its number: the copies owned or allowed, the cards added or missing. */
  "card_deck.note.count": number;
}

/** The commands a UI sends, with the type of their value. */
export interface Commands {
  /** Opens the pause menu (the HUD's menu button). */
  "open_menu": null;
  /** Opens the shop job's rules panel (the ? button on its bar). */
  "shop_job_rules": null;
  /** Opens the partner's menu on a page: items or status; shortcut:items or shortcut:status leaves to the field on Cancel. */
  "open_partner_menu": string;
  /** Praises the partner. */
  "praise": null;
  /** Scolds the partner. */
  "scold": null;
  /** Closes the menu and sends the partner to sleep. */
  "sleep": null;
  /** Closes the menu and takes out the rod. */
  "fish": null;
  /** Saves the game. */
  "quick_save": null;
  /** Goes back to the title screen. */
  "to_title": null;
  /** Quits the game. */
  "quit": null;
  /** Closes the options opened over the title screen. */
  "title_options_back": null;
  /** Reads the interface in use and the plugins again from their files. */
  "ui_addon_reload": null;
  /** The player confirms the notice. */
  "field_item_notice_ok": null;
  /** The box finished closing (after closing). */
  "field_item_notice_closed": null;
  /** The player confirms the notice. */
  "award_notice_ok": null;
  /** The player confirms the notice. */
  "fishing_notice_ok": null;
  /** This player's order for its own partner (a command's number). */
  "coop_battle_order": number;
  /** A cheer: charges the finisher as the battle's charge buttons do. */
  "coop_battle_cheer": null;
  /** Throws one of an item (its id) from this player's bag at the partner coop_battle.target names, else at its own partner (the fighting one for a helper). */
  "coop_battle_item": string;
  /** Picks the partner this player's items fly to (a fighter's number); the same again picks none. */
  "coop_battle_target": number;
  /** The starter closes the end box. */
  "coop_battle_close": null;
  /** The answer to a trade ask: true accepts. */
  "coop_trade_answer": boolean;
  /** Puts one more of a bag item (its id) on the table. */
  "coop_trade_add": string;
  /** Takes one of an offered item (its id) back. */
  "coop_trade_take": string;
  /** Says ready (true) or takes it back (false). */
  "coop_trade_confirm": boolean;
  /** Asks the nearest player in reach for a trade, as the trade control does. */
  "coop_trade_ask": null;
  /** Calls the trade (or this player's ask) off. */
  "coop_trade_cancel": null;
  /** Challenges the player of the menu to a duel. */
  "coop_duel_challenge": null;
  /** The answer to a challenge: true accepts. */
  "coop_duel_answer": boolean;
  /** Closes the menu or calls this player's challenge off. */
  "coop_duel_cancel": null;
  /** A move on the transport: up, down, confirm or cancel. */
  "bird_action": string;
  /** Uses the item of a slot. */
  "bag_use": number;
  /** Drops the item of a slot. */
  "bag_drop": number;
  /** Swaps two slots: "from to". */
  "bag_move": string;
  /** Sorts the bag in an order. */
  "bag_sort": number;
  /** Equips or removes a move by its slot in the species. */
  "partner_toggle_technique": number;
  /** Praises the partner (the care tab). */
  "partner_praise": null;
  /** Scolds the partner (the care tab). */
  "partner_scold": null;
  /** Sets the skin of the focused row without saving it. */
  "ui_skin_preview": string;
  /** The skin is chosen: the title screen goes on to «Press Start» (the language box already appeared before). */
  "skin_picker_done": null;
  /** Confirms, like the confirm button, while the box waits for the player. */
  "story_advance": null;
  /** Picks an option of the visible choice, from 0, like a click on it. */
  "story_choose": number;
  /** Cancels, like the cancel button, while the box waits for the player. */
  "story_cancel": null;
  /** The dialog's answer: true only for yes. */
  "dialog_answer": boolean;
  /** Types the grid letters it carries, like the keyboard. */
  "naming_write": string;
  /** Removes the last letter, like cancel. */
  "naming_erase": null;
  /** Accept: the game takes the name if it is not empty. */
  "naming_accept": null;
  /** Gives the partner a command (its number, battle.menu.<n>.command). For an addon, only in the fight phase, or a stance in a Folder battle's opening. */
  "battle_command": number;
  /** Opens the player's bag. For an addon, only in the fight phase. */
  "battle_bag_open": null;
  /** Closes the player's bag and returns to the battle. For an addon, only with the bag open. */
  "battle_bag_close": null;
  /** A press of the finisher's charge. For an addon, only in the fight phase. */
  "battle_charge": null;
  /** Closes the battle's end box. For an addon, only in the end phase. */
  "battle_close": null;
  /** A step of the count of the bits at the battle's end. For an addon, only in the end phase. */
  "battle_end_count": null;
  /** The count of the bits at the battle's end has finished. For an addon, only in the end phase. */
  "battle_end_counted": null;
  /** Throws the item of a bag slot at the partner (for the console and tests). */
  "battle_throw": number;
  /** A step in the view: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next, finisher, or pick:<row> to go to a row and confirm it. */
  "versus_action": string;
  /** The rooms screens opened: the list is asked for. */
  "online_open": null;
  /** The rooms screens closed. */
  "online_close": null;
  /** Asks for the room list again. */
  "online_refresh": null;
  /** The text field that takes the keyboard: filter, code, name, or empty for none. */
  "online_field": string;
  /** Replaces the room search's text. */
  "online_filter": string;
  /** Replaces the code field's text. */
  "online_code": string;
  /** Replaces the name being typed on the profile screen. */
  "online_profile_name": string;
  /** Keeps the typed name as the profile's (notice name_empty when nothing is left). */
  "online_profile_save": null;
  /** Changes the profile's icon. */
  "online_profile_icon": string;
  /** Connects the next rooms through the server's relay only (true) or directly (false). */
  "online_profile_relay": boolean;
  /** Asks again for the room last asked for (hosting, joining from the list or by code). */
  "online_retry": null;
  /** The co-op lobby's: opens a room this player hosts, true public (listed), false private (by code only). */
  "coop_host": boolean;
  /** Joins a listed room by its id. */
  "online_join": string;
  /** The co-op lobby's: joins a room by the code given (without one it opens the lobby's code entry). */
  "coop_join": string;
  /** Joins a room by the code typed in the code field. */
  "online_join_code": null;
  /** Joins the first open room of a playable mode, or answers online.quick none. */
  "online_quick": null;
  /** The host picks the room's mode. */
  "online_mode": string;
  /** The co-op lobby's: the guest marks itself ready, or not when it was. */
  "coop_ready": null;
  /** The co-op lobby's: the host starts the room's game. */
  "coop_start": null;
  /** The host says whether its game, once under way, takes new players (true, the default) or only guests coming back. */
  "online_open_to_join": boolean;
  /** The host sets the room's roam before its game starts: together or free. */
  "online_coop_roam": string;
  /** Leaves the room (the host closes it). */
  "online_leave": null;
  /** Clears the notice, the quick match's answer and a room that closed. */
  "online_dismiss": null;
  /** Switches to the sample rooms and back (only with the developer tools on). */
  "online_sample": boolean;
  /** The co-op lobby's: opens it on a fresh page, not hosting yet. */
  "coop_open": null;
  /** The co-op lobby's: joins the room whose code the join page holds. */
  "coop_connect": null;
  /** The co-op lobby's: leaves it; a connected peer stays for the save step. */
  "coop_close": null;
  /** Whether the menu shows its landing (the press-start view); sent each time it is entered or left. */
  "title_landing": boolean;
  /** Starts a new game: the slots or the game modes come next. */
  "play": null;
  /** Loads the last save. */
  "continue": null;
  /** Starts a New Game+ keeping the newest cleared save's record: the slots come next. */
  "new_game_plus": null;
  /** Opens the save slots to erase one. */
  "erase": null;
  /** Opens online versus (from the main menu). */
  "versus": null;
  /** Opens the options over the title. */
  "title_options": null;
  /** Asks for the skin picker over the title once the language box closes. */
  "title_skin_picker": null;
  /** The save entry the player chose, to start, load or erase there. */
  "choose_slot": string;
  /** Starts the new game without a save slot. */
  "play_without_saving": boolean;
  /** Leaves the slots for the main menu. */
  "slots_back": boolean;
  /** The id of the game mode the player chose. */
  "new_game_mode": string;
  /** Leaves the mode list. */
  "new_game_mode_back": boolean;
  /** Starts with the ruleset the page built. */
  "new_game_rules": Record<string, unknown>;
  /** Leaves the ruleset page. */
  "new_game_rules_back": boolean;
  /** A step on the page: toggle:<rule>, learn, paste, reseed and the rest of its buttons. */
  "new_game_randomizer": string;
  /** Sleeps without saving. */
  "sleep_only": null;
  /** Saves, then sleeps. */
  "sleep_and_save": null;
  /** Wakes the partner while the box waits for the night to pass. */
  "sleep_wake": null;
  /** The row the player confirmed: a save slot, or an answer of the question. */
  "save_machine_choose": number;
  /** Leaves the save machine. */
  "save_machine_cancel": boolean;
  /** The egg the cursor moved to (from 0). */
  "egg_box_move": number;
  /** The egg the player chose (from 0). */
  "egg_box_choose": number;
  /** The box finished closing on the chosen egg (from 0). */
  "egg_box_closed": number;
  /** From the arena counter: enters the cup with this id, or leaves the receptionist's line saying why not. */
  "collections_enter_cup": string;
  /** next or previous turns to another goal, goal:<n> opens one, seen says the page showed its changes. */
  "notebook_action": string;
  /** The place the player chose to go to. */
  "choose_destination": unknown;
  /** Closes the list and stays. */
  "stay_here": boolean;
  /** The bait the player chose. */
  "choose_bait": unknown;
  /** Fishes without bait. */
  "no_bait": boolean;
  /** The id of the place the player goes to. */
  "world_map_go_to": number;
  /** A button the player pressed: up, down, left, right, confirm, cancel (a step back, closing the map at the last one) or menu (closes it); the game moves the screen. */
  "world_map_action": string;
  /** A tool of the map: zoom_in, zoom_out, home, filters, search, legend, goal, friend, enter, close_card or clear_goal. */
  "world_map_tool": string;
  /** Goes to a level of the map: 0 the world, 1 the island, 2 a zone. */
  "world_map_level": number;
  /** Switches a row of the filters on or off. */
  "world_map_filter": number;
  /** Shows the way to an exit of the card's place, by its row. */
  "world_map_way": number;
  /** Goes to a place the search found, by its row. */
  "world_map_result": number;
  /** Writes a letter in the search; an empty text takes the last one back. */
  "world_map_write": string;
  /** Goes to where a player of the co-op game is on the map, by their row. */
  "world_map_player": number;
  /** Goes on with the shopkeeper's talk. */
  "shop_next": boolean;
  /** The answer the player chose on the shopkeeper's question (from 0). */
  "shop_choice": number;
  /** The row of the list the cursor is on; -1 on none. */
  "shop_cursor": number;
  /** The row of the list the player picked. */
  "shop_pick": number;
  /** Changes the amount by this many (-1 or 1). */
  "shop_amount": number;
  /** Sets the largest amount. */
  "shop_amount_max": boolean;
  /** Buys or sells the amount. */
  "shop_confirm": boolean;
  /** Goes back a step: the amount to the list, the list to the talk. */
  "shop_back": boolean;
  /** The price level the player offers. */
  "shop_haggle_offer": number;
  /** Talks the customer round. */
  "shop_haggle_talk": null;
  /** Sends the customer away. */
  "shop_haggle_dismiss": null;
  /** Closes the rules panel. */
  "shop_job_rules_close": null;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "card_shop_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "merit_shop_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "item_keeper_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "jukebox_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "trade_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "discard_action": string;
  /** A button the player pressed: up, down, left, right, confirm, cancel or menu; the game moves the screen. */
  "tournament_schedule_action": string;
  /** Closes the panel and presses the pad's Select. */
  "ds_select": null;
  /** Closes the touch console's settings panel and starts moving the touch controls. */
  "touch_layout_edit": null;
  /** Makes the picked control bigger (positive steps) or smaller (negative). */
  "touch_layout_resize": number;
  /** Splits the picked control's group so each button moves alone, or joins it back. */
  "touch_layout_split": null;
  /** Puts the controls of this orientation back where the game places them. */
  "touch_layout_reset": null;
  /** Keeps the layout in the settings file and closes the editor. */
  "touch_layout_done": null;
  /** Opens the look page for the tamer in play. */
  "tamer_look_open": null;
  /** Wears the slot's next part (the slot's id); after the last, the base tamer's. */
  "tamer_look_next": string;
  /** Wears the slot's previous part (the slot's id). */
  "tamer_look_previous": string;
  /** Keeps the look and closes the page. */
  "tamer_look_done": null;
  /** Opens the controls page. */
  "controls_open": null;
  /** Closes the controls page. */
  "controls_done": null;
  /** Waits for the action's new control: keyboard/care takes a key or a mouse button, gamepad/care a pad's. */
  "controls_capture": string;
  /** Stops waiting, or leaves the taken control where it was. */
  "controls_capture_cancel": null;
  /** Exchanges the control just pressed with the actions that have it. */
  "controls_swap": null;
  /** Gives an action the game's own controls back. */
  "controls_reset": string;
  /** Gives every action the game's own controls back. */
  "controls_reset_all": null;
  /** Closes the touch console's settings panel and opens the developer menu over the game. */
  "open_dev_menu": null;
  /** A console line of the menu's own entries; the game runs only those, and only while the menu is open over a game. */
  "dev_menu_run": string;
  /** Closes the developer menu. */
  "dev_menu_close": boolean;
  /** What the lists' filter does with the keyboard: open (it writes the filter), erase (its last letter, or stops with none left), close or clear. */
  "dev_menu_filter": string;
  /** A button of the hub: duel (a quick duel against the computer), lesson (the duel that teaches how to play), help (How to play), deck (the deck builder, or the starter deck card by card) or quit. */
  "card_duel_hub_action": string;
  /** What the player asks for: up, down, left, right, confirm, cancel, menu, view, next, charge, redraw, deck, yes, no, card:<slot>, attack:<slot>, entry:<n> or look:<zone>:<side>; the game moves the duel. A UI that draws How to play sends guide_ready as a duel shows: the menu then has its entry, and it opens over a first duel. A UI that draws the live figures sends figures_ready once they are on the table, and then figure:<event>:<you or rival>:<milliseconds> ahead of what it shows happen to a side: turn, place, draw, hit, evolve, knockout, point, win or touch. */
  "card_duel_action": string;
  /** A card moves: the game plays the sound of that name (duel/sounds), quieter than the table's music. An empty name only gets them ready, for a screen of cards that has just opened. */
  "card_sound": string;
  /** What the player asks for: up, down, left, right, confirm, cancel, menu, view, all, tab_previous, tab_next, tab:<n>, pack:<n>, amount:<n>, set:<n>, card:<n>, bits, points or deck (the chosen card of an opened pack into the deck in use); the game moves the shop. */
  "card_market_action": string;
  /** What the player asks for: up, down, left, right, confirm (the cursor's card in or out, or the row), add, remove, side (cards or deck), filters, complete, rename, menu, new, deck_previous, deck_next, page_previous, page_next, erase (a letter of the name), name:<text> (a ready name) or cancel; clicks: deck:<n>, filter:<n>, card:<n>, stack:<n>, pair:<n>, row:<n>. The game moves the builder. */
  "card_deck_action": string;
}

/** The options a UI changes by sending its name. */
export interface Options {
  /** The minimap: on or off. */
  "minimap": string;
  /** The minimap's size. */
  "minimap_size": string;
  /** The time in digits. */
  "digital_time": boolean;
  /** All the active needs over the partner, not only the first. */
  "need_bubble_stack": boolean;
  /** How the bubble over the partner draws its needs: classic, tidy_pill, balloon_chips or thought_cloud. */
  "need_bubble_style": string;
  /** The need meters on the field. */
  "need_meters": boolean;
  /** The care menu and the badge when a need is urgent. */
  "care_menu": boolean;
  /** Low HP, low MP and a scold that would count in the partner's bubble. */
  "care_bubbles": boolean;
  /** The mark over the wild monsters that would crush the partner. */
  "danger_alert": boolean;
  /** The Meat bubble over the meat farmer while a harvest waits. */
  "farm_bubble": boolean;
  /** The old switch minimap replaces: true is on, false off. */
  "minimap_visible": boolean;
  /** The language. */
  "language": string;
  /** Full screen or windowed. */
  "fullscreen": boolean;
  /** Vertical sync. */
  "vsync": boolean;
  /** The interface's scale; 1 is the normal one. */
  "ui_scale": number;
  /** The touch buttons' size, in percent. */
  "touch_scale": number;
  /** The touch buttons' opacity, in percent. */
  "touch_opacity": number;
  /** The screen's refresh rate asked of the system: 0 lets it choose. */
  "refresh_rate": number;
  /** The interface's skin. */
  "ui_skin": string;
  /** The whole interface: default (the game's) or the id of one in ui/addons; applied when the menu closes. */
  "ui_addon": string;
  /** The plugins in ui/addons (addons of type plugin), all on or all off. */
  "ui_plugins": boolean;
  /** The font of the text with the original look: modern, original (the proportional one) or classic (the original game's). */
  "text_font": string;
  /** Walking with the keyboard or the mouse: keys or mouse. */
  "walk_control": string;
  /** Autosave. */
  "autosave": boolean;
  /** The island map. */
  "world_map": boolean;
  /** Items on the minimap. */
  "minimap_items": boolean;
  /** Enemies on the minimap. */
  "minimap_enemies": boolean;
  /** Bulk trades. */
  "bulk_trades": boolean;
  /** Long names. */
  "long_names": boolean;
  /** The partner may keep its species name. */
  "optional_partner_name": boolean;
  /** The evolution requirements on the chart. */
  "evolution_requirements": boolean;
  /** Canonical stage names. */
  "canonical_stages": boolean;
  /** The extras of the partner's page. */
  "status_extras": boolean;
  /** Rare items. */
  "rare_items": boolean;
  /** Battle speed: normal, key or fast. */
  "battle_speed": string;
  /** The whole game's speed: x1, x2 or x4. */
  "game_speed": string;
  /** A won battle's bits multiplier: x1, x2, x3 or x5. */
  "battle_bits": string;
  /** Start's pause opens when the window loses its focus. */
  "auto_pause": boolean;
  /** Enemies' HP bars. */
  "enemy_hp_bars": boolean;
  /** Gym sessions in a row. */
  "gym_sessions": number;
  /** Quick battle start. */
  "quick_battle_start": boolean;
  /** Difficulty: normal, easy or hard. */
  "difficulty": string;
  /** The canyon shop job: improved or original. */
  "shop_job_mode": string;
  /** The game's battle system, classic or folder; the next battle plays it. Fixed unless the game's mode offers both. */
  "battle_system": string;
  /** The stance a Folder battle starts the partner in: aggressive, hold, distance or guard. */
  "battle_start_stance": string;
  /** How co-op battles scale their enemies: off, standard or hard. */
  "coop_difficulty": string;
  /** Whether a co-op game this player hosts takes new players once under way. */
  "coop_open_to_join": boolean;
  /** Where the players of a co-op room this player hosts may go: together or free. */
  "coop_roam": string;
  /** How often the roaming rares appear: original, percent_5, percent_10, percent_25 or percent_50. */
  "roaming_rare_chance": string;
  /** Skip the evolution scene. */
  "skip_evolution": boolean;
  /** The training and battle result counts go faster. */
  "fast_tallies": boolean;
  /** The field's camera frames a big partner. */
  "frame_tall_partner": boolean;
  /** A partner past Rookie walks the field as the Rookie it was. */
  "walk_as_rookie": boolean;
  /** A stream's viewers vote on or pay for small effects through the streamer's own bot. */
  "stream_effects": boolean;
  /** Holding cancel stops an evolution the hours chose. */
  "hold_to_cancel_evolution": boolean;
  /** The hours left to the evolution check and the short-life warning. */
  "evolution_timer_info": boolean;
  /** A natural evolution draws among every qualifying target. */
  "random_eligible_evolution": boolean;
  /** Choose the egg when the lives are lost. */
  "choose_egg_after_lives_lost": boolean;
  /** Generous talk. */
  "generous_talk": boolean;
  /** Extra toilets. */
  "extra_toilets": boolean;
  /** The bag and scoop, the bins and the carer score. */
  "poop_cleanup": boolean;
  /** Angemon's event zone. */
  "angemon_event_zone": boolean;
  /** Whamon in the water. */
  "whamon_in_water": boolean;
  /** Boosted techniques. */
  "boosted_techniques": boolean;
  /** Weather effects: the field's weather changes battles, care, fishing, crops and spawns. */
  "weather_effects": boolean;
  /** The maps' drawings: classic (the original's) or retail (the renewed ones of the map_art packs). */
  "map_art": string;
  /** The bag's item icons: classic (the original's) or retail (the renewed ones, where the skin has them). */
  "item_art": string;
  /** Card packs: with the card pack, the card shops sell packs of duel cards. */
  "card_shop": boolean;
  /** The shops' and the merit exchange's prices that close the trades repeated for a profit; it has no row. */
  "fair_trades": boolean;
  /** Wild evolution: with a pack that allows it, a weaker wild enemy may evolve mid-fight. */
  "wild_evolution": boolean;
  /** Automatic quality: the game adjusts the graphics to the frame time. */
  "auto_quality": boolean;
  /** Graphics preset: performance, balanced or quality (the default look); custom when the options match none. */
  "graphics_preset": string;
  /** Render scale: 100, 75 or 50 (percent). */
  "render_scale": string;
  /** Frame limit: off, 60 or 30. */
  "frame_limit": string;
  /** Smooth motion. */
  "smooth_motion": boolean;
  /** HD scenery. */
  "hd_scenery": boolean;
  /** Living maps: what moves on the maps drawn in layers. */
  "living_maps": boolean;
  /** Depth as the camera moves, on the maps drawn in layers. */
  "camera_depth": boolean;
  /** Scenery quality: upscaled or smooth. */
  "scenery_quality": string;
  /** Antialiasing. */
  "antialiasing": boolean;
  /** Texture filter: upscaled, smooth or nearest. */
  "texture_filter": string;
  /** Characters as models. */
  "model_characters": boolean;
  /** Widescreen pictures. */
  "widescreen_pictures": boolean;
  /** Enhanced lighting. */
  "enhanced_lighting": boolean;
  /** Vivid colors. */
  "vivid_colors": boolean;
  /** Shadows: sun, round or off. */
  "shadows": string;
  /** Chibi style: off or external. */
  "chibi_style": string;
  /** Weather. */
  "weather": boolean;
  /** Seasons. */
  "seasons": boolean;
  /** Music volume. */
  "music_volume": number;
  /** Effects volume. */
  "effects_volume": number;
  /** Nature volume. */
  "nature_volume": number;
  /** Continuous music. */
  "continuous_music": boolean;
  /** Reverb. */
  "reverb": boolean;
  /** Translated signs. */
  "translated_signs": boolean;
  /** The save notice. */
  "save_notice": boolean;
  /** Card animations: with the card pack, how the cards move on the duel's table (normal, fast or off). */
  "card_motion": string;
  /** Table creatures: with a card pack that has them, whether the two creatures on the duel's table are live or still. */
  "card_figures": string;
  /** Sprint. */
  "sprint": boolean;
  /** The battle bag's filter. */
  "battle_bag_filter": boolean;
  /** The partner's HP and MP under the field menu. */
  "menu_vitals": boolean;
  /** Damage arrows: up or down beside a hit's number by how its specialty fares. */
  "damage_arrows": boolean;
  /** The shop job bar. */
  "shop_job_bar": boolean;
  /** Name spacing. */
  "name_spacing": boolean;
  /** Shop extras. */
  "shop_extras": boolean;
  /** The chart opens where it was left. */
  "remember_chart_place": boolean;
  /** The chart's and the City's icons move. */
  "animated_icons": boolean;
  /** The partner's favorite food. */
  "favorite_food": boolean;
  /** Soft, dim lightning and whole-screen technique flashes. */
  "reduce_flashes": boolean;
  /** The screens' decorative motion stands still. */
  "reduced_motion": boolean;
  /** Which of the island notebook's three designs is shown: book, board or map. */
  "notebook_style": string;
  /** Whether the story gives hints for the island notebook. */
  "notebook_hints": boolean;
  /** Nature sound on the original's maps. */
  "island_nature": boolean;
  /** The developer tools: the hidden menu's switch. */
  "dev_tools": boolean;
  /** Free exploration: the hidden menu's switch. */
  "free_exploration": boolean;
}

/** The values a UI reports back, latest one per name. */
export interface Reports {
  /** Whether the game draws the player in 3D over its page (an improvement). */
  "pause_menu.portrait": boolean;
  /** The medal the game draws in 3D over the medals page, from 0 to 14; -1 none. */
  "pause_menu.medal": number;
  /** Whether the game draws the partner in 3D over the status page (an improvement). */
  "partner_menu.portrait": boolean;
  /** The base medal the game turns in 3D in the medal card, from 0 to 14; -1 none. */
  "collections.medal": number;
  /** The filter the screen asks for; the game lists the cups again for it. */
  "collections.cup_filter": string;
  /** The names the game asks for, a line each: its id, how wide it is in letters' sizes and its text, with tabs between. */
  "world_map.names": string;
  /** The skin's colours for what the game draws of the map: accent, ring, road, road_edge and sea as rrggbbaa, then saturation, contrast and the size of the names, with spaces between. */
  "world_map.look": string;
  /** The ids of the panels over the map, with spaces between: the pointer is theirs over them. */
  "world_map.panels": string;
  /** `own` when the document has every button a finger needs, the close one too: the touch controls hide over it. */
  "world_map.fingers": string;
  /** `own` when the table has every button a finger needs, the way back too: the touch controls hide over it. */
  "card_duel.fingers": string;
}

/** The arguments a screen is shown with. */
export interface Arguments {
  /** When coming back from the partner's menu: items or partner, the entry that gets the focus in the original layout. */
  "entry": string;
  /** Whether the options can open from this pause: not in a battle, a script or a scene. */
  "options": boolean;
  /** The main menu opened the slots (a new game, continue or erase), so they start over. */
  "fresh": boolean;
  /** The page it opens on: medals or cups. */
  "page": string;
  /** Opened from the arena counter: the cups page enters a pack's cup held today on confirm. */
  "counter": boolean;
}

/** The events the game fires, with their fields. */
export interface Events {
  /** The box changed: it opened, grew, another page, the cursor. */
  "story.changed": Record<string, unknown>;
  /** A new page appears. */
  "story.text": Record<string, unknown>;
  /** The box started or stopped waiting for the player. */
  "story.input": Record<string, unknown>;
  /** The game set the text of a dialog. */
  "dialog.changed": Record<string, unknown>;
  /** The name, the cursor or the grid changed. */
  "naming.changed": Record<string, unknown>;
  /** The field state changed, the time included. */
  "clock.changed": Record<string, unknown>;
  /** The fade changed. */
  "field.fade": Record<string, unknown>;
  /** The map name shown changed. */
  "field.map_title": Record<string, unknown>;
  /** Whether the minimap can be seen, whether something covers it, or the way out beside the player, changed. */
  "field.minimap": Record<string, unknown>;
  /** The shop job changed. */
  "field.shop_job": Record<string, unknown>;
  /** The danger marks changed. */
  "field.danger": Record<string, unknown>;
  /** The farm bubble changed. */
  "field.farm": Record<string, unknown>;
  /** Something about the partner changed; name says which setting. */
  "partner.changed": Record<string, unknown>;
  /** Its head moved in the window. */
  "partner.bubble_moved": Record<string, unknown>;
  /** The bag changed. */
  "bag.changed": Record<string, unknown>;
  /** The game answered a bag action. */
  "bag.result": Record<string, unknown>;
  /** An option changed; name says which and value its value. */
  "options.changed": Record<string, unknown>;
  /** A battle starts (battle.active becomes true). */
  "battle.started": Record<string, unknown>;
  /** A battle ends, after the end box closes (battle.active becomes false). */
  "battle.ended": Record<string, unknown>;
  /** The phase changed; value says which. */
  "battle.phase": Record<string, unknown>;
  /** The fighters, the strip, the finisher, the bag or the counts changed. */
  "battle.changed": Record<string, unknown>;
  /** The battle switched to fast or to normal speed. */
  "battle.speed": Record<string, unknown>;
  /** The strip or the partner's bars moved, or the icon under the cursor blinked. */
  "battle.strip_moved": Record<string, unknown>;
  /** The opening changed. */
  "battle.intro": Record<string, unknown>;
  /** The numbers over the fighters changed. */
  "battle.numbers": Record<string, unknown>;
  /** The enemies' health bars, the 1P and COM markers or the fainted partner's countdown changed. */
  "battle.overlays": Record<string, unknown>;
  /** The player's shout changed. */
  "battle.shout": Record<string, unknown>;
  /** What a cup battle shows on top changed. */
  "battle.match": Record<string, unknown>;
  /** The versus changed. */
  "versus.changed": Record<string, unknown>;
  /** The list, the room or the screens' state changed. */
  "online.changed": Record<string, unknown>;
  /** The score, the bag or the achievements changed. */
  "carer.changed": Record<string, unknown>;
  /** A new notice is shown. */
  "carer.notice": Record<string, unknown>;
}

/** The queries of the UI API, by their Lua signature. */
export interface Queries {
  /** What the box waits for from the player: page (its confirmation), choice (an option) or "" (nothing). Lua: (): string */
  "story.input": string;
  /** The box: open, kind, size (columns, rows), top, opening, origin, prompt, input, page, speaker (name, kind), rows (each with runs: text, color), cursor_row and cursor_columns. Lua: (): table */
  "story.textbox": StoryTextbox;
  /** The visible choice: options (text and row of each) and cursor (from 0); nil without a choice. Lua: (): table? */
  "story.choice": StoryChoice | null;
  /** The dialog: text_key, file, question, start_on_yes, at_title and options. Lua: (): table */
  "dialog.state": DialogState;
  /** Its options in order (id, label_key, yes): yes and no in a question, accept in a notice. Lua: (): table */
  "dialog.options": DialogOptions[];
  /** Whether the dialog is shown, waiting for its answer. Lua: (): boolean */
  "dialog.is_open": boolean;
  /** Whether the naming box is shown, waiting for a name. Lua: (): boolean */
  "naming.is_open": boolean;
  /** The box: title_key, length, letters, name, grid (rows, columns), cursor (row, column, button) and page (index, count, name_key). Lua: (): table */
  "naming.state": NamingState;
  /** The letter of a grid cell, from 0; " " if it is empty. Lua: (row: integer, column: integer): string */
  "naming.cell": string;
  /** The time: year, day, hour, minute, night, phase (morning, day, late, night) and running (whether the game's time runs). Lua: (): table */
  "clock.now": ClockNow;
  /** How dark the map change's fade is, from 0 to 1. Lua: (): number */
  "field.fade": number;
  /** The text key of the map name shown on arrival, or nil. Lua: (): string? */
  "field.map_title": string;
  /** The minimap: shown (the option and the field allow it), covered (a window covers it), size and exit (the text key of the place the way out beside the player leads to, once they have been there; nil otherwise). Lua: (): table */
  "field.minimap": FieldMinimap;
  /** Whether the field's status panels show (not in battles, events or menus). Lua: (): boolean */
  "field.panels_shown": boolean;
  /** Where the player is in the window: x and y as a percentage. Lua: (): table */
  "field.player": FieldPlayer;
  /** The shop job's tally while it lasts (tally, goal, better_pay, customer, customers, top, bonus, bonus_icon, bonus_icon_rect, tier, improved), or nil. Lua: (): table? */
  "field.shop_job": FieldShopJob | null;
  /** The danger marks over the wild monsters that would crush the partner: slot, x and y (percentage); empty with the option off or the field stopped. Lua: (): table */
  "field.dangers": FieldDangers[];
  /** The Meat bubble over the meat farmer: x and y (percentage), icon and icon_rect; nil while no harvest waits, the farmer is off the window, the field is stopped or the option is off. Lua: (): table? */
  "field.farm_bubble": FieldFarmBubble | null;
  /** The bars (meters: id, label_key, value, min, max, two_tone, mood), the HP and MP (pools) and what it thinks of the map (area: liked, disliked or nil). Lua: (): table */
  "partner.status": PartnerStatus;
  /** The needs in order: id, label_key, active and urgency (1 the most urgent; 0 if it does not have it). Lua: (): table */
  "partner.needs": PartnerNeeds[];
  /** The alerts in order (low_hp, low_mp, scold): id, label_key, active, icon and icon_rect. Lua: (): table */
  "partner.alerts": PartnerAlerts[];
  /** The care menu's rows, the most urgent first: need, filter, urgent and the item it spends at once (slot, or nil, item and item_count); and urgent, whether any is. Lua: (): table */
  "partner.care": PartnerCare;
  /** The need meters in order (hunger, toilet, tired): id, label_key, value, max, fill (percentage) and active. Lua: (): table */
  "partner.gauges": PartnerGauges[];
  /** Where its head is in the window: visible, x, y (percentage) and evolving (the evolution bubble's box, or nil). Lua: (): table */
  "partner.bubble": PartnerBubble;
  /** Care mistakes, battles and hours lived; nil if the player has the status extras off. Lua: (): table? */
  "partner.extras": PartnerExtras | null;
  /** The bag's slots. Lua: (): integer */
  "bag.count": number;
  /** The player's money. Lua: (): integer */
  "bag.money": number;
  /** A piece of data of a slot, or its default value. Lua: (index: integer, name: string): any */
  "bag.field": unknown;
  /** A slot: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite, care (the kinds of care it answers: food, hp, mp, medicine). Lua: (index: integer): table */
  "bag.slot": BagSlot;
  /** The answer to the last action: key (the message's key) and item; nil before any. Lua: (): table? */
  "bag.result": BagResult | null;
  /** The player: name, level, bits, seconds, raised, medals, items, cards. Lua: (): table */
  "player.profile": PlayerProfile;
  /** The medals the game publishes (not a fixed number): held and name_key. Lua: (): table */
  "player.medals": PlayerMedals[];
  /** The player page's tool slots in order: id, owned, sprite, icon, icon_rect, gauge, gauge_full. Lua: (): table */
  "player.tools": PlayerTools[];
  /** The city: recruited, total and prosperity. Lua: (): table */
  "player.city": PlayerCity;
  /** The options page's options in order, or with `developer` the ones that only the hidden developer menu lists: name, kind (toggle, list, range), label_key, help_key, help_prompt (the action whose control `{key}` in the help names), tab, default, original, values, texts, min, max, and classic and retail (what each style gives an option of the style group). Lua: (menu: string?): table */
  "options.list": OptionsList[];
  /** An option's value now (or its default value); nil if it does not exist. Lua: (name: string): any */
  "options.get": unknown;
  /** The value an option (its name, or one of options.list()) takes for a published value, by its rules as options.list() gives them (min and max, values, or on and off): a number rounded and kept from min to max, one of its values, or true or false; its default for any other value. Lua: (option: table|string, value: any): any */
  "options.value_of": unknown;
  /** The name key of the game variant (the game mode) of the game being played; nil at the title. Lua: (): string? */
  "options.variant": string;
  /** Whether the game being played fixes the option at one value (Classic Enhanced fixes those that change the rules); set refuses it while the game lasts. Lua: (name: string): boolean */
  "options.locked": boolean;
  /** Whether the option is fixed at the co-op host's value: the ones that change the game, while a guest plays in the host's world. Lua: (name: string): boolean */
  "options.follows_host": boolean;
  /** Whether the content the option switches is installed: false for card packs without the card game, for one. The page leaves its row out. Lua: (name: string): boolean */
  "options.available": boolean;
  /** The style the options of the style group add up to: classic or retail when every one that is installed and free is on that side, custom otherwise. It is worked out each time, never saved. Lua: (): string */
  "options.style": string;
  /** The battle: phase, active, fast, frame_seconds, bag (available, open, item_in_flight), revive_seconds and match_seconds (or nil), cup (a cup battle) and helper (a co-op guest whose partner is not in the fight: no orders, its finisher key cheers). Lua: (): table */
  "battle.state": BattleState;
  /** The fighters, the partner first: name_key, status_key, hp, max_hp, mp, max_mp, fainted, hp_bar, id, tag, targeted and queued. Lua: (): table */
  "battle.fighters": BattleFighters[];
  /** The other players' partners fighting beside this player's in a co-op battle (empty otherwise): name_key, status_key, hp, max_hp, mp, max_mp, fainted and revive_seconds (a fallen ally's countdown, or nil). Lua: (): table */
  "battle.allies": BattleAllies[];
  /** The command strip, the finisher first: command, label_key, icon, available, current, mp_cost, problem_key (folder battle: why the move cannot be ordered now, or ""), area and friendly_fire (folder battle: the technique's area, "" for one target, and whether it hits allies), icon_image (a pack's added specialty's icon, or ""). Lua: (): table */
  "battle.commands": BattleCommands[];
  /** The finisher: progress, goal, ready, charging (the aura), charge (as a percentage) and gauge (the charge gauge's top-left corner over the partner: x, y as percentages, or nil). Lua: (): table */
  "battle.finisher": BattleFinisher;
  /** The folder battle's order panel: active, move_key, phase, phase_percent, committed, active_target_key, active_tag, queue (move keys), queue_targets (their foes' name keys), queue_tags, target_key, target_tag, stance, bar, bar_max, broken, broken_seconds, stance_delay_seconds and notice (an order that just ended other than done: key, move_key, reason_key, by_key; or nil). Lua: (): table */
  "battle.folder": BattleFolder;
  /** Where the strip and the partner's bars are when entering and leaving: top, bottom, blink, hp_x and mp_x (or nil). Lua: (): table */
  "battle.strip": BattleStrip;
  /** The opening: step, anger (3 marks), flee (8), anger_scale, flash and pieces (the banner's pieces, with key). Lua: (): table */
  "battle.intro": BattleIntro;
  /** The numbers over the fighters: x, y (percentage), dx, dy, value, kind (damage, gain, poison), icon and advantage (2 and 1 an advantage, -1 and -2 a disadvantage, 0 none or with damage_arrows off). Lua: (): table */
  "battle.numbers": BattleNumbers[];
  /** The enemies' health bars: always and bars (enemy, x, y, left, top, fill, red, green, hp). Lua: (): table */
  "battle.hp_bars": BattleHpBars;
  /** The 1P and COM markers: fighter (0 the partner, 1 the rival), x and y (percentage). Lua: (): table */
  "battle.markers": BattleMarkers[];
  /** The stun signs over the fighters: left, top, width and height (percentage). Lua: (): table */
  "battle.stun_signs": BattleStunSigns[];
  /** The countdown over the fainted partner (x, y, digit, digit_scale, badge_scale, turn, palette), or nil. Lua: (): table? */
  "battle.death_countdown": BattleDeathCountdown | null;
  /** The player's shout (text_key, x, y, node_x, node_y, line, hop, scale), or nil. Lua: (): table? */
  "battle.shout": BattleShout | null;
  /** The end box: outcome_key, lines (parts, name_key, subject_key, amount), stats (value, max, gain), bits, money, count_delay_frames and wait_frames. Lua: (): table */
  "battle.result": BattleResult;
  /** What a cup battle shows on top: shown, name, name_y, stats, counted, stat, time_up, time_up_label, box, partner, rival, damage_label, dealt, taken and wipe. Lua: (): table */
  "battle.match": BattleMatch;
  /** The view, the cursor, the series' battles and, in a battle: round, clock, side (the player's side), wins, stalled, leave_asked, blink and arena (what the arena shows, or nil without one). Lua: (): table */
  "versus.state": VersusState;
  /** The host's setup: series and series_count, arena, arena_row and arenas. Lua: (): table */
  "versus.setup": VersusSetup;
  /** The connection: stage (creating, waiting, connecting) and code (the room code). Lua: (): table */
  "versus.connection": VersusConnection;
  /** The code typed (typed) and whether the last one was not valid (bad). Lua: (): table */
  "versus.entry": VersusEntry;
  /** The saves: player, nickname, partners and usable. Lua: (): table */
  "versus.saves": VersusSaves[];
  /** The partners (name, species_key, stats, picked) and the chosen ones (picks, their names). Lua: (): table */
  "versus.lineup": VersusLineup;
  /** The two sides, the host first: hp, max_hp, mp, max_mp, segments, finisher_ready, hover, icons (the strip), icon_images (an added specialty's image per icon, or "") and command_key (the command pointed at). Lua: (): table */
  "versus.fighters": VersusFighters[];
  /** What has happened, the latest last: key, who, what_key and amount. Lua: (): table */
  "versus.log": VersusLog[];
  /** The battles played (rounds: won, lost, draw) and the series' winner (winner). Lua: (): table */
  "versus.results": VersusResults;
  /** The score screen: round, offset, flash, black, results and sides (wins, losses, faces). Lua: (): table */
  "versus.score": VersusScore;
  /** Why it stopped: key (text key), detail and species (the name of the installed species it is about, or empty). Lua: (): table */
  "versus.error": VersusError;
  /** The screens' state: open, sample, sample_offered, field, filter, code, code_length, quick, notice, notice_key and can_retry. Lua: (): table */
  "online.state": OnlineState;
  /** The player's online profile: name, named, icon, wins, losses, draft and relay_only. Lua: (): table */
  "online.profile": OnlineProfile;
  /** The icons a profile can pick: id and label_key. Lua: (): table */
  "online.icons": OnlineIcons[];
  /** The room list: state, error, error_key, total and the rooms matching the filter (id, code, name, message, host_name, state, mode, mode_key, players, capacity, ping, ping_level, full, in_progress, joinable). Lua: (): table */
  "online.list": OnlineList;
  /** The game modes: id, label_key, description_key, short_key, available and selected. Lua: (): table */
  "online.modes": OnlineModes[];
  /** The room the player is in, or nil: code, name, host, listed, phase, phase_key, mode, mode_key, capacity, error, error_key, detail, species, start_anyway, start_key, can_start, can_ready, ready, in_progress, open_to_join, coop_difficulty, coop_difficulty_key, coop_roam, coop_roam_key and members (name, icon, host, ready, local). Lua: (): table? */
  "online.room": OnlineRoom | null;
  /** The text key of an error code; unknown codes give online.error.unknown. Lua: (code: string?): string */
  "online.error_key": string;
  /** The text key of a notice code. Lua: (code: string?): string */
  "online.notice_key": string;
  /** The score, the level and the bag, or nil while the poop cleanup is off: kit, prompt, prompt_x, prompt_y, hint, hint_x, hint_y, hint_angle, bag, capacity, score, level, level_key, level_from, next, progress, title, popup, popup_revision, streak and streak_next (-1 past the last streak prize). Lua: (): table? */
  "carer.state": CarerState | null;
  /** The next level's prize, or nil at the top level: level_key, from, items (name_key and count each), gifts, bits, happiness, bag_size and title. Lua: (): table? */
  "carer.next_reward": CarerNextReward | null;
  /** The notice shown now, or nil: key, name_key, thing_key and number. Lua: (): table? */
  "carer.notice": CarerNotice | null;
  /** The achievements in order: id, name_key, description_key, held, partner, progress and goal (nil for one without a counter), and reward (items, gifts, bits and happiness; nil without one). Lua: (): table */
  "carer.achievements": CarerAchievements[];
  /** The achievements earlier partners kept: species_key, life, id and name_key. Lua: (): table */
  "carer.legacy": CarerLegacy[];
  /** The field's weather in the battle under way: kind (empty without weather), up and down (the name keys of the specialties it favours and hinders). Lua: (): table */
  "weather.battle": WeatherBattle;
}

/** The actions of the UI API, by their Lua signature. */
export interface Actions {
  /** Asks to confirm: the page goes on or the choice takes the cursor's option. Lua: (): boolean, string? */
  "story.advance": boolean;
  /** Asks to pick an option of the choice, from 0. Lua: (option: integer): boolean, string? */
  "story.choose": boolean;
  /** Asks to cancel, like the cancel button. Lua: (): boolean, string? */
  "story.cancel": boolean;
  /** Answers with one of its options, from 0. Lua: (option: integer): boolean, string? */
  "dialog.answer": boolean;
  /** Cancels: no to a question, accept to a notice. Lua: (): boolean, string? */
  "dialog.cancel": boolean;
  /** Asks to type grid letters at the end of the name. Lua: (letters: string): boolean, string? */
  "naming.write": boolean;
  /** Asks to remove the last letter. Lua: (): boolean, string? */
  "naming.erase": boolean;
  /** Asks to accept the name; the game does not take an empty one. Lua: (): boolean, string? */
  "naming.accept": boolean;
  /** Asks to praise it. Lua: (): boolean */
  "partner.praise": boolean;
  /** Asks to scold it. Lua: (): boolean */
  "partner.scold": boolean;
  /** Asks to equip or remove the move of that slot of the species. Lua: (slot: integer): boolean, string? */
  "partner.toggle_technique": boolean;
  /** Asks to use the item of a slot. Lua: (index: integer): boolean, string? */
  "bag.use": boolean;
  /** Asks to drop the item of a slot. Lua: (index: integer): boolean, string? */
  "bag.drop": boolean;
  /** Asks to swap two slots. Lua: (from: integer, to: integer): boolean, string? */
  "bag.move": boolean;
  /** Asks to sort the bag in an order. Lua: (order: integer): boolean, string? */
  "bag.sort": boolean;
  /** Asks to give an option a value; checks the type and the values it accepts, and refuses an option the game fixes. Lua: (name: string, value: any): boolean, string? */
  "options.set": boolean;
  /** Asks to put every option of the style group on one side, classic or retail; those the game fixes stay as they are. Lua: (style: string): boolean, string? */
  "options.set_style": boolean;
  /** Asks the partner to follow a command of the strip (its command); only in the fight phase, or a stance in a Folder battle's opening. Lua: (command: integer): boolean, string? */
  "battle.command": boolean;
  /** A press of the finisher's charge; only in the fight phase. Lua: (): boolean, string? */
  "battle.charge": boolean;
  /** Asks to open the bag over the battle (the partner_menu screen); only in the fight phase. Lua: (): boolean, string? */
  "battle.open_bag": boolean;
  /** Asks to close the bag and return to the battle. Lua: (): boolean, string? */
  "battle.close_bag": boolean;
  /** The end box has finished: the battle closes; only in the end phase. Lua: (): boolean, string? */
  "battle.close": boolean;
  /** A point or a bit counted in the end box (its sound); only in the end phase. Lua: (): boolean, string? */
  "battle.end_count": boolean;
  /** All the bits in (the sound that ends the count); only in the end phase. Lua: (): boolean, string? */
  "battle.end_counted": boolean;
  /** A step in the view: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next or finisher (the finisher, with its meter full). Lua: (step: string): boolean, string? */
  "versus.step": boolean;
  /** Goes to a row of the view (or to a command of the player's strip) and confirms it. Lua: (row: integer): boolean, string? */
  "versus.pick": boolean;
  /** The rooms screens opened. Lua: (): boolean */
  "online.open": boolean;
  /** The rooms screens closed. Lua: (): boolean */
  "online.close": boolean;
  /** Asks for the list again. Lua: (): boolean */
  "online.refresh": boolean;
  /** The text field that takes the keyboard: filter, code, name or nil. Lua: (field: string?): boolean, string? */
  "online.edit": boolean;
  /** Replaces the room search's text. Lua: (value: string): boolean, string? */
  "online.set_filter": boolean;
  /** Replaces the code field's text. Lua: (value: string): boolean, string? */
  "online.set_code": boolean;
  /** Opens a room: public (listed) or private (by code only). Lua: (public: boolean): boolean, string? */
  "online.host": boolean;
  /** Joins a listed room. Lua: (room_id: string): boolean, string? */
  "online.join": boolean;
  /** Joins a room by a code, or by the typed one. Lua: (code: string?): boolean, string? */
  "online.join_by_code": boolean;
  /** Joins the first open playable room, or answers quick = none. Lua: (): boolean */
  "online.quick_match": boolean;
  /** The host picks the room's mode. Lua: (id: string): boolean, string? */
  "online.set_mode": boolean;
  /** The guest marks itself ready or not. Lua: (ready: boolean): boolean, string? */
  "online.set_ready": boolean;
  /** The host starts the game. Lua: (): boolean */
  "online.start": boolean;
  /** The host says whether its game, once under way, takes new players or only guests coming back. Lua: (open: boolean): boolean, string? */
  "online.set_open_to_join": boolean;
  /** The host sets the room's roam before its game starts: together or free. Lua: (roam: string): boolean, string? */
  "online.set_coop_roam": boolean;
  /** Leaves the room. Lua: (): boolean */
  "online.leave": boolean;
  /** Replaces the name being typed on the profile screen. Lua: (value: string): boolean, string? */
  "online.set_name_draft": boolean;
  /** Keeps the typed name as the profile's. Lua: (): boolean */
  "online.save_name": boolean;
  /** Changes the profile's icon. Lua: (id: string): boolean, string? */
  "online.set_icon": boolean;
  /** Connects the next rooms through the server's relay only, or directly when possible. Lua: (on: boolean): boolean, string? */
  "online.set_relay_only": boolean;
  /** Asks again for the room last asked for, after a failure. Lua: (): boolean */
  "online.retry": boolean;
  /** Clears the notice, the quick match's answer and a closed room. Lua: (): boolean */
  "online.dismiss": boolean;
  /** Switches to the sample rooms and back. Lua: (on: boolean): boolean, string? */
  "online.set_sample": boolean;
}

/** What story.textbox gives. */
export interface StoryTextbox {
  open: boolean;
  kind: string;
  size: { columns: number; rows: number; };
  top: boolean;
  opening: number;
  origin?: { x: number; y: number; };
  prompt: boolean;
  input: string;
  page: number;
  speaker: { name: string; kind: string; };
  rows: { runs: { text: string; color: number; }[]; }[];
  cursor_row: number;
  cursor_columns: number;
}

/** What story.choice gives. */
export interface StoryChoice {
  options: { text: string; row: number; }[];
  cursor: number;
}

/** What dialog.state gives. */
export interface DialogState {
  text_key: string;
  file: string;
  question: boolean;
  start_on_yes: boolean;
  at_title: boolean;
  options: { id: string; label_key: string; yes: boolean; }[];
}

/** A row of what dialog.options gives. */
export interface DialogOptions {
  id: string;
  label_key: string;
  yes: boolean;
}

/** What naming.state gives. */
export interface NamingState {
  title_key: string;
  length: number;
  letters: string[];
  name: string;
  grid: { rows: number; columns: number; };
  cursor: { row: number; column: number; button?: string; };
  page: { index: number; count: number; name_key: string; };
}

/** What clock.now gives. */
export interface ClockNow {
  year: number;
  day: number;
  hour: number;
  minute: number;
  night: boolean;
  phase: string;
  running: boolean;
}

/** What field.minimap gives. */
export interface FieldMinimap {
  shown: boolean;
  covered: boolean;
  size: string;
  exit?: string;
}

/** What field.player gives. */
export interface FieldPlayer {
  x: number;
  y: number;
}

/** What field.shop_job gives. */
export interface FieldShopJob {
  tally: number;
  goal: number;
  better_pay: number;
  customer: number;
  customers: number;
  top: number;
  bonus: number;
  bonus_icon: string;
  bonus_icon_rect: string;
  tier: string;
  improved: boolean;
}

/** A row of what field.dangers gives. */
export interface FieldDangers {
  slot: number;
  x: number;
  y: number;
}

/** What field.farm_bubble gives. */
export interface FieldFarmBubble {
  x: number;
  y: number;
  icon: string;
  icon_rect: string;
}

/** What partner.status gives. */
export interface PartnerStatus {
  meters: { id: string; label_key: string; value: number; min: number; max: number; two_tone: boolean; mood: string; }[];
  pools: { id: string; label_key: string; value: number; max: number; }[];
  area?: string;
}

/** A row of what partner.needs gives. */
export interface PartnerNeeds {
  id: string;
  label_key: string;
  active: boolean;
  urgency: number;
}

/** A row of what partner.alerts gives. */
export interface PartnerAlerts {
  id: string;
  label_key: string;
  active: boolean;
  icon: string;
  icon_rect: string;
}

/** What partner.care gives. */
export interface PartnerCare {
  rows: { need: string; filter: string; urgent: boolean; slot?: number; item: string; item_count: number; }[];
  urgent: boolean;
}

/** A row of what partner.gauges gives. */
export interface PartnerGauges {
  id: string;
  label_key: string;
  value: number;
  max: number;
  fill: number;
  active: boolean;
}

/** What partner.bubble gives. */
export interface PartnerBubble {
  visible: boolean;
  x: number;
  y: number;
  evolving?: number;
}

/** What partner.extras gives. */
export interface PartnerExtras {
  care_mistakes: number;
  battles: number;
  lifetime_hours: number;
}

/** What bag.slot gives. */
export interface BagSlot {
  empty: boolean;
  name: string;
  description: string;
  description_species: string;
  count: number;
  dimmed: boolean;
  usable: boolean;
  discardable: boolean;
  item_color: number;
  icon: string;
  icon_rect: string;
  favorite: boolean;
  care: string;
}

/** What bag.result gives. */
export interface BagResult {
  key: string;
  item: string;
}

/** What player.profile gives. */
export interface PlayerProfile {
  name: string;
  level?: number;
  bits?: number;
  seconds?: number;
  raised?: number;
  medals?: number;
  items: number[];
  cards: number[];
}

/** A row of what player.medals gives. */
export interface PlayerMedals {
  held: boolean;
  name_key: string;
}

/** A row of what player.tools gives. */
export interface PlayerTools {
  id: string;
  owned: boolean;
  sprite: string;
  icon: string;
  icon_rect: string;
  gauge: string;
  gauge_full: boolean;
}

/** What player.city gives. */
export interface PlayerCity {
  recruited: string;
  species: string;
  total: number;
  prosperity: number;
}

/** A row of what options.list gives. */
export interface OptionsList {
  name: "angemon_event_zone" | "animated_icons" | "antialiasing" | "auto_pause" | "auto_quality" | "autosave" | "battle_bag_filter" | "battle_bits" | "battle_speed" | "battle_start_stance" | "battle_system" | "boosted_techniques" | "bulk_trades" | "camera_depth" | "canonical_stages" | "card_figures" | "card_motion" | "card_shop" | "care_bubbles" | "care_menu" | "chibi_style" | "choose_egg_after_lives_lost" | "continuous_music" | "coop_difficulty" | "coop_open_to_join" | "coop_roam" | "damage_arrows" | "danger_alert" | "dev_tools" | "difficulty" | "digital_time" | "effects_volume" | "enemy_hp_bars" | "enhanced_lighting" | "evolution_requirements" | "evolution_timer_info" | "extra_toilets" | "fair_trades" | "farm_bubble" | "fast_tallies" | "favorite_food" | "frame_limit" | "frame_tall_partner" | "free_exploration" | "fullscreen" | "game_speed" | "generous_talk" | "graphics_preset" | "gym_sessions" | "hd_scenery" | "hold_to_cancel_evolution" | "island_nature" | "item_art" | "language" | "living_maps" | "long_names" | "map_art" | "menu_vitals" | "minimap" | "minimap_enemies" | "minimap_items" | "minimap_size" | "minimap_visible" | "model_characters" | "music_volume" | "name_spacing" | "nature_volume" | "need_bubble_stack" | "need_bubble_style" | "need_meters" | "notebook_hints" | "notebook_style" | "optional_partner_name" | "poop_cleanup" | "quick_battle_start" | "random_eligible_evolution" | "rare_items" | "reduce_flashes" | "reduced_motion" | "refresh_rate" | "remember_chart_place" | "render_scale" | "reverb" | "roaming_rare_chance" | "save_notice" | "scenery_quality" | "seasons" | "shadows" | "shop_extras" | "shop_job_bar" | "shop_job_mode" | "skip_evolution" | "smooth_motion" | "sprint" | "status_extras" | "stream_effects" | "text_font" | "texture_filter" | "touch_opacity" | "touch_scale" | "translated_signs" | "ui_addon" | "ui_plugins" | "ui_scale" | "ui_skin" | "vivid_colors" | "vsync" | "walk_as_rookie" | "walk_control" | "weather" | "weather_effects" | "whamon_in_water" | "widescreen_pictures" | "wild_evolution" | "world_map";
  kind: string;
  label_key: string;
  help_key: string;
  help_prompt?: string;
  tab: string;
  default: unknown;
  original?: unknown;
  values?: string[];
  texts?: string;
  min?: number;
  max?: number;
  classic?: unknown;
  retail?: unknown;
}

/** What battle.state gives. */
export interface BattleState {
  phase: string;
  active: boolean;
  fast: boolean;
  frame_seconds: number;
  bag: { available: boolean; open: boolean; item_in_flight: boolean; };
  revive_seconds?: number;
  match_seconds?: number;
  cup: boolean;
  helper: boolean;
}

/** A row of what battle.fighters gives. */
export interface BattleFighters {
  name_key: string;
  status_key: string;
  hp: number;
  max_hp: number;
  mp: number;
  max_mp: number;
  fainted: boolean;
  hp_bar: boolean;
  id: number;
  tag: string;
  targeted: boolean;
  queued: boolean;
  revive_seconds?: number;
}

/** A row of what battle.allies gives. */
export interface BattleAllies extends BattleFighters {
  order_key: string;
  throw_target: boolean;
}

/** A row of what battle.commands gives. */
export interface BattleCommands {
  command: number;
  label_key: string;
  icon: string;
  available: boolean;
  current: boolean;
  mp_cost: number;
  problem_key: string;
  area: string;
  friendly_fire: boolean;
  icon_image: string;
}

/** What battle.finisher gives. */
export interface BattleFinisher {
  progress: number;
  goal: number;
  ready: boolean;
  charging: boolean;
  charge: number;
  gauge?: { x: number; y: number; };
}

/** What battle.folder gives. */
export interface BattleFolder {
  active: boolean;
  move_key: string;
  phase: string;
  phase_percent: number;
  committed: boolean;
  active_target_key: string;
  active_tag: string;
  queue: string[];
  queue_targets: string[];
  queue_tags: string[];
  stance: string;
  broken_seconds: number;
  stance_delay_seconds: number;
  target_tag: string;
  bar: number;
  bar_max: number;
  broken: boolean;
  target_key: string;
  notice?: { key: string; move_key: string; reason_key: string; by_key: string; };
}

/** What battle.strip gives. */
export interface BattleStrip {
  top: number;
  bottom: number;
  blink: boolean;
  hp_x?: number;
  mp_x?: number;
}

/** What battle.intro gives. */
export interface BattleIntro {
  step: string;
  anger: { shown: boolean; x: number; y: number; }[];
  flee: { shown: boolean; x: number; y: number; }[];
  anger_scale: number;
  flash: number;
  pieces: { key: string; x: number; y: number; width: number; height: number; texture: number; trail: number; left: number; }[];
}

/** A row of what battle.numbers gives. */
export interface BattleNumbers {
  x: number;
  y: number;
  dx: number;
  dy: number;
  value: number;
  kind: string;
  icon?: string;
  advantage: number;
}

/** What battle.hp_bars gives. */
export interface BattleHpBars {
  always: boolean;
  bars: { enemy: number; x: number; y: number; left: number; top: number; fill: number; red: number; green: number; hp: number; }[];
}

/** A row of what battle.markers gives. */
export interface BattleMarkers {
  fighter: number;
  x: number;
  y: number;
}

/** A row of what battle.stun_signs gives. */
export interface BattleStunSigns {
  left: number;
  top: number;
  width: number;
  height: number;
}

/** What battle.death_countdown gives. */
export interface BattleDeathCountdown {
  x: number;
  y: number;
  digit: number;
  digit_scale: number;
  badge_scale: number;
  turn: number;
  palette: number;
}

/** What battle.shout gives. */
export interface BattleShout {
  text_key: string;
  x: number;
  y: number;
  node_x: number;
  node_y: number;
  line: number;
  hop: number;
  scale: number;
}

/** What battle.result gives. */
export interface BattleResult {
  outcome_key: string;
  lines: { parts: string[]; name_key: string; subject_key: string; amount: number; }[];
  stats: { value: number; max: number; gain: number; }[];
  bits: number;
  money: number;
  count_delay_frames: number;
  wait_frames: number;
}

/** What battle.match gives. */
export interface BattleMatch {
  shown: boolean;
  name: string;
  name_y: number;
  stats: boolean;
  counted: boolean;
  stat: { label: string; value: number; width: number; }[];
  time_up: boolean;
  time_up_label: string;
  box: boolean;
  partner: string;
  rival: string;
  damage_label: string;
  dealt: number;
  taken: number;
  wipe: number[];
}

/** What versus.state gives. */
export interface VersusState {
  view: string;
  cursor: number;
  battles: number;
  round: number;
  clock: number;
  side: number;
  wins: number[];
  stalled: boolean;
  leave_asked: boolean;
  blink: boolean;
  arena?: string;
}

/** What versus.setup gives. */
export interface VersusSetup {
  series: number;
  series_count: number;
  arena: number;
  arena_row: number;
  arenas: number;
}

/** What versus.connection gives. */
export interface VersusConnection {
  stage: string;
  code: string;
}

/** What versus.entry gives. */
export interface VersusEntry {
  typed: string;
  bad: boolean;
}

/** A row of what versus.saves gives. */
export interface VersusSaves {
  player: string;
  nickname: string;
  partners: number;
  usable: boolean;
}

/** What versus.lineup gives. */
export interface VersusLineup {
  partners: { name: string; species_key: string; stats: string; picked: boolean; }[];
  picks: string[];
}

/** A row of what versus.fighters gives. */
export interface VersusFighters {
  hp: number;
  max_hp: number;
  mp: number;
  max_mp: number;
  segments: number;
  finisher_ready: boolean;
  hover: number;
  icons: string[];
  icon_images: string[];
  command_key: string;
}

/** A row of what versus.log gives. */
export interface VersusLog {
  key: string;
  who: string;
  what_key: string;
  amount: number;
}

/** What versus.results gives. */
export interface VersusResults {
  rounds: string[];
  winner: string;
}

/** What versus.score gives. */
export interface VersusScore {
  round: number;
  offset: number;
  flash: boolean;
  black: number;
  results: string[];
  sides: { wins: number; losses: number; faces: number[]; }[];
}

/** What versus.error gives. */
export interface VersusError {
  key: string;
  detail: string;
  species: string;
}

/** What online.state gives. */
export interface OnlineState {
  open: boolean;
  sample: boolean;
  sample_offered: boolean;
  field: string;
  filter: string;
  code: string;
  code_length: number;
  quick: string;
  notice: string;
  notice_key: string;
  can_retry: boolean;
}

/** What online.profile gives. */
export interface OnlineProfile {
  name: string;
  named: boolean;
  icon: string;
  wins: number;
  losses: number;
  draft: string;
  relay_only: boolean;
}

/** A row of what online.icons gives. */
export interface OnlineIcons {
  id: string;
  label_key: string;
}

/** What online.list gives. */
export interface OnlineList {
  state: string;
  error: string;
  error_key: string;
  total: number;
  rooms: { id: string; code: string; name: string; message: string; host_name: string; state: string; mode: string; mode_key: string; players: number; capacity: number; ping: number; ping_level: number; full: boolean; in_progress: boolean; joinable: boolean; }[];
}

/** A row of what online.modes gives. */
export interface OnlineModes {
  id: string;
  label_key: string;
  description_key: string;
  short_key: string;
  available: boolean;
  selected: boolean;
}

/** What online.room gives. */
export interface OnlineRoom {
  code: string;
  name: string;
  host: boolean;
  listed: boolean;
  phase: string;
  phase_key: string;
  mode: string;
  mode_key: string;
  capacity: number;
  error: string;
  error_key: string;
  detail: string;
  species: string;
  start_anyway: boolean;
  start_key: string;
  can_start: boolean;
  can_ready: boolean;
  ready: boolean;
  in_progress: boolean;
  open_to_join: boolean;
  coop_difficulty: string;
  coop_difficulty_key?: string;
  coop_roam: string;
  coop_roam_key?: string;
  members: { name: string; icon: string; host: boolean; ready: boolean; local: boolean; arriving: boolean; }[];
}

/** What carer.state gives. */
export interface CarerState {
  kit: boolean;
  prompt: string;
  prompt_x: number;
  prompt_y: number;
  hint: string;
  hint_x: number;
  hint_y: number;
  hint_angle: number;
  bag: number;
  capacity: number;
  score: number;
  level: number;
  level_key: string;
  level_from: number;
  next: number;
  progress: number;
  title: boolean;
  popup: number;
  popup_revision: number;
  streak: number;
  streak_next: number;
}

/** What carer.next_reward gives. */
export interface CarerNextReward {
  items: { name_key: string; count: number; }[];
  gifts: number;
  bits: number;
  happiness: number;
  level_key: string;
  from: number;
  bag_size: number;
  title: boolean;
}

/** What carer.notice gives. */
export interface CarerNotice {
  key: string;
  name_key: string;
  thing_key: string;
  number: number;
}

/** A row of what carer.achievements gives. */
export interface CarerAchievements {
  id: string;
  name_key: string;
  description_key: string;
  held: boolean;
  partner: boolean;
  progress?: number;
  goal?: number;
  reward?: { items: { name_key: string; count: number; }[]; gifts: number; bits: number; happiness: number; };
}

/** A row of what carer.legacy gives. */
export interface CarerLegacy {
  species_key: string;
  life: number;
  id: string;
  name_key: string;
}

/** What weather.battle gives. */
export interface WeatherBattle {
  kind: string;
  up: string[];
  down: string[];
}

/** The stable id of every entry, by screen, kind and name (contract.ids). */
export interface EntryIds {
  "hud/Setting/hud.revision": 1;
  "hud/Setting/hud.shown": 2;
  "hud/Setting/hud.clock.year": 3;
  "hud/Setting/hud.clock.day": 4;
  "hud/Setting/hud.clock.hour": 5;
  "hud/Setting/hud.clock.minute": 6;
  "hud/Setting/hud.clock.night": 7;
  "hud/Setting/hud.clock.phase": 8;
  "hud/Setting/hud.meter.<n>.label": 9;
  "hud/Setting/hud.meter.<n>.value": 10;
  "hud/Setting/hud.meter.<n>.min": 11;
  "hud/Setting/hud.meter.<n>.max": 12;
  "hud/Setting/hud.meter.<n>.mood": 13;
  "hud/Setting/hud.meter.<n>.two_tone": 14;
  "hud/Setting/hud.pool.<n>.label": 15;
  "hud/Setting/hud.pool.<n>.value": 16;
  "hud/Setting/hud.pool.<n>.max": 17;
  "hud/Setting/hud.alert.<n>.label": 18;
  "hud/Setting/hud.alert.<n>.active": 19;
  "hud/Setting/hud.alert.<n>.icon": 20;
  "hud/Setting/hud.alert.<n>.icon_rect": 21;
  "hud/Setting/hud.care.count": 22;
  "hud/Setting/hud.care.<n>.need": 23;
  "hud/Setting/hud.care.<n>.filter": 24;
  "hud/Setting/hud.care.<n>.urgent": 25;
  "hud/Setting/hud.care.urgent": 26;
  "hud/Setting/hud.need.<n>.label": 27;
  "hud/Setting/hud.need.<n>.active": 28;
  "hud/Setting/hud.need.<n>.urgency": 29;
  "hud/Setting/hud.gauge.<n>.label": 30;
  "hud/Setting/hud.gauge.<n>.need": 31;
  "hud/Setting/hud.gauge.<n>.value": 32;
  "hud/Setting/hud.gauge.<n>.max": 33;
  "hud/Setting/hud.gauge.<n>.fill": 34;
  "hud/Setting/hud.danger.revision": 35;
  "hud/Setting/hud.danger.<n>.visible": 36;
  "hud/Setting/hud.danger.<n>.x": 37;
  "hud/Setting/hud.danger.<n>.y": 38;
  "hud/Setting/hud.farm.revision": 39;
  "hud/Setting/hud.farm.visible": 40;
  "hud/Setting/hud.farm.x": 41;
  "hud/Setting/hud.farm.y": 42;
  "hud/Setting/hud.farm.icon": 43;
  "hud/Setting/hud.farm.icon_rect": 44;
  "hud/Setting/hud.partner.area": 45;
  "hud/Setting/hud.partner.revision": 46;
  "hud/Setting/hud.partner.x": 47;
  "hud/Setting/hud.partner.y": 48;
  "hud/Setting/hud.partner.visible": 49;
  "hud/Setting/hud.partner.evolving": 50;
  "hud/Setting/hud.minimap_allowed": 51;
  "hud/Setting/hud.minimap_covered": 52;
  "hud/Setting/battle.active": 53;
  "hud/Setting/screen_fade": 54;
  "hud/Setting/map_title_key": 55;
  "hud/Setting/shop_job.shown": 56;
  "hud/Setting/shop_job.tally": 57;
  "hud/Setting/shop_job.goal": 58;
  "hud/Setting/shop_job.better_pay": 59;
  "hud/Setting/shop_job.customers": 60;
  "hud/Setting/shop_job.customer": 61;
  "hud/Setting/shop_job.top": 62;
  "hud/Setting/shop_job.bonus": 63;
  "hud/Setting/shop_job.bonus_icon": 64;
  "hud/Setting/shop_job.bonus_icon_rect": 65;
  "hud/Setting/shop_job.tier": 66;
  "hud/Setting/shop_job.improved": 67;
  "hud/Setting/shop_job.revision": 68;
  "hud/Option/minimap": 69;
  "hud/Option/minimap_size": 70;
  "hud/Option/digital_time": 71;
  "hud/Option/need_bubble_stack": 72;
  "hud/Option/need_bubble_style": 73;
  "hud/Option/need_meters": 74;
  "hud/Option/care_menu": 75;
  "hud/Option/care_bubbles": 76;
  "hud/Option/danger_alert": 77;
  "hud/Option/farm_bubble": 78;
  "hud/Command/open_menu": 79;
  "hud/Command/shop_job_rules": 80;
  "hud/Option/minimap_visible": 81;
  "pause_menu/Setting/pause_menu.at_title": 82;
  "pause_menu/Setting/pause_menu.start_page": 83;
  "pause_menu/Setting/pause_menu.preview_player": 84;
  "pause_menu/Setting/pause_menu.sleep_enabled": 85;
  "pause_menu/Setting/pause_menu.praise_enabled": 86;
  "pause_menu/Setting/pause_menu.fishing": 87;
  "pause_menu/Setting/hud.clock.year": 88;
  "pause_menu/Setting/hud.clock.day": 89;
  "pause_menu/Setting/field.player_x": 90;
  "pause_menu/Setting/field.player_y": 91;
  "pause_menu/Setting/tamer_look.offered": 92;
  "pause_menu/Setting/season": 93;
  "pause_menu/Setting/player.name": 94;
  "pause_menu/Setting/player.level": 95;
  "pause_menu/Setting/player.bits": 96;
  "pause_menu/Setting/player.seconds": 97;
  "pause_menu/Setting/player.raised": 98;
  "pause_menu/Setting/player.medals": 99;
  "pause_menu/Setting/player.medals.held": 100;
  "pause_menu/Setting/player.medal.<n>.name": 101;
  "pause_menu/Setting/player.medal.<n>.line.<n>": 102;
  "pause_menu/Setting/player.items.held": 103;
  "pause_menu/Setting/player.cards.copies": 104;
  "pause_menu/Setting/player.card.<n>.palette": 105;
  "pause_menu/Setting/player.chart.count": 106;
  "pause_menu/Setting/player.chart.<n>.id": 107;
  "pause_menu/Setting/player.chart.<n>.name": 108;
  "pause_menu/Setting/player.chart.<n>.level": 109;
  "pause_menu/Setting/player.chart.<n>.source": 110;
  "pause_menu/Setting/player.chart.<n>.<id>": 111;
  "pause_menu/Setting/player.chart.<n>.from.<n>": 112;
  "pause_menu/Setting/player.chart.<n>.to.<n>": 113;
  "pause_menu/Setting/player.chart.detail.<id>.<n>.<n>": 114;
  "pause_menu/Setting/player.chart.detail.layout_ready": 115;
  "pause_menu/Setting/player.chart.detail.paths_ready": 116;
  "pause_menu/Setting/player.chart.raised": 117;
  "pause_menu/Setting/player.chart.mega": 118;
  "pause_menu/Setting/player.chart.partner": 119;
  "pause_menu/Setting/player.chart.partner_name": 120;
  "pause_menu/Setting/player.chart.preview": 121;
  "pause_menu/Setting/player.city.species": 122;
  "pause_menu/Setting/player.city.levels": 123;
  "pause_menu/Setting/player.city.points": 124;
  "pause_menu/Setting/player.city.recruited": 125;
  "pause_menu/Setting/player.city.ids": 126;
  "pause_menu/Setting/player.city.residents": 127;
  "pause_menu/Setting/player.city.total": 128;
  "pause_menu/Setting/player.city.prosperity": 129;
  "pause_menu/Setting/player.perks.on": 130;
  "pause_menu/Setting/player.perks.level.<n>": 131;
  "pause_menu/Setting/evoreq.version": 132;
  "pause_menu/Setting/evoreq.ready": 133;
  "pause_menu/Setting/evoreq.random": 134;
  "pause_menu/Setting/evoreq.hours": 135;
  "pause_menu/Setting/evoreq.partner": 136;
  "pause_menu/Setting/evoreq.partner.<id>": 137;
  "pause_menu/Setting/evoreq.req.<id>": 138;
  "pause_menu/Command/open_partner_menu": 139;
  "pause_menu/Report/pause_menu.portrait": 140;
  "pause_menu/Report/pause_menu.medal": 141;
  "pause_menu/Command/praise": 142;
  "pause_menu/Command/scold": 143;
  "pause_menu/Command/sleep": 144;
  "pause_menu/Command/fish": 145;
  "pause_menu/Command/quick_save": 146;
  "pause_menu/Command/to_title": 147;
  "pause_menu/Command/quit": 148;
  "pause_menu/Command/title_options_back": 149;
  "pause_menu/Option/language": 150;
  "pause_menu/Option/fullscreen": 151;
  "pause_menu/Option/vsync": 152;
  "pause_menu/Option/ui_scale": 153;
  "pause_menu/Setting/touch.available": 154;
  "pause_menu/Setting/refresh_rate.available": 155;
  "pause_menu/Option/touch_scale": 156;
  "pause_menu/Option/touch_opacity": 157;
  "pause_menu/Option/refresh_rate": 158;
  "pause_menu/Option/ui_skin": 159;
  "pause_menu/Option/ui_addon": 160;
  "pause_menu/Setting/ui_addons": 161;
  "pause_menu/Setting/ui_addon.name.<id>": 162;
  "pause_menu/Setting/ui_addon.safe": 163;
  "pause_menu/Option/ui_plugins": 164;
  "pause_menu/Setting/ui_plugins.count": 165;
  "pause_menu/Command/ui_addon_reload": 166;
  "pause_menu/Option/text_font": 167;
  "pause_menu/Option/walk_control": 168;
  "pause_menu/Option/autosave": 169;
  "pause_menu/Option/world_map": 170;
  "pause_menu/Option/minimap": 171;
  "pause_menu/Option/minimap_size": 172;
  "pause_menu/Option/minimap_items": 173;
  "pause_menu/Option/minimap_enemies": 174;
  "pause_menu/Option/bulk_trades": 175;
  "pause_menu/Option/long_names": 176;
  "pause_menu/Option/optional_partner_name": 177;
  "pause_menu/Option/evolution_requirements": 178;
  "pause_menu/Option/canonical_stages": 179;
  "pause_menu/Option/status_extras": 180;
  "pause_menu/Option/rare_items": 181;
  "pause_menu/Option/battle_speed": 182;
  "pause_menu/Option/game_speed": 183;
  "pause_menu/Option/battle_bits": 184;
  "pause_menu/Option/auto_pause": 185;
  "pause_menu/Option/enemy_hp_bars": 186;
  "pause_menu/Option/gym_sessions": 187;
  "pause_menu/Option/quick_battle_start": 188;
  "pause_menu/Option/difficulty": 189;
  "pause_menu/Option/shop_job_mode": 190;
  "pause_menu/Option/battle_system": 191;
  "pause_menu/Option/battle_start_stance": 192;
  "pause_menu/Option/coop_difficulty": 193;
  "pause_menu/Option/coop_open_to_join": 194;
  "pause_menu/Option/coop_roam": 195;
  "pause_menu/Option/roaming_rare_chance": 196;
  "pause_menu/Option/skip_evolution": 197;
  "pause_menu/Option/fast_tallies": 198;
  "pause_menu/Option/frame_tall_partner": 199;
  "pause_menu/Option/walk_as_rookie": 200;
  "pause_menu/Option/stream_effects": 201;
  "pause_menu/Option/hold_to_cancel_evolution": 202;
  "pause_menu/Option/evolution_timer_info": 203;
  "pause_menu/Option/random_eligible_evolution": 204;
  "pause_menu/Option/choose_egg_after_lives_lost": 205;
  "pause_menu/Option/generous_talk": 206;
  "pause_menu/Option/extra_toilets": 207;
  "pause_menu/Option/poop_cleanup": 208;
  "pause_menu/Option/angemon_event_zone": 209;
  "pause_menu/Option/whamon_in_water": 210;
  "pause_menu/Option/boosted_techniques": 211;
  "pause_menu/Option/weather_effects": 212;
  "pause_menu/Option/wild_evolution": 213;
  "pause_menu/Option/auto_quality": 214;
  "pause_menu/Option/graphics_preset": 215;
  "pause_menu/Setting/graphics.mode": 216;
  "pause_menu/Setting/graphics.gpu": 217;
  "pause_menu/Setting/graphics.auto_reason": 218;
  "pause_menu/Option/render_scale": 219;
  "pause_menu/Option/frame_limit": 220;
  "pause_menu/Option/smooth_motion": 221;
  "pause_menu/Option/hd_scenery": 222;
  "pause_menu/Option/scenery_quality": 223;
  "pause_menu/Option/antialiasing": 224;
  "pause_menu/Option/texture_filter": 225;
  "pause_menu/Option/model_characters": 226;
  "pause_menu/Option/widescreen_pictures": 227;
  "pause_menu/Option/enhanced_lighting": 228;
  "pause_menu/Option/vivid_colors": 229;
  "pause_menu/Option/shadows": 230;
  "pause_menu/Option/chibi_style": 231;
  "pause_menu/Option/weather": 232;
  "pause_menu/Option/seasons": 233;
  "pause_menu/Option/music_volume": 234;
  "pause_menu/Option/effects_volume": 235;
  "pause_menu/Option/continuous_music": 236;
  "pause_menu/Option/reverb": 237;
  "pause_menu/Option/translated_signs": 238;
  "pause_menu/Option/digital_time": 239;
  "pause_menu/Option/save_notice": 240;
  "pause_menu/Option/need_bubble_stack": 241;
  "pause_menu/Option/need_bubble_style": 242;
  "pause_menu/Option/need_meters": 243;
  "pause_menu/Option/care_menu": 244;
  "pause_menu/Option/care_bubbles": 245;
  "pause_menu/Option/sprint": 246;
  "pause_menu/Option/battle_bag_filter": 247;
  "pause_menu/Option/menu_vitals": 248;
  "pause_menu/Option/farm_bubble": 249;
  "pause_menu/Option/danger_alert": 250;
  "pause_menu/Option/damage_arrows": 251;
  "pause_menu/Option/shop_job_bar": 252;
  "pause_menu/Option/name_spacing": 253;
  "pause_menu/Option/shop_extras": 254;
  "pause_menu/Option/remember_chart_place": 255;
  "pause_menu/Option/animated_icons": 256;
  "pause_menu/Option/favorite_food": 257;
  "pause_menu/Option/reduce_flashes": 258;
  "pause_menu/Argument/entry": 259;
  "ui_notice/Setting/ui_addon.problem": 260;
  "screenshot_notice/Setting/screenshot.file": 261;
  "stream_notice/Setting/stream.choices": 262;
  "stream_notice/Setting/stream.tallies": 263;
  "stream_notice/Setting/stream.seconds": 264;
  "stream_notice/Setting/stream.fired": 265;
  "software_notice/Setting/software_mode": 266;
  "software_notice/Setting/software_notice.kind": 267;
  "software_notice/Setting/software_notice.reason": 268;
  "software_notice/Setting/software_notice.<value>": 269;
  "field_item_notice/Setting/field_item_notice.text": 270;
  "field_item_notice/Setting/field_item_notice.item": 271;
  "field_item_notice/Setting/field_item_notice.answer": 272;
  "field_item_notice/Setting/field_item_notice.phase": 273;
  "field_item_notice/Setting/field.player_x": 274;
  "field_item_notice/Setting/field.player_y": 275;
  "field_item_notice/Command/field_item_notice_ok": 276;
  "field_item_notice/Command/field_item_notice_closed": 277;
  "award_notice/Setting/award_notice.lines": 278;
  "award_notice/Setting/award_notice.color": 279;
  "award_notice/Setting/award_notice.name": 280;
  "award_notice/Command/award_notice_ok": 281;
  "fishing_notice/Setting/fishing_notice.text": 282;
  "fishing_notice/Setting/fishing_notice.item": 283;
  "fishing_notice/Setting/fishing_notice.size": 284;
  "fishing_notice/Command/fishing_notice_ok": 285;
  "save_indicator/Setting/save_indicator.text": 286;
  "save_indicator/Setting/save_indicator.opacity": 287;
  "save_indicator/Setting/save_indicator.lift": 288;
  "save_indicator/Setting/save_indicator.figure": 289;
  "evolution_notice/Setting/evolution_notice.cancel": 290;
  "evolution_notice/Setting/evolution_notice.fill": 291;
  "evolution_notice/Setting/evolution_notice.life": 292;
  "evolution_notice/Setting/evolution_notice.stage": 293;
  "coop_hud/Setting/coop_hud.tag.visible": 294;
  "coop_hud/Setting/coop_hud.tag.x": 295;
  "coop_hud/Setting/coop_hud.tag.y": 296;
  "coop_hud/Setting/coop_hud.tag.name": 297;
  "coop_hud/Setting/coop_hud.tag.name_key": 298;
  "coop_hud/Setting/coop_hud.tag.number": 299;
  "coop_hud/Setting/coop_hud.tag.revision": 300;
  "coop_hud/Setting/coop_hud.tag.trade": 301;
  "coop_hud/Setting/coop_hud.tag.training": 302;
  "coop_hud/Setting/coop_hud.tag.<n>.visible": 303;
  "coop_hud/Setting/coop_hud.tag.<n>.x": 304;
  "coop_hud/Setting/coop_hud.tag.<n>.y": 305;
  "coop_hud/Setting/coop_hud.tag.<n>.name": 306;
  "coop_hud/Setting/coop_hud.tag.<n>.name_key": 307;
  "coop_hud/Setting/coop_hud.tag.<n>.number": 308;
  "coop_hud/Setting/coop_hud.tag.<n>.trade": 309;
  "coop_hud/Setting/coop_hud.tag.<n>.training": 310;
  "coop_hud/Setting/coop_hud.notice.shown": 311;
  "coop_hud/Setting/coop_hud.notice.text": 312;
  "coop_hud/Setting/coop_hud.notice.name": 313;
  "coop_hud/Setting/coop_hud.notice.name_key": 314;
  "coop_hud/Setting/coop_hud.notice.number": 315;
  "coop_hud/Setting/coop_hud.notice.revision": 316;
  "coop_hud/Setting/coop_hud.notice.zone_key": 317;
  "coop_hud/Setting/coop_hud.away.<n>.visible": 318;
  "coop_hud/Setting/coop_hud.away.<n>.name": 319;
  "coop_hud/Setting/coop_hud.away.<n>.name_key": 320;
  "coop_hud/Setting/coop_hud.away.<n>.number": 321;
  "coop_hud/Setting/coop_hud.away.<n>.zone_key": 322;
  "coop_hud/Setting/coop_hud.away.revision": 323;
  "coop_battle/Setting/coop_battle.shown": 324;
  "coop_battle/Setting/coop_battle.role": 325;
  "coop_battle/Setting/coop_battle.phase": 326;
  "coop_battle/Setting/coop_battle.command": 327;
  "coop_battle/Setting/coop_battle.bag": 328;
  "coop_battle/Setting/coop_battle.fighter_count": 329;
  "coop_battle/Setting/coop_battle.fighter.<n>.name_key": 330;
  "coop_battle/Setting/coop_battle.fighter.<n>.hp": 331;
  "coop_battle/Setting/coop_battle.fighter.<n>.max_hp": 332;
  "coop_battle/Setting/coop_battle.fighter.<n>.down": 333;
  "coop_battle/Setting/coop_battle.fighter.<n>.mp": 334;
  "coop_battle/Setting/coop_battle.fighter.<n>.max_mp": 335;
  "coop_battle/Setting/coop_battle.fighter.<n>.side": 336;
  "coop_battle/Setting/coop_battle.fighter.<n>.mine": 337;
  "coop_battle/Setting/coop_battle.fighter.<n>.revive_seconds": 338;
  "coop_battle/Setting/coop_battle.target": 339;
  "coop_battle/Setting/coop_battle.order_count": 340;
  "coop_battle/Setting/coop_battle.order.<n>.command": 341;
  "coop_battle/Setting/coop_battle.order.<n>.label_key": 342;
  "coop_battle/Setting/coop_battle.item_count": 343;
  "coop_battle/Setting/coop_battle.item.<n>.id": 344;
  "coop_battle/Setting/coop_battle.item.<n>.name_key": 345;
  "coop_battle/Setting/coop_battle.item.<n>.count": 346;
  "coop_battle/Setting/coop_battle.waiting": 347;
  "coop_battle/Setting/coop_battle.outcome": 348;
  "coop_battle/Setting/coop_battle.starter.name": 349;
  "coop_battle/Setting/coop_battle.starter.name_key": 350;
  "coop_battle/Setting/coop_battle.starter.number": 351;
  "coop_battle/Setting/coop_battle.revision": 352;
  "coop_battle/Command/coop_battle_order": 353;
  "coop_battle/Command/coop_battle_cheer": 354;
  "coop_battle/Command/coop_battle_item": 355;
  "coop_battle/Command/coop_battle_target": 356;
  "coop_battle/Command/coop_battle_close": 357;
  "coop_trade/Setting/coop_trade.shown": 358;
  "coop_trade/Setting/coop_trade.phase": 359;
  "coop_trade/Setting/coop_trade.other.name": 360;
  "coop_trade/Setting/coop_trade.other.name_key": 361;
  "coop_trade/Setting/coop_trade.other.number": 362;
  "coop_trade/Setting/coop_trade.bag_count": 363;
  "coop_trade/Setting/coop_trade.bag.<n>.id": 364;
  "coop_trade/Setting/coop_trade.bag.<n>.name_key": 365;
  "coop_trade/Setting/coop_trade.bag.<n>.count": 366;
  "coop_trade/Setting/coop_trade.bag.<n>.offered": 367;
  "coop_trade/Setting/coop_trade.bag.<n>.tradeable": 368;
  "coop_trade/Setting/coop_trade.bag.<n>.item_color": 369;
  "coop_trade/Setting/coop_trade.bag.<n>.icon": 370;
  "coop_trade/Setting/coop_trade.bag.<n>.icon_rect": 371;
  "coop_trade/Setting/coop_trade.own_count": 372;
  "coop_trade/Setting/coop_trade.own.<n>.id": 373;
  "coop_trade/Setting/coop_trade.own.<n>.name_key": 374;
  "coop_trade/Setting/coop_trade.own.<n>.count": 375;
  "coop_trade/Setting/coop_trade.own.<n>.item_color": 376;
  "coop_trade/Setting/coop_trade.own.<n>.icon": 377;
  "coop_trade/Setting/coop_trade.own.<n>.icon_rect": 378;
  "coop_trade/Setting/coop_trade.their_count": 379;
  "coop_trade/Setting/coop_trade.their.<n>.id": 380;
  "coop_trade/Setting/coop_trade.their.<n>.name_key": 381;
  "coop_trade/Setting/coop_trade.their.<n>.count": 382;
  "coop_trade/Setting/coop_trade.their.<n>.item_color": 383;
  "coop_trade/Setting/coop_trade.their.<n>.icon": 384;
  "coop_trade/Setting/coop_trade.their.<n>.icon_rect": 385;
  "coop_trade/Setting/coop_trade.own_confirmed": 386;
  "coop_trade/Setting/coop_trade.their_confirmed": 387;
  "coop_trade/Setting/coop_trade.can_confirm": 388;
  "coop_trade/Setting/coop_trade.revision": 389;
  "coop_trade/Command/coop_trade_answer": 390;
  "coop_trade/Command/coop_trade_add": 391;
  "coop_trade/Command/coop_trade_take": 392;
  "coop_trade/Command/coop_trade_confirm": 393;
  "coop_trade/Command/coop_trade_cancel": 394;
  "coop_duel/Setting/coop_duel.shown": 395;
  "coop_duel/Setting/coop_duel.phase": 396;
  "coop_duel/Setting/coop_duel.other.name": 397;
  "coop_duel/Setting/coop_duel.other.name_key": 398;
  "coop_duel/Setting/coop_duel.other.number": 399;
  "coop_duel/Setting/coop_duel.seconds": 400;
  "coop_duel/Setting/coop_duel.first.name": 401;
  "coop_duel/Setting/coop_duel.first.name_key": 402;
  "coop_duel/Setting/coop_duel.first.number": 403;
  "coop_duel/Setting/coop_duel.second.name": 404;
  "coop_duel/Setting/coop_duel.second.name_key": 405;
  "coop_duel/Setting/coop_duel.second.number": 406;
  "coop_duel/Setting/coop_duel.revision": 407;
  "coop_duel/Command/coop_duel_challenge": 408;
  "coop_duel/Command/coop_duel_answer": 409;
  "coop_duel/Command/coop_duel_cancel": 410;
  "money_box/Setting/money_box.money": 411;
  "money_box/Setting/money_box.bits_key": 412;
  "money_box/Setting/money_box.revision": 413;
  "bird_transport/Setting/bird.phase": 414;
  "bird_transport/Setting/bird.speaker": 415;
  "bird_transport/Setting/bird.player": 416;
  "bird_transport/Setting/bird.line_key": 417;
  "bird_transport/Setting/bird.bits_key": 418;
  "bird_transport/Setting/bird.money": 419;
  "bird_transport/Setting/bird.choice": 420;
  "bird_transport/Setting/bird.cursor": 421;
  "bird_transport/Setting/bird.total": 422;
  "bird_transport/Setting/bird.row.<n>.name": 423;
  "bird_transport/Setting/bird.row.<n>.cost": 424;
  "bird_transport/Setting/bird.row.<n>.affordable": 425;
  "bird_transport/Setting/bird.revision": 426;
  "bird_transport/Command/bird_action": 427;
  "lives_box/Setting/lives_box.outline": 428;
  "lives_box/Setting/lives_box.grow": 429;
  "lives_box/Setting/lives_box.anchor_x": 430;
  "lives_box/Setting/lives_box.anchor_y": 431;
  "lives_box/Setting/lives_box.lives": 432;
  "lives_box/Setting/lives_box.slots": 433;
  "lives_box/Setting/lives_box.lost_full": 434;
  "lives_box/Setting/lives_box.revision": 435;
  "lives_box/Setting/screen_fade": 436;
  "partner_menu/Setting/partner_menu.start_page": 437;
  "partner_menu/Setting/partner_menu.filter": 438;
  "partner_menu/Setting/partner_menu.context": 439;
  "partner_menu/Setting/partner_menu.extra_presses": 440;
  "partner_menu/Setting/partner.revision": 441;
  "partner_menu/Setting/partner.name": 442;
  "partner_menu/Setting/partner.nickname": 443;
  "partner_menu/Setting/partner.age": 444;
  "partner_menu/Setting/partner.weight": 445;
  "partner_menu/Setting/partner.lives": 446;
  "partner_menu/Setting/partner.hp": 447;
  "partner_menu/Setting/partner.max_hp": 448;
  "partner_menu/Setting/partner.mp": 449;
  "partner_menu/Setting/partner.max_mp": 450;
  "partner_menu/Setting/partner.pool.<n>.<id>": 451;
  "partner_menu/Setting/partner.stat.<n>.<id>": 452;
  "partner_menu/Setting/partner.meter.<n>.<id>": 453;
  "partner_menu/Setting/partner.condition.count": 454;
  "partner_menu/Setting/partner.condition.<n>.key": 455;
  "partner_menu/Setting/partner.tiredness.<id>": 456;
  "partner_menu/Setting/partner.care_mistakes": 457;
  "partner_menu/Setting/partner.battles": 458;
  "partner_menu/Setting/partner.lifetime_hours": 459;
  "partner_menu/Setting/partner.evolution.hours": 460;
  "partner_menu/Setting/partner.evolution.check_hours": 461;
  "partner_menu/Setting/partner.evolution.hours_left": 462;
  "partner_menu/Setting/partner.life_short": 463;
  "partner_menu/Setting/partner.awake.<id>": 464;
  "partner_menu/Setting/partner.favorite_food": 465;
  "partner_menu/Setting/partner.weather.likes": 466;
  "partner_menu/Setting/partner.weather.dislikes": 467;
  "partner_menu/Setting/partner.traits.on": 468;
  "partner_menu/Setting/partner.trait.count": 469;
  "partner_menu/Setting/partner.trait.<n>.id": 470;
  "partner_menu/Setting/partner.trait.<n>.name": 471;
  "partner_menu/Setting/partner.trait.<n>.description": 472;
  "partner_menu/Setting/partner.trait.<n>.species": 473;
  "partner_menu/Setting/partner.profile.type": 474;
  "partner_menu/Setting/partner.profile.level": 475;
  "partner_menu/Setting/partner.profile.active": 476;
  "partner_menu/Setting/partner.profile.special.<n>": 477;
  "partner_menu/Setting/partner.technique.<n>.<id>": 478;
  "partner_menu/Setting/partner.technique.choice.<n>.<id>": 479;
  "partner_menu/Setting/partner.technique.pages": 480;
  "partner_menu/Setting/partner.technique.row.<n>.special": 481;
  "partner_menu/Setting/partner.specialty.<n>.<id>": 482;
  "partner_menu/Setting/partner.technique.can_finish": 483;
  "partner_menu/Setting/partner.technique.result": 484;
  "partner_menu/Setting/partner.care_result": 485;
  "partner_menu/Setting/bag.revision": 486;
  "partner_menu/Setting/bag.money": 487;
  "partner_menu/Setting/bag.slot.count": 488;
  "partner_menu/Setting/bag.slot.<n>.<id>": 489;
  "partner_menu/Setting/bag.result": 490;
  "partner_menu/Setting/bag.result_item": 491;
  "partner_menu/Setting/bag.throw_pick": 492;
  "partner_menu/Setting/field.player_x": 493;
  "partner_menu/Setting/field.player_y": 494;
  "partner_menu/Report/partner_menu.portrait": 495;
  "partner_menu/Command/bag_use": 496;
  "partner_menu/Command/bag_drop": 497;
  "partner_menu/Command/bag_move": 498;
  "partner_menu/Command/bag_sort": 499;
  "partner_menu/Command/partner_toggle_technique": 500;
  "partner_menu/Command/partner_praise": 501;
  "partner_menu/Command/partner_scold": 502;
  "partner_menu/Option/language": 503;
  "partner_menu/Option/status_extras": 504;
  "partner_menu/Option/evolution_timer_info": 505;
  "partner_menu/Option/battle_bag_filter": 506;
  "partner_menu/Option/favorite_food": 507;
  "skin_picker/Option/ui_skin": 508;
  "skin_picker/Command/ui_skin_preview": 509;
  "skin_picker/Command/skin_picker_done": 510;
  "story/Setting/story_textbox.revision": 511;
  "story/Setting/story_textbox.open": 512;
  "story/Setting/story_textbox.kind": 513;
  "story/Setting/story_textbox.columns": 514;
  "story/Setting/story_textbox.rows": 515;
  "story/Setting/story_textbox.opening": 516;
  "story/Setting/story_textbox.origin_x": 517;
  "story/Setting/story_textbox.origin_y": 518;
  "story/Setting/story_textbox.prompt": 519;
  "story/Setting/story_textbox.cursor_row": 520;
  "story/Setting/story_textbox.cursor_columns": 521;
  "story/Setting/story_textbox.row_count": 522;
  "story/Setting/story_textbox.top": 523;
  "story/Setting/story_textbox.row.<n>.runs": 524;
  "story/Setting/story_textbox.row.<n>.run.<n>.text": 525;
  "story/Setting/story_textbox.row.<n>.run.<n>.color": 526;
  "story/Setting/story_textbox.speaker": 527;
  "story/Setting/story_textbox.speaker_kind": 528;
  "story/Setting/story_textbox.options": 529;
  "story/Setting/story_textbox.first_option": 530;
  "story/Setting/story_textbox.input": 531;
  "story/Setting/story_textbox.page": 532;
  "story/Command/story_advance": 533;
  "story/Command/story_choose": 534;
  "story/Command/story_cancel": 535;
  "story/Query/story.input": 536;
  "story/Query/story.textbox": 537;
  "story/Query/story.choice": 538;
  "story/Action/story.advance": 539;
  "story/Action/story.choose": 540;
  "story/Action/story.cancel": 541;
  "story/Event/story.changed": 542;
  "story/Event/story.text": 543;
  "story/Event/story.input": 544;
  "dialog/Setting/dialog.revision": 545;
  "dialog/Setting/dialog.text": 546;
  "dialog/Setting/dialog.file": 547;
  "dialog/Setting/dialog.question": 548;
  "dialog/Setting/dialog.start_on_yes": 549;
  "dialog/Setting/dialog.at_title": 550;
  "dialog/Command/dialog_answer": 551;
  "dialog/Query/dialog.state": 552;
  "dialog/Query/dialog.options": 553;
  "dialog/Query/dialog.is_open": 554;
  "dialog/Action/dialog.answer": 555;
  "dialog/Action/dialog.cancel": 556;
  "dialog/Event/dialog.changed": 557;
  "naming/Setting/naming_box.revision": 558;
  "naming/Setting/naming_box.title": 559;
  "naming/Setting/naming_box.length": 560;
  "naming/Setting/naming_box.name.<n>": 561;
  "naming/Setting/naming_box.rows": 562;
  "naming/Setting/naming_box.columns": 563;
  "naming/Setting/naming_box.cell.<n>.<n>": 564;
  "naming/Setting/naming_box.cursor_row": 565;
  "naming/Setting/naming_box.cursor_column": 566;
  "naming/Setting/naming_box.cursor_button": 567;
  "naming/Setting/naming_box.pages": 568;
  "naming/Setting/naming_box.page": 569;
  "naming/Setting/naming_box.page_name": 570;
  "naming/Command/naming_write": 571;
  "naming/Command/naming_erase": 572;
  "naming/Command/naming_accept": 573;
  "naming/Query/naming.is_open": 574;
  "naming/Query/naming.state": 575;
  "naming/Query/naming.cell": 576;
  "naming/Action/naming.write": 577;
  "naming/Action/naming.erase": 578;
  "naming/Action/naming.accept": 579;
  "naming/Event/naming.changed": 580;
  "clock/Query/clock.now": 581;
  "clock/Event/clock.changed": 582;
  "field/Query/field.fade": 583;
  "field/Query/field.map_title": 584;
  "field/Query/field.minimap": 585;
  "field/Query/field.player": 586;
  "field/Query/field.shop_job": 587;
  "field/Event/field.fade": 588;
  "field/Event/field.map_title": 589;
  "field/Event/field.minimap": 590;
  "field/Query/field.dangers": 591;
  "field/Event/field.shop_job": 592;
  "field/Event/field.danger": 593;
  "field/Query/field.farm_bubble": 594;
  "field/Event/field.farm": 595;
  "partner/Query/partner.status": 596;
  "partner/Query/partner.needs": 597;
  "partner/Query/partner.alerts": 598;
  "partner/Query/partner.care": 599;
  "partner/Query/partner.gauges": 600;
  "partner/Query/partner.bubble": 601;
  "partner/Query/partner.extras": 602;
  "partner/Action/partner.praise": 603;
  "partner/Action/partner.scold": 604;
  "partner/Action/partner.toggle_technique": 605;
  "partner/Event/partner.changed": 606;
  "partner/Event/partner.bubble_moved": 607;
  "bag/Query/bag.count": 608;
  "bag/Query/bag.money": 609;
  "bag/Query/bag.field": 610;
  "bag/Query/bag.slot": 611;
  "bag/Query/bag.result": 612;
  "bag/Action/bag.use": 613;
  "bag/Action/bag.drop": 614;
  "bag/Action/bag.move": 615;
  "bag/Action/bag.sort": 616;
  "bag/Event/bag.changed": 617;
  "bag/Event/bag.result": 618;
  "player/Query/player.profile": 619;
  "player/Query/player.medals": 620;
  "player/Query/player.city": 621;
  "options/Query/options.list": 622;
  "options/Query/options.get": 623;
  "options/Query/options.value_of": 624;
  "options/Action/options.set": 625;
  "options/Query/options.variant": 626;
  "options/Query/options.locked": 627;
  "options/Setting/options.variant": 628;
  "options/Setting/options.locked.<name>": 629;
  "options/Event/options.changed": 630;
  "battle/Setting/battle.revision": 631;
  "battle/Setting/battle.phase": 632;
  "battle/Setting/battle.frame_seconds": 633;
  "battle/Setting/battle.fast": 634;
  "battle/Setting/battle.menu.count": 635;
  "battle/Setting/battle.menu.<n>.command": 636;
  "battle/Setting/battle.menu.<n>.label": 637;
  "battle/Setting/battle.menu.<n>.icon": 638;
  "battle/Setting/battle.menu.<n>.available": 639;
  "battle/Setting/battle.menu.<n>.current": 640;
  "battle/Setting/battle.menu.<n>.mp_cost": 641;
  "battle/Setting/battle.menu.<n>.problem": 642;
  "battle/Setting/battle.menu.<n>.area": 643;
  "battle/Setting/battle.menu.<n>.friendly_fire": 644;
  "battle/Setting/battle.menu.<n>.icon_image": 645;
  "battle/Setting/battle.menu.motion": 646;
  "battle/Setting/battle.menu.top": 647;
  "battle/Setting/battle.menu.bottom": 648;
  "battle/Setting/battle.menu.blink": 649;
  "battle/Setting/battle.bars.hp_x": 650;
  "battle/Setting/battle.bars.mp_x": 651;
  "battle/Setting/battle.fighter.count": 652;
  "battle/Setting/battle.fighter.<n>.name": 653;
  "battle/Setting/battle.fighter.<n>.status": 654;
  "battle/Setting/battle.fighter.<n>.hp": 655;
  "battle/Setting/battle.fighter.<n>.max_hp": 656;
  "battle/Setting/battle.fighter.<n>.mp": 657;
  "battle/Setting/battle.fighter.<n>.max_mp": 658;
  "battle/Setting/battle.fighter.<n>.fainted": 659;
  "battle/Setting/battle.fighter.<n>.hp_bar": 660;
  "battle/Setting/battle.fighter.<n>.id": 661;
  "battle/Setting/battle.fighter.<n>.tag": 662;
  "battle/Setting/battle.fighter.<n>.targeted": 663;
  "battle/Setting/battle.fighter.<n>.queued": 664;
  "battle/Setting/battle.ally.count": 665;
  "battle/Setting/battle.ally.<n>.name": 666;
  "battle/Setting/battle.ally.<n>.status": 667;
  "battle/Setting/battle.ally.<n>.hp": 668;
  "battle/Setting/battle.ally.<n>.max_hp": 669;
  "battle/Setting/battle.ally.<n>.mp": 670;
  "battle/Setting/battle.ally.<n>.max_mp": 671;
  "battle/Setting/battle.ally.<n>.fainted": 672;
  "battle/Setting/battle.ally.<n>.hp_bar": 673;
  "battle/Setting/battle.ally.<n>.revive_seconds": 674;
  "battle/Setting/battle.ally.<n>.order": 675;
  "battle/Setting/battle.ally.<n>.throw_target": 676;
  "battle/Setting/battle.finisher.progress": 677;
  "battle/Setting/battle.finisher.goal": 678;
  "battle/Setting/battle.finisher.ready": 679;
  "battle/Setting/battle.finisher.charging": 680;
  "battle/Setting/battle.finisher.charge": 681;
  "battle/Setting/battle.finisher.gauge": 682;
  "battle/Setting/battle.revive_seconds": 683;
  "battle/Setting/battle.match_seconds": 684;
  "battle/Setting/battle.weather.kind": 685;
  "battle/Setting/battle.weather.up.count": 686;
  "battle/Setting/battle.weather.up.<n>.name": 687;
  "battle/Setting/battle.weather.down.count": 688;
  "battle/Setting/battle.weather.down.<n>.name": 689;
  "battle/Setting/battle.bag.available": 690;
  "battle/Setting/battle.bag.open": 691;
  "battle/Setting/battle.folder.active": 692;
  "battle/Setting/battle.folder.move": 693;
  "battle/Setting/battle.folder.phase": 694;
  "battle/Setting/battle.folder.phase_percent": 695;
  "battle/Setting/battle.folder.queue.count": 696;
  "battle/Setting/battle.folder.queue.<n>.move": 697;
  "battle/Setting/battle.folder.queue.<n>.target": 698;
  "battle/Setting/battle.folder.queue.<n>.tag": 699;
  "battle/Setting/battle.folder.active_target": 700;
  "battle/Setting/battle.folder.active_tag": 701;
  "battle/Setting/battle.folder.committed": 702;
  "battle/Setting/battle.folder.stance": 703;
  "battle/Setting/battle.folder.broken_seconds": 704;
  "battle/Setting/battle.folder.stance_delay_seconds": 705;
  "battle/Setting/battle.folder.bar": 706;
  "battle/Setting/battle.folder.bar_max": 707;
  "battle/Setting/battle.folder.broken": 708;
  "battle/Setting/battle.folder.target": 709;
  "battle/Setting/battle.folder.target_tag": 710;
  "battle/Setting/battle.folder.notice": 711;
  "battle/Setting/battle.folder.notice_move": 712;
  "battle/Setting/battle.folder.notice_reason": 713;
  "battle/Setting/battle.folder.notice_by": 714;
  "battle/Setting/battle.item_in_flight": 715;
  "battle/Setting/battle.end.outcome": 716;
  "battle/Setting/battle.end.count": 717;
  "battle/Setting/battle.end.<n>.parts": 718;
  "battle/Setting/battle.end.<n>.name": 719;
  "battle/Setting/battle.end.<n>.subject": 720;
  "battle/Setting/battle.end.<n>.amount": 721;
  "battle/Setting/battle.end.stat.<n>.value": 722;
  "battle/Setting/battle.end.stat.<n>.max": 723;
  "battle/Setting/battle.end.gain.<n>.value": 724;
  "battle/Setting/battle.end.bits": 725;
  "battle/Setting/battle.end.money": 726;
  "battle/Setting/battle.end.count_delay_frames": 727;
  "battle/Setting/battle.end.wait_frames": 728;
  "battle/Setting/battle.intro.revision": 729;
  "battle/Setting/battle.intro.step": 730;
  "battle/Setting/battle.intro.anger.<n>.shown": 731;
  "battle/Setting/battle.intro.anger.<n>.x": 732;
  "battle/Setting/battle.intro.anger.<n>.y": 733;
  "battle/Setting/battle.intro.anger.scale": 734;
  "battle/Setting/battle.intro.flee.<n>.shown": 735;
  "battle/Setting/battle.intro.flee.<n>.x": 736;
  "battle/Setting/battle.intro.flee.<n>.y": 737;
  "battle/Setting/battle.intro.flash": 738;
  "battle/Setting/battle.intro.pieces": 739;
  "battle/Setting/battle.damage.revision": 740;
  "battle/Setting/battle.damage.numbers": 741;
  "battle/Setting/battle.damage.advantages": 742;
  "battle/Option/damage_arrows": 743;
  "battle/Setting/battle.hp_bars.revision": 744;
  "battle/Setting/battle.hp_bars.always": 745;
  "battle/Setting/battle.hp_bars": 746;
  "battle/Setting/battle.markers": 747;
  "battle/Setting/battle.death_countdown": 748;
  "battle/Setting/battle.stun_signs": 749;
  "battle/Setting/battle.shout.revision": 750;
  "battle/Setting/battle.shout.shown": 751;
  "battle/Setting/battle.shout.text": 752;
  "battle/Setting/battle.shout.anchor_x": 753;
  "battle/Setting/battle.shout.anchor_y": 754;
  "battle/Setting/battle.shout.node_x": 755;
  "battle/Setting/battle.shout.node_y": 756;
  "battle/Setting/battle.shout.y": 757;
  "battle/Setting/battle.shout.hop": 758;
  "battle/Setting/battle.shout.scale": 759;
  "battle/Command/battle_command": 760;
  "battle/Command/battle_bag_open": 761;
  "battle/Command/battle_bag_close": 762;
  "battle/Command/battle_charge": 763;
  "battle/Command/battle_close": 764;
  "battle/Command/battle_end_count": 765;
  "battle/Command/battle_end_counted": 766;
  "battle/Query/battle.state": 767;
  "battle/Query/battle.fighters": 768;
  "battle/Query/battle.allies": 769;
  "battle/Query/battle.commands": 770;
  "battle/Query/battle.finisher": 771;
  "battle/Query/battle.folder": 772;
  "battle/Query/battle.strip": 773;
  "battle/Query/battle.intro": 774;
  "battle/Query/battle.numbers": 775;
  "battle/Query/battle.hp_bars": 776;
  "battle/Query/battle.markers": 777;
  "battle/Query/battle.stun_signs": 778;
  "battle/Query/battle.death_countdown": 779;
  "battle/Query/battle.shout": 780;
  "battle/Query/battle.result": 781;
  "battle/Query/battle.match": 782;
  "battle/Action/battle.command": 783;
  "battle/Action/battle.charge": 784;
  "battle/Action/battle.open_bag": 785;
  "battle/Action/battle.close_bag": 786;
  "battle/Action/battle.close": 787;
  "battle/Action/battle.end_count": 788;
  "battle/Action/battle.end_counted": 789;
  "battle/Event/battle.started": 790;
  "battle/Event/battle.ended": 791;
  "battle/Event/battle.phase": 792;
  "battle/Event/battle.changed": 793;
  "battle/Event/battle.speed": 794;
  "battle/Event/battle.strip_moved": 795;
  "battle/Event/battle.intro": 796;
  "battle/Event/battle.numbers": 797;
  "battle/Event/battle.overlays": 798;
  "battle/Event/battle.shout": 799;
  "battle/Event/battle.match": 800;
  "battle/Command/battle_throw": 801;
  "tournament_match/Setting/tournament_match.revision": 802;
  "tournament_match/Setting/tournament_match.shown": 803;
  "tournament_match/Setting/tournament_match.name": 804;
  "tournament_match/Setting/tournament_match.name_y": 805;
  "tournament_match/Setting/tournament_match.stats": 806;
  "tournament_match/Setting/tournament_match.counted": 807;
  "tournament_match/Setting/tournament_match.stat.<n>.label": 808;
  "tournament_match/Setting/tournament_match.stat.<n>.value": 809;
  "tournament_match/Setting/tournament_match.stat.<n>.width": 810;
  "tournament_match/Setting/tournament_match.time_up": 811;
  "tournament_match/Setting/tournament_match.time_up_label": 812;
  "tournament_match/Setting/tournament_match.box": 813;
  "tournament_match/Setting/tournament_match.partner": 814;
  "tournament_match/Setting/tournament_match.rival": 815;
  "tournament_match/Setting/tournament_match.damage_label": 816;
  "tournament_match/Setting/tournament_match.dealt": 817;
  "tournament_match/Setting/tournament_match.taken": 818;
  "tournament_match/Setting/tournament_match.wipe.<n>": 819;
  "versus/Setting/versus.revision": 820;
  "versus/Setting/versus.view": 821;
  "versus/Setting/versus.cursor": 822;
  "versus/Setting/versus.battles": 823;
  "versus/Setting/versus.choice": 824;
  "versus/Setting/versus.choices": 825;
  "versus/Setting/versus.arena": 826;
  "versus/Setting/versus.arena_choice": 827;
  "versus/Setting/versus.arenas": 828;
  "versus/Setting/versus.code": 829;
  "versus/Setting/versus.stage": 830;
  "versus/Setting/versus.typed": 831;
  "versus/Setting/versus.bad_entry": 832;
  "versus/Setting/versus.saves": 833;
  "versus/Setting/versus.save.<n>.player": 834;
  "versus/Setting/versus.save.<n>.nickname": 835;
  "versus/Setting/versus.save.<n>.partners": 836;
  "versus/Setting/versus.save.<n>.usable": 837;
  "versus/Setting/versus.partners": 838;
  "versus/Setting/versus.partner.<n>.name": 839;
  "versus/Setting/versus.partner.<n>.species": 840;
  "versus/Setting/versus.partner.<n>.stats": 841;
  "versus/Setting/versus.partner.<n>.picked": 842;
  "versus/Setting/versus.picks": 843;
  "versus/Setting/versus.pick.<n>.name": 844;
  "versus/Setting/versus.local": 845;
  "versus/Setting/versus.round": 846;
  "versus/Setting/versus.wins.<n>": 847;
  "versus/Setting/versus.clock": 848;
  "versus/Setting/versus.stalled": 849;
  "versus/Setting/versus.leave_asked": 850;
  "versus/Setting/versus.blink": 851;
  "versus/Setting/versus.f.<n>.hp": 852;
  "versus/Setting/versus.f.<n>.max_hp": 853;
  "versus/Setting/versus.f.<n>.mp": 854;
  "versus/Setting/versus.f.<n>.max_mp": 855;
  "versus/Setting/versus.f.<n>.segments": 856;
  "versus/Setting/versus.f.<n>.finisher_ready": 857;
  "versus/Setting/versus.f.<n>.menu": 858;
  "versus/Setting/versus.f.<n>.hover": 859;
  "versus/Setting/versus.f.<n>.menu.<n>.icon": 860;
  "versus/Setting/versus.f.<n>.menu.<n>.icon_image": 861;
  "versus/Setting/versus.f.<n>.command_name": 862;
  "versus/Setting/versus.log": 863;
  "versus/Setting/versus.log.<n>.key": 864;
  "versus/Setting/versus.log.<n>.who": 865;
  "versus/Setting/versus.log.<n>.what": 866;
  "versus/Setting/versus.log.<n>.amount": 867;
  "versus/Setting/versus.results": 868;
  "versus/Setting/versus.result.<n>.outcome": 869;
  "versus/Setting/versus.winner": 870;
  "versus/Setting/versus.error_key": 871;
  "versus/Setting/versus.error_detail": 872;
  "versus/Setting/versus.show": 873;
  "versus/Setting/versus.score.round": 874;
  "versus/Setting/versus.score.offset": 875;
  "versus/Setting/versus.score.flash": 876;
  "versus/Setting/versus.score.black": 877;
  "versus/Setting/versus.score.results": 878;
  "versus/Setting/versus.score.result.<n>": 879;
  "versus/Setting/versus.score.wins.<n>": 880;
  "versus/Setting/versus.score.losses.<n>": 881;
  "versus/Setting/versus.score.face.<n>.<n>": 882;
  "versus/Command/versus_action": 883;
  "versus/Query/versus.state": 884;
  "versus/Query/versus.setup": 885;
  "versus/Query/versus.connection": 886;
  "versus/Query/versus.entry": 887;
  "versus/Query/versus.saves": 888;
  "versus/Query/versus.lineup": 889;
  "versus/Query/versus.fighters": 890;
  "versus/Query/versus.log": 891;
  "versus/Query/versus.results": 892;
  "versus/Query/versus.score": 893;
  "versus/Query/versus.error": 894;
  "versus/Action/versus.step": 895;
  "versus/Action/versus.pick": 896;
  "versus/Event/versus.changed": 897;
  "online/Setting/online.revision": 898;
  "online/Setting/online.open": 899;
  "online/Setting/online.sample": 900;
  "online/Setting/online.sample_offered": 901;
  "online/Setting/online.list.state": 902;
  "online/Setting/online.list.error": 903;
  "online/Setting/online.rooms": 904;
  "online/Setting/online.room.<n>.id": 905;
  "online/Setting/online.room.<n>.name": 906;
  "online/Setting/online.room.<n>.name_key": 907;
  "online/Setting/online.room.<n>.mode": 908;
  "online/Setting/online.room.<n>.players": 909;
  "online/Setting/online.room.<n>.capacity": 910;
  "online/Setting/online.room.<n>.ping": 911;
  "online/Setting/online.room.<n>.joinable": 912;
  "online/Setting/online.room.<n>.code": 913;
  "online/Setting/online.room.<n>.message": 914;
  "online/Setting/online.room.<n>.host_name": 915;
  "online/Setting/online.room.<n>.state": 916;
  "online/Setting/online.field": 917;
  "online/Setting/online.filter": 918;
  "online/Setting/online.code": 919;
  "online/Setting/online.code_length": 920;
  "online/Setting/online.quick": 921;
  "online/Setting/online.notice": 922;
  "online/Setting/online.can_retry": 923;
  "online/Setting/online.profile.name": 924;
  "online/Setting/online.profile.named": 925;
  "online/Setting/online.profile.icon": 926;
  "online/Setting/online.profile.wins": 927;
  "online/Setting/online.profile.losses": 928;
  "online/Setting/online.profile.draft": 929;
  "online/Setting/online.profile.relay_only": 930;
  "online/Setting/online.icons": 931;
  "online/Setting/online.icon.<n>.id": 932;
  "online/Setting/online.modes": 933;
  "online/Setting/online.mode.<n>.id": 934;
  "online/Setting/online.mode.<n>.available": 935;
  "online/Setting/online.current.active": 936;
  "online/Setting/online.current.code": 937;
  "online/Setting/online.current.name": 938;
  "online/Setting/online.current.name_key": 939;
  "online/Setting/online.current.host": 940;
  "online/Setting/online.current.listed": 941;
  "online/Setting/online.current.phase": 942;
  "online/Setting/online.current.mode": 943;
  "online/Setting/online.current.capacity": 944;
  "online/Setting/online.current.error": 945;
  "online/Setting/online.current.can_start": 946;
  "online/Setting/online.current.can_ready": 947;
  "online/Setting/online.current.ready": 948;
  "online/Setting/online.current.members": 949;
  "online/Setting/online.current.in_progress": 950;
  "online/Setting/online.current.open_to_join": 951;
  "online/Setting/online.current.coop_difficulty": 952;
  "online/Setting/online.current.coop_roam": 953;
  "online/Setting/online.member.<n>.name": 954;
  "online/Setting/online.member.<n>.name_key": 955;
  "online/Setting/online.member.<n>.icon": 956;
  "online/Setting/online.member.<n>.host": 957;
  "online/Setting/online.member.<n>.ready": 958;
  "online/Setting/online.member.<n>.local": 959;
  "online/Setting/online.member.<n>.arriving": 960;
  "online/Command/online_open": 961;
  "online/Command/online_close": 962;
  "online/Command/online_refresh": 963;
  "online/Command/online_field": 964;
  "online/Command/online_filter": 965;
  "online/Command/online_code": 966;
  "online/Command/online_profile_name": 967;
  "online/Command/online_profile_save": 968;
  "online/Command/online_profile_icon": 969;
  "online/Command/online_profile_relay": 970;
  "online/Command/online_retry": 971;
  "online/Command/coop_host": 972;
  "online/Command/online_join": 973;
  "online/Command/coop_join": 974;
  "online/Command/online_join_code": 975;
  "online/Command/online_quick": 976;
  "online/Command/online_mode": 977;
  "online/Command/coop_ready": 978;
  "online/Command/coop_start": 979;
  "online/Command/online_open_to_join": 980;
  "online/Command/online_coop_roam": 981;
  "online/Command/online_leave": 982;
  "online/Command/online_dismiss": 983;
  "online/Command/online_sample": 984;
  "online/Query/online.state": 985;
  "online/Query/online.profile": 986;
  "online/Query/online.icons": 987;
  "online/Query/online.list": 988;
  "online/Query/online.modes": 989;
  "online/Query/online.room": 990;
  "online/Query/online.error_key": 991;
  "online/Query/online.notice_key": 992;
  "online/Action/online.open": 993;
  "online/Action/online.close": 994;
  "online/Action/online.refresh": 995;
  "online/Action/online.edit": 996;
  "online/Action/online.set_filter": 997;
  "online/Action/online.set_code": 998;
  "online/Action/online.host": 999;
  "online/Action/online.join": 1000;
  "online/Action/online.join_by_code": 1001;
  "online/Action/online.quick_match": 1002;
  "online/Action/online.set_mode": 1003;
  "online/Action/online.set_ready": 1004;
  "online/Action/online.start": 1005;
  "online/Action/online.set_open_to_join": 1006;
  "online/Action/online.set_coop_roam": 1007;
  "online/Action/online.leave": 1008;
  "online/Action/online.set_name_draft": 1009;
  "online/Action/online.save_name": 1010;
  "online/Action/online.set_icon": 1011;
  "online/Action/online.set_relay_only": 1012;
  "online/Action/online.retry": 1013;
  "online/Action/online.dismiss": 1014;
  "online/Action/online.set_sample": 1015;
  "online/Event/online.changed": 1016;
  "online/Command/coop_open": 1017;
  "online/Command/coop_connect": 1018;
  "online/Command/coop_close": 1019;
  "carer/Setting/poop_care.revision": 1020;
  "carer/Setting/poop_care.on": 1021;
  "carer/Setting/poop_care.kit": 1022;
  "carer/Setting/poop_care.prompt": 1023;
  "carer/Setting/poop_care.prompt_x": 1024;
  "carer/Setting/poop_care.prompt_y": 1025;
  "carer/Setting/poop_care.bag": 1026;
  "carer/Setting/poop_care.capacity": 1027;
  "carer/Setting/poop_care.score": 1028;
  "carer/Setting/poop_care.level": 1029;
  "carer/Setting/poop_care.level_index": 1030;
  "carer/Setting/poop_care.level_from": 1031;
  "carer/Setting/poop_care.level_next": 1032;
  "carer/Setting/poop_care.progress": 1033;
  "carer/Setting/poop_care.title": 1034;
  "carer/Setting/poop_care.popup": 1035;
  "carer/Setting/poop_care.popup_revision": 1036;
  "carer/Setting/poop_care.achievement.count": 1037;
  "carer/Setting/poop_care.achievement.<n>.id": 1038;
  "carer/Setting/poop_care.achievement.<n>.held": 1039;
  "carer/Setting/poop_care.achievement.<n>.partner": 1040;
  "carer/Setting/poop_care.achievement.<n>.progress": 1041;
  "carer/Setting/poop_care.achievement.<n>.goal": 1042;
  "carer/Setting/poop_care.legacy.count": 1043;
  "carer/Setting/poop_care.legacy.<n>.species": 1044;
  "carer/Setting/poop_care.legacy.<n>.life": 1045;
  "carer/Setting/poop_care.legacy.<n>.id": 1046;
  "carer/Setting/poop_care.toast.shown": 1047;
  "carer/Setting/poop_care.toast.key": 1048;
  "carer/Setting/poop_care.toast.name": 1049;
  "carer/Setting/poop_care.toast.thing": 1050;
  "carer/Setting/poop_care.toast.number": 1051;
  "carer/Setting/poop_care.toast.revision": 1052;
  "carer/Query/carer.state": 1053;
  "carer/Query/carer.notice": 1054;
  "carer/Query/carer.achievements": 1055;
  "carer/Query/carer.legacy": 1056;
  "carer/Event/carer.changed": 1057;
  "carer/Event/carer.notice": 1058;
  "weather/Query/weather.battle": 1059;
  "main_menu/Command/title_landing": 1060;
  "main_menu/Command/play": 1061;
  "main_menu/Command/continue": 1062;
  "main_menu/Command/new_game_plus": 1063;
  "main_menu/Command/erase": 1064;
  "main_menu/Command/versus": 1065;
  "main_menu/Command/title_options": 1066;
  "main_menu/Command/title_skin_picker": 1067;
  "save_slots/Command/choose_slot": 1068;
  "save_slots/Command/play_without_saving": 1069;
  "save_slots/Command/slots_back": 1070;
  "new_game_mode/Command/new_game_mode": 1071;
  "new_game_mode/Command/new_game_mode_back": 1072;
  "new_game_rules/Command/new_game_rules": 1073;
  "new_game_rules/Command/new_game_rules_back": 1074;
  "new_game_randomizer/Command/new_game_randomizer": 1075;
  "sleep_menu/Command/sleep_only": 1076;
  "sleep_menu/Command/sleep_and_save": 1077;
  "sleep_menu/Command/sleep_wake": 1078;
  "save_machine/Command/save_machine_choose": 1079;
  "save_machine/Command/save_machine_cancel": 1080;
  "egg_box/Command/egg_box_move": 1081;
  "egg_box/Command/egg_box_choose": 1082;
  "egg_box/Command/egg_box_closed": 1083;
  "collections/Argument/page": 1084;
  "collections/Setting/collections.medals.count": 1085;
  "collections/Setting/collections.medals.held": 1086;
  "collections/Setting/collections.cups.count": 1087;
  "collections/Setting/collections.cups.filter": 1088;
  "collections/Report/collections.medal": 1089;
  "collections/Report/collections.cup_filter": 1090;
  "collections/Argument/counter": 1091;
  "collections/Setting/collections.notice": 1092;
  "collections/Setting/collections.notice_count": 1093;
  "collections/Command/collections_enter_cup": 1094;
  "destination_choice/Command/choose_destination": 1095;
  "destination_choice/Command/stay_here": 1096;
  "fishing_bait/Command/choose_bait": 1097;
  "fishing_bait/Command/no_bait": 1098;
  "world_map/Command/world_map_go_to": 1099;
  "world_map/Command/world_map_action": 1100;
  "shop_menu/Command/shop_next": 1101;
  "shop_menu/Command/shop_choice": 1102;
  "shop_menu/Command/shop_cursor": 1103;
  "shop_menu/Command/shop_pick": 1104;
  "shop_menu/Command/shop_amount": 1105;
  "shop_menu/Command/shop_amount_max": 1106;
  "shop_menu/Command/shop_confirm": 1107;
  "shop_menu/Command/shop_back": 1108;
  "shop_haggle/Command/shop_haggle_offer": 1109;
  "shop_haggle/Command/shop_haggle_talk": 1110;
  "shop_haggle/Command/shop_haggle_dismiss": 1111;
  "shop_job_rules/Command/shop_job_rules_close": 1112;
  "care_menu/Option/care_menu": 1113;
  "card_shop/Command/card_shop_action": 1114;
  "merit_shop/Command/merit_shop_action": 1115;
  "item_keeper/Command/item_keeper_action": 1116;
  "jukebox/Command/jukebox_action": 1117;
  "trade_menu/Command/trade_action": 1118;
  "discard_menu/Command/discard_action": 1119;
  "tournament_schedule/Command/tournament_schedule_action": 1120;
  "ds_settings/Command/ds_select": 1121;
  "touch_layout_editor/Command/touch_layout_edit": 1122;
  "touch_layout_editor/Command/touch_layout_resize": 1123;
  "touch_layout_editor/Command/touch_layout_split": 1124;
  "touch_layout_editor/Command/touch_layout_reset": 1125;
  "touch_layout_editor/Command/touch_layout_done": 1126;
  "tamer_look/Setting/tamer_look.part.<slot>": 1127;
  "tamer_look/Setting/tamer_look.choices.<slot>": 1128;
  "tamer_look/Command/tamer_look_open": 1129;
  "tamer_look/Command/tamer_look_next": 1130;
  "tamer_look/Command/tamer_look_previous": 1131;
  "tamer_look/Command/tamer_look_done": 1132;
  "dev_menu/Command/open_dev_menu": 1133;
  "dev_menu/Command/dev_menu_run": 1134;
  "dev_menu/Command/dev_menu_close": 1135;
  "dev_menu/Option/dev_tools": 1136;
  "dev_menu/Option/free_exploration": 1137;
  "pause_menu/Setting/player.tool.count": 1138;
  "pause_menu/Setting/player.tool.<n>.<id>": 1139;
  "field/Query/field.panels_shown": 1140;
  "player/Query/player.tools": 1141;
  "carer/Setting/poop_care.hint": 1142;
  "carer/Setting/poop_care.hint_x": 1143;
  "carer/Setting/poop_care.hint_y": 1144;
  "carer/Setting/poop_care.hint_angle": 1145;
  "carer/Setting/poop_care.achievement.<n>.reward.count": 1146;
  "carer/Setting/poop_care.achievement.<n>.reward.<i>.name": 1147;
  "carer/Setting/poop_care.achievement.<n>.reward.<i>.count": 1148;
  "carer/Setting/poop_care.achievement.<n>.reward.gifts": 1149;
  "carer/Setting/poop_care.achievement.<n>.reward.bits": 1150;
  "carer/Setting/poop_care.achievement.<n>.reward.happiness": 1151;
  "carer/Setting/poop_care.streak": 1152;
  "carer/Setting/poop_care.streak_next": 1153;
  "carer/Setting/poop_care.next_reward.level": 1154;
  "carer/Setting/poop_care.next_reward.count": 1155;
  "carer/Setting/poop_care.next_reward.<n>.name": 1156;
  "carer/Setting/poop_care.next_reward.<n>.count": 1157;
  "carer/Setting/poop_care.next_reward.gifts": 1158;
  "carer/Setting/poop_care.next_reward.bits": 1159;
  "carer/Setting/poop_care.next_reward.happiness": 1160;
  "carer/Setting/poop_care.next_reward.bag_size": 1161;
  "carer/Setting/poop_care.next_reward.title": 1162;
  "carer/Query/carer.next_reward": 1163;
  "shop_menu/Setting/shop.revision": 1164;
  "shop_menu/Setting/shop.phase": 1165;
  "shop_menu/Setting/shop.mode": 1166;
  "shop_menu/Setting/shop.line_key": 1167;
  "shop_menu/Setting/shop.choice_count": 1168;
  "shop_menu/Setting/shop.bits_key": 1169;
  "shop_menu/Setting/shop.money": 1170;
  "shop_menu/Setting/shop.bits_shown": 1171;
  "shop_menu/Setting/shop.saved": 1172;
  "shop_menu/Setting/shop.described": 1173;
  "shop_menu/Setting/shop.rows": 1174;
  "shop_menu/Setting/shop.row.<n>.name": 1175;
  "shop_menu/Setting/shop.row.<n>.price": 1176;
  "shop_menu/Setting/shop.row.<n>.count": 1177;
  "shop_menu/Setting/shop.row.<n>.owned": 1178;
  "shop_menu/Setting/shop.row.<n>.enabled": 1179;
  "shop_menu/Setting/shop.row.<n>.favorite": 1180;
  "shop_menu/Setting/shop.row.<n>.description": 1181;
  "shop_menu/Setting/shop.row.<n>.description_species": 1182;
  "shop_menu/Setting/shop.amount.name": 1183;
  "shop_menu/Setting/shop.amount.price": 1184;
  "shop_menu/Setting/shop.amount.value": 1185;
  "shop_menu/Setting/shop.amount.max": 1186;
  "shop_menu/Setting/shop.amount.step": 1187;
  "shop_menu/Setting/shop.amount.total": 1188;
  "shop_menu/Setting/shop.amount.owned": 1189;
  "shop_menu/Setting/shop.amount.money_after": 1190;
  "shop_haggle/Setting/shop_haggle.revision": 1191;
  "shop_haggle/Setting/shop_haggle.shown": 1192;
  "shop_haggle/Setting/shop_haggle.tally": 1193;
  "shop_haggle/Setting/shop_haggle.goal": 1194;
  "shop_haggle/Setting/shop_haggle.better_pay": 1195;
  "shop_haggle/Setting/shop_haggle.joins": 1196;
  "shop_haggle/Setting/shop_haggle.bonus": 1197;
  "shop_haggle/Setting/shop_haggle.customer": 1198;
  "shop_haggle/Setting/shop_haggle.customers": 1199;
  "shop_haggle/Setting/shop_haggle.species": 1200;
  "shop_haggle/Setting/shop_haggle.species_icon": 1201;
  "shop_haggle/Setting/shop_haggle.species_icon_rect": 1202;
  "shop_haggle/Setting/shop_haggle.character": 1203;
  "shop_haggle/Setting/shop_haggle.character_name": 1204;
  "shop_haggle/Setting/shop_haggle.mood": 1205;
  "shop_haggle/Setting/shop_haggle.mood_name": 1206;
  "shop_haggle/Setting/shop_haggle.patience": 1207;
  "shop_haggle/Setting/shop_haggle.patience_max": 1208;
  "shop_haggle/Setting/shop_haggle.talked": 1209;
  "shop_haggle/Setting/shop_haggle.can_talk": 1210;
  "shop_haggle/Setting/shop_haggle.item": 1211;
  "shop_haggle/Setting/shop_haggle.item_icon": 1212;
  "shop_haggle/Setting/shop_haggle.item_icon_rect": 1213;
  "shop_haggle/Setting/shop_haggle.regular_level": 1214;
  "shop_haggle/Setting/shop_haggle.regular_price": 1215;
  "shop_haggle/Setting/shop_haggle.face": 1216;
  "shop_haggle/Setting/shop_haggle.reaction": 1217;
  "shop_haggle/Setting/shop_haggle.rows": 1218;
  "shop_haggle/Setting/shop_haggle.row.<n>.price": 1219;
  "shop_haggle/Setting/shop_haggle.row.<n>.profit": 1220;
  "shop_haggle/Setting/shop_haggle.row.<n>.chance": 1221;
  "shop_haggle/Setting/shop_haggle.row.<n>.reaction": 1222;
  "shop_haggle/Setting/shop_haggle.row.<n>.face": 1223;
  "shop_haggle/Setting/shop_haggle.row.<n>.offered": 1224;
  "shop_haggle/Setting/shop_haggle.offers": 1225;
  "shop_haggle/Setting/shop_haggle.offer.<n>.price": 1226;
  "shop_haggle/Setting/shop_haggle.offer.<n>.reaction": 1227;
  "shop_haggle/Setting/shop_haggle.offer.<n>.face": 1228;
  "shop_job_rules/Setting/shop_job_rules.revision": 1229;
  "shop_job_rules/Setting/shop_job_rules.improved": 1230;
  "shop_job_rules/Setting/shop_job_rules.customers": 1231;
  "shop_job_rules/Setting/shop_job_rules.talk_needs": 1232;
  "shop_job_rules/Setting/shop_job_rules.better_pay": 1233;
  "shop_job_rules/Setting/shop_job_rules.joins": 1234;
  "shop_job_rules/Setting/shop_job_rules.bonus": 1235;
  "shop_job_rules/Setting/shop_job_rules.bonus_item": 1236;
  "shop_job_rules/Setting/shop_job_rules.bonus_icon": 1237;
  "shop_job_rules/Setting/shop_job_rules.bonus_icon_rect": 1238;
  "card_shop/Setting/card_shop.revision": 1239;
  "card_shop/Setting/card_shop.phase": 1240;
  "card_shop/Setting/card_shop.mode": 1241;
  "card_shop/Setting/card_shop.speaker": 1242;
  "card_shop/Setting/card_shop.line_key": 1243;
  "card_shop/Setting/card_shop.confirm_key": 1244;
  "card_shop/Setting/card_shop.choice": 1245;
  "card_shop/Setting/card_shop.total": 1246;
  "card_shop/Setting/card_shop.top": 1247;
  "card_shop/Setting/card_shop.cursor": 1248;
  "card_shop/Setting/card_shop.row.<n>.name": 1249;
  "card_shop/Setting/card_shop.row.<n>.price": 1250;
  "card_shop/Setting/card_shop.row.<n>.count": 1251;
  "card_shop/Setting/card_shop.row.<n>.rarity": 1252;
  "card_shop/Setting/card_shop.row.<n>.ink": 1253;
  "card_shop/Setting/card_shop.amount.name": 1254;
  "card_shop/Setting/card_shop.amount.rarity": 1255;
  "card_shop/Setting/card_shop.amount.price": 1256;
  "card_shop/Setting/card_shop.amount.value": 1257;
  "card_shop/Setting/card_shop.amount.total": 1258;
  "card_shop/Setting/card_shop.packs.value": 1259;
  "card_shop/Setting/card_shop.packs.most": 1260;
  "card_shop/Setting/card_shop.packs.price": 1261;
  "card_shop/Setting/card_shop.packs.total": 1262;
  "card_shop/Setting/card_shop.packs.opened": 1263;
  "card_shop/Setting/card_shop.packs.cards": 1264;
  "card_shop/Setting/card_shop.packs.new": 1265;
  "merit_shop/Setting/merit_shop.revision": 1266;
  "merit_shop/Setting/merit_shop.phase": 1267;
  "merit_shop/Setting/merit_shop.list": 1268;
  "merit_shop/Setting/merit_shop.speaker": 1269;
  "merit_shop/Setting/merit_shop.player": 1270;
  "merit_shop/Setting/merit_shop.line_key": 1271;
  "merit_shop/Setting/merit_shop.shopvar": 1272;
  "merit_shop/Setting/merit_shop.choice": 1273;
  "merit_shop/Setting/merit_shop.points_shown": 1274;
  "merit_shop/Setting/merit_shop.points_key": 1275;
  "merit_shop/Setting/merit_shop.points": 1276;
  "merit_shop/Setting/merit_shop.total": 1277;
  "merit_shop/Setting/merit_shop.held": 1278;
  "merit_shop/Setting/merit_shop.top": 1279;
  "merit_shop/Setting/merit_shop.cursor": 1280;
  "merit_shop/Setting/merit_shop.row.<n>.name": 1281;
  "merit_shop/Setting/merit_shop.row.<n>.value": 1282;
  "merit_shop/Setting/merit_shop.row.<n>.rarity": 1283;
  "merit_shop/Setting/merit_shop.row.<n>.stuck": 1284;
  "merit_shop/Setting/merit_shop.row.<n>.icon": 1285;
  "merit_shop/Setting/merit_shop.row.<n>.icon_rect": 1286;
  "merit_shop/Setting/merit_shop.amount.name": 1287;
  "merit_shop/Setting/merit_shop.amount.value": 1288;
  "merit_shop/Setting/merit_shop.amount.most": 1289;
  "online/Setting/coop.view": 1290;
  "online/Setting/coop.code": 1291;
  "online/Setting/coop.typed": 1292;
  "online/Setting/coop.error": 1293;
  "online/Setting/coop.role": 1294;
  "online/Setting/coop.connected": 1295;
  "online/Setting/coop.local_ready": 1296;
  "online/Setting/coop.remote_ready": 1297;
  "online/Setting/coop.can_start": 1298;
  "online/Setting/coop.in_progress": 1299;
  "online/Setting/coop.open_to_join": 1300;
  "trade_menu/Setting/trade.revision": 1301;
  "trade_menu/Setting/trade.phase": 1302;
  "trade_menu/Setting/trade.speaker": 1303;
  "trade_menu/Setting/trade.player": 1304;
  "trade_menu/Setting/trade.line_key": 1305;
  "trade_menu/Setting/trade.offered_key": 1306;
  "trade_menu/Setting/trade.label_key": 1307;
  "trade_menu/Setting/trade.choice": 1308;
  "trade_menu/Setting/trade.total": 1309;
  "trade_menu/Setting/trade.cursor": 1310;
  "trade_menu/Setting/trade.row.<n>.give": 1311;
  "trade_menu/Setting/trade.row.<n>.get": 1312;
  "trade_menu/Setting/trade.row.<n>.owned": 1313;
  "trade_menu/Setting/trade.row.<n>.traded": 1314;
  "trade_menu/Setting/trade.amount.value": 1315;
  "trade_menu/Setting/trade.amount.most": 1316;
  "main_menu/Setting/save.revision": 1317;
  "main_menu/Setting/save.can_continue": 1318;
  "main_menu/Setting/save.cleared": 1319;
  "main_menu/Setting/title.boot": 1320;
  "main_menu/Setting/title.skin_first": 1321;
  "main_menu/Setting/title.after_skin_picker": 1322;
  "main_menu/Setting/title.language_first": 1323;
  "main_menu/Setting/title.after_ending": 1324;
  "main_menu/Setting/title.resume_coop": 1325;
  "save_slots/Setting/save.last_result": 1326;
  "save_slots/Setting/save.slots.revision": 1327;
  "save_slots/Setting/save.slots.mode": 1328;
  "save_slots/Setting/save.slots": 1329;
  "save_slots/Setting/save.slots.manual": 1330;
  "save_slots/Setting/save.slots.autosave": 1331;
  "save_slots/Setting/save.slots.newest": 1332;
  "save_slots/Setting/save.slot.<n>.kind": 1333;
  "save_slots/Setting/save.slot.<n>.number": 1334;
  "save_slots/Setting/save.slot.<n>.state": 1335;
  "save_slots/Setting/save.slot.<n>.pack": 1336;
  "save_slots/Setting/save.slot.<n>.nickname": 1337;
  "save_slots/Setting/save.slot.<n>.species": 1338;
  "save_slots/Setting/save.slot.<n>.species_key": 1339;
  "save_slots/Setting/save.slot.<n>.map": 1340;
  "save_slots/Setting/save.slot.<n>.map_key": 1341;
  "save_slots/Setting/save.slot.<n>.mode": 1342;
  "save_slots/Setting/save.slot.<n>.mode_key": 1343;
  "save_slots/Setting/save.slot.<n>.randomizer": 1344;
  "save_slots/Setting/save.slot.<n>.play_seconds": 1345;
  "save_slots/Setting/save.slot.<n>.updated": 1346;
  "new_game_mode/Setting/new_game_mode.revision": 1347;
  "new_game_mode/Setting/new_game_mode.count": 1348;
  "new_game_mode/Setting/new_game_mode.<n>.id": 1349;
  "new_game_mode/Setting/new_game_mode.<n>.name": 1350;
  "new_game_mode/Setting/new_game_mode.<n>.description": 1351;
  "new_game_rules/Setting/new_game_rules.revision": 1352;
  "new_game_rules/Setting/new_game_rules.mega": 1353;
  "new_game_rules/Setting/new_game_rules.all": 1354;
  "new_game_randomizer/Setting/new_game_randomizer.revision": 1355;
  "new_game_randomizer/Setting/new_game_randomizer.active": 1356;
  "new_game_randomizer/Setting/new_game_randomizer.evolutions": 1357;
  "new_game_randomizer/Setting/new_game_randomizer.learn": 1358;
  "new_game_randomizer/Setting/new_game_randomizer.starter": 1359;
  "new_game_randomizer/Setting/new_game_randomizer.enemies": 1360;
  "new_game_randomizer/Setting/new_game_randomizer.items": 1361;
  "new_game_randomizer/Setting/new_game_randomizer.drops": 1362;
  "new_game_randomizer/Setting/new_game_randomizer.seed": 1363;
  "new_game_randomizer/Setting/new_game_randomizer.code": 1364;
  "new_game_randomizer/Setting/new_game_randomizer.editing": 1365;
  "new_game_randomizer/Setting/new_game_randomizer.draft": 1366;
  "new_game_randomizer/Setting/new_game_randomizer.invalid": 1367;
  "sleep_menu/Setting/sleep_menu.waiting": 1368;
  "sleep_menu/Setting/sleep_menu.wait_seconds": 1369;
  "save_machine/Setting/save_machine.revision": 1370;
  "save_machine/Setting/save_machine.view": 1371;
  "save_machine/Setting/save_machine.chosen_slot": 1372;
  "save_machine/Setting/save_machine.slots": 1373;
  "save_machine/Setting/save_machine.name": 1374;
  "save_machine/Setting/save_machine.species": 1375;
  "save_machine/Setting/save_machine.hp": 1376;
  "save_machine/Setting/save_machine.mp": 1377;
  "save_machine/Setting/save_machine.offense": 1378;
  "save_machine/Setting/save_machine.defense": 1379;
  "save_machine/Setting/save_machine.technique.<n>.name": 1380;
  "save_machine/Setting/save_machine.devolve_species": 1381;
  "save_machine/Setting/save_machine.slot.<n>.taken": 1382;
  "save_machine/Setting/save_machine.slot.<n>.name": 1383;
  "save_machine/Setting/save_machine.slot.<n>.species": 1384;
  "save_machine/Setting/save_machine.dialog_text": 1385;
  "save_machine/Setting/save_machine.dialog_file": 1386;
  "save_machine/Setting/save_machine.dialog_question": 1387;
  "save_machine/Setting/save_machine.dialog_start_on_yes": 1388;
  "player/Setting/player.card.<n>.icon": 1389;
  "collections/Setting/collections.medal.<n>.name": 1390;
  "collections/Setting/collections.medal.<n>.line.<n>": 1391;
  "collections/Setting/collections.medal.<n>.picture": 1392;
  "collections/Setting/collections.medal.<n>.added": 1393;
  "collections/Setting/collections.medal.<n>.index": 1394;
  "collections/Setting/collections.medal.<n>.hidden": 1395;
  "collections/Setting/collections.medal.<n>.hint": 1396;
  "collections/Setting/collections.medal.<n>.progress": 1397;
  "collections/Setting/collections.medal.<n>.tiers": 1398;
  "collections/Setting/collections.medal.<n>.tint": 1399;
  "collections/Setting/collections.cup.<n>.id": 1400;
  "collections/Setting/collections.cup.<n>.name": 1401;
  "collections/Setting/collections.cup.<n>.grade": 1402;
  "collections/Setting/collections.cup.<n>.banner": 1403;
  "collections/Setting/collections.cup.<n>.added": 1404;
  "collections/Setting/collections.cup.<n>.won": 1405;
  "collections/Setting/collections.cup.<n>.today": 1406;
  "collections/Setting/collections.cup.<n>.tomorrow": 1407;
  "collections/Setting/collections.cup.<n>.admits": 1408;
  "collections/Setting/collections.cup.<n>.entry": 1409;
  "collections/Setting/collections.cup.<n>.stages": 1410;
  "collections/Setting/collections.cup.<n>.attributes": 1411;
  "collections/Setting/collections.cup.<n>.specialties": 1412;
  "collections/Setting/collections.cup.<n>.species": 1413;
  "collections/Setting/collections.cup.<n>.curling": 1414;
  "collections/Setting/collections.cup.<n>.mode": 1415;
  "collections/Setting/collections.cup.<n>.teams": 1416;
  "item_keeper/Setting/item_keeper.revision": 1417;
  "item_keeper/Setting/item_keeper.phase": 1418;
  "item_keeper/Setting/item_keeper.speaker": 1419;
  "item_keeper/Setting/item_keeper.line_key": 1420;
  "item_keeper/Setting/item_keeper.choices_key": 1421;
  "item_keeper/Setting/item_keeper.choice": 1422;
  "item_keeper/Setting/item_keeper.side": 1423;
  "item_keeper/Setting/item_keeper.description_key": 1424;
  "item_keeper/Setting/item_keeper.description_species_key": 1425;
  "item_keeper/Setting/item_keeper.kept.total": 1426;
  "item_keeper/Setting/item_keeper.kept.top": 1427;
  "item_keeper/Setting/item_keeper.kept.cursor": 1428;
  "item_keeper/Setting/item_keeper.kept.<n>.name": 1429;
  "item_keeper/Setting/item_keeper.kept.<n>.count": 1430;
  "item_keeper/Setting/item_keeper.kept.<n>.movable": 1431;
  "item_keeper/Setting/item_keeper.kept.<n>.icon": 1432;
  "item_keeper/Setting/item_keeper.kept.<n>.icon_rect": 1433;
  "item_keeper/Setting/item_keeper.bag.total": 1434;
  "item_keeper/Setting/item_keeper.bag.top": 1435;
  "item_keeper/Setting/item_keeper.bag.cursor": 1436;
  "item_keeper/Setting/item_keeper.bag.<n>.name": 1437;
  "item_keeper/Setting/item_keeper.bag.<n>.count": 1438;
  "item_keeper/Setting/item_keeper.bag.<n>.movable": 1439;
  "item_keeper/Setting/item_keeper.bag.<n>.icon": 1440;
  "item_keeper/Setting/item_keeper.bag.<n>.icon_rect": 1441;
  "jukebox/Setting/jukebox.revision": 1442;
  "jukebox/Setting/jukebox.phase": 1443;
  "jukebox/Setting/jukebox.speaker": 1444;
  "jukebox/Setting/jukebox.line_key": 1445;
  "jukebox/Setting/jukebox.chosen_key": 1446;
  "jukebox/Setting/jukebox.total": 1447;
  "jukebox/Setting/jukebox.top": 1448;
  "jukebox/Setting/jukebox.cursor": 1449;
  "jukebox/Setting/jukebox.row.<n>.number": 1450;
  "jukebox/Setting/jukebox.row.<n>.name": 1451;
  "jukebox/Setting/jukebox.row.<n>.playing": 1452;
  "discard_menu/Setting/discard.revision": 1453;
  "discard_menu/Setting/discard.phase": 1454;
  "discard_menu/Setting/discard.total": 1455;
  "discard_menu/Setting/discard.top": 1456;
  "discard_menu/Setting/discard.cursor": 1457;
  "discard_menu/Setting/discard.choice": 1458;
  "discard_menu/Setting/discard.confirm_key": 1459;
  "discard_menu/Setting/discard.cancellable": 1460;
  "discard_menu/Setting/discard.description_key": 1461;
  "discard_menu/Setting/discard.description_species_key": 1462;
  "discard_menu/Setting/discard.row.<n>.name": 1463;
  "discard_menu/Setting/discard.row.<n>.count": 1464;
  "discard_menu/Setting/discard.row.<n>.choosable": 1465;
  "discard_menu/Setting/discard.row.<n>.icon": 1466;
  "discard_menu/Setting/discard.row.<n>.icon_rect": 1467;
  "destination_choice/Setting/exploration_places": 1468;
  "destination_choice/Setting/exploration_story": 1469;
  "destination_choice/Setting/exploration_place_name.<n>": 1470;
  "destination_choice/Setting/exploration_place_map.<n>": 1471;
  "world_map/Setting/world_map.revision": 1472;
  "world_map/Setting/world_map.opened": 1473;
  "world_map/Setting/world_map.image": 1474;
  "world_map/Setting/world_map.aspect": 1475;
  "world_map/Setting/world_map.here_key": 1476;
  "world_map/Setting/world_map.area_key": 1477;
  "world_map/Setting/world_map.marker": 1478;
  "world_map/Setting/world_map.marker_x": 1479;
  "world_map/Setting/world_map.marker_y": 1480;
  "world_map/Setting/world_map.regions": 1481;
  "world_map/Setting/world_map.region.<n>.name": 1482;
  "world_map/Setting/world_map.region.<n>.x": 1483;
  "world_map/Setting/world_map.region.<n>.y": 1484;
  "world_map/Setting/world_map.region.<n>.known": 1485;
  "world_map/Setting/world_map.region.<n>.here": 1486;
  "world_map/Setting/world_map.region.<n>.exit": 1487;
  "world_map/Setting/world_map.exits": 1488;
  "world_map/Setting/world_map.exit.<n>.name": 1489;
  "world_map/Setting/world_map.exit.<n>.area": 1490;
  "world_map/Setting/world_map.players": 1491;
  "world_map/Setting/world_map.player.<n>.id": 1492;
  "world_map/Setting/world_map.player.<n>.name": 1493;
  "world_map/Setting/world_map.player.<n>.name_key": 1494;
  "world_map/Setting/world_map.player.<n>.number": 1495;
  "world_map/Setting/world_map.player.<n>.x": 1496;
  "world_map/Setting/world_map.player.<n>.y": 1497;
  "world_map/Setting/world_map.player.<n>.fighting": 1498;
  "world_map/Setting/world_map.player.<n>.go": 1499;
  "dev_menu/Setting/dev_menu.game": 1500;
  "dev_menu/Setting/dev_menu.<id>.count": 1501;
  "dev_menu/Setting/dev_menu.<id>.<n>.id": 1502;
  "dev_menu/Setting/dev_menu.<id>.<n>.name": 1503;
  "dev_menu/Setting/dev_menu.<id>.<n>.form": 1504;
  "dev_menu/Setting/dev_menu.<id>.<n>.number": 1505;
  "dev_menu/Setting/dev_assets_banner": 1506;
  "gym_stats/Setting/gym.revision": 1507;
  "gym_stats/Setting/gym.box.state": 1508;
  "gym_stats/Setting/gym.box.x": 1509;
  "gym_stats/Setting/gym.box.y": 1510;
  "gym_stats/Setting/gym.box.w": 1511;
  "gym_stats/Setting/gym.box.h": 1512;
  "gym_stats/Setting/gym.stat.<n>.label": 1513;
  "gym_stats/Setting/gym.stat.<n>.value": 1514;
  "gym_stats/Setting/gym.stat.<n>.gain": 1515;
  "gym_stats/Setting/gym.stat.<n>.changed": 1516;
  "gym_stats/Setting/gym.stat.<n>.max": 1517;
  "gym_stats/Setting/gym.notice.count": 1518;
  "gym_stats/Setting/gym.notice.move": 1519;
  "gym_stats/Setting/gym.notice.<n>.text": 1520;
  "gym_stats/Setting/gym.notice.<n>.row": 1521;
  "gym_stats/Setting/gym.notice.<n>.order": 1522;
  "gym_stats/Setting/gym.session.revision": 1523;
  "gym_stats/Setting/gym.session.count": 1524;
  "gym_stats/Setting/gym.session.course": 1525;
  "gym_stats/Setting/gym.session.frames": 1526;
  "gym_stats/Setting/gym.session.max_offset": 1527;
  "gym_stats/Setting/gym.session.path": 1528;
  "gym_stats/Setting/gym.session.gain.<id>": 1529;
  "gym_slots/Setting/gym.slots.revision": 1530;
  "gym_slots/Setting/gym.slots.box.state": 1531;
  "gym_slots/Setting/gym.slots.box.x": 1532;
  "gym_slots/Setting/gym.slots.box.y": 1533;
  "gym_slots/Setting/gym.slots.box.w": 1534;
  "gym_slots/Setting/gym.slots.box.h": 1535;
  "gym_slots/Setting/gym.slots.<n>.row0": 1536;
  "gym_slots/Setting/gym.slots.<n>.row1": 1537;
  "gym_slots/Setting/gym.slots.<n>.row2": 1538;
  "gym_slots/Setting/gym.slots.<n>.row3": 1539;
  "gym_slots/Setting/gym.slots.<n>.offset": 1540;
  "gym_slots/Setting/gym.slots.payout": 1541;
  "tournament_schedule/Setting/tournament_schedule.revision": 1542;
  "tournament_schedule/Setting/tournament_schedule.phase": 1543;
  "tournament_schedule/Setting/tournament_schedule.title": 1544;
  "tournament_schedule/Setting/tournament_schedule.pack_cups": 1545;
  "tournament_schedule/Setting/tournament_schedule.column": 1546;
  "tournament_schedule/Setting/tournament_schedule.row": 1547;
  "tournament_schedule/Setting/tournament_schedule.day.<n>": 1548;
  "tournament_schedule/Setting/tournament_schedule.cell.<n>.<n>.grade": 1549;
  "tournament_schedule/Setting/tournament_schedule.cell.<n>.<n>.state": 1550;
  "tournament_schedule/Setting/tournament_schedule.info.rows": 1551;
  "tournament_schedule/Setting/tournament_schedule.info.<n>.runs": 1552;
  "tournament_schedule/Setting/tournament_schedule.info.<n>.run.<n>.text": 1553;
  "tournament_schedule/Setting/tournament_schedule.info.<n>.run.<n>.color": 1554;
  "tournament_schedule/Setting/tournament_schedule.talk.rows": 1555;
  "tournament_schedule/Setting/tournament_schedule.talk.<n>.runs": 1556;
  "tournament_schedule/Setting/tournament_schedule.talk.<n>.run.<n>.text": 1557;
  "tournament_schedule/Setting/tournament_schedule.talk.<n>.run.<n>.color": 1558;
  "tournament_schedule/Setting/tournament_schedule.talk_cursor": 1559;
  "tournament_bracket/Setting/tournament_bracket.revision": 1560;
  "tournament_bracket/Setting/tournament_bracket.phase": 1561;
  "tournament_bracket/Setting/tournament_bracket.fade": 1562;
  "tournament_bracket/Setting/tournament_bracket.card": 1563;
  "tournament_bracket/Setting/tournament_bracket.shade": 1564;
  "tournament_bracket/Setting/tournament_bracket.intro": 1565;
  "tournament_bracket/Setting/tournament_bracket.blackout": 1566;
  "tournament_bracket/Setting/tournament_bracket.board": 1567;
  "tournament_bracket/Setting/tournament_bracket.card_src": 1568;
  "tournament_bracket/Setting/tournament_bracket.cup": 1569;
  "tournament_bracket/Setting/tournament_bracket.label": 1570;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.name": 1571;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.x": 1572;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.y": 1573;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.src": 1574;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.rect": 1575;
  "tournament_bracket/Setting/tournament_bracket.slot.<n>.flip": 1576;
  "tournament_bracket/Setting/tournament_bracket.shots": 1577;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.x": 1578;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.y": 1579;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.src": 1580;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.rect": 1581;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.flip": 1582;
  "tournament_bracket/Setting/tournament_bracket.shot.<n>.doubled": 1583;
  "tournament_bracket/Setting/tournament_bracket.flashes": 1584;
  "tournament_bracket/Setting/tournament_bracket.flash.<n>.x": 1585;
  "tournament_bracket/Setting/tournament_bracket.flash.<n>.y": 1586;
  "tournament_bracket/Setting/tournament_bracket.flash_src": 1587;
  "tournament_bracket/Setting/tournament_bracket.flash_rect": 1588;
  "curling_hud/Setting/curling_hud.score_0_tens": 1589;
  "curling_hud/Setting/curling_hud.score_0_units": 1590;
  "curling_hud/Setting/curling_hud.score_1_tens": 1591;
  "curling_hud/Setting/curling_hud.score_1_units": 1592;
  "curling_hud/Setting/curling_hud.second": 1593;
  "curling_hud/Setting/curling_hud.ready": 1594;
  "curling_hud/Setting/curling_hud.gauge_team": 1595;
  "curling_hud/Setting/curling_hud.chevrons": 1596;
  "curling_hud/Setting/curling_hud.hand_team": 1597;
  "curling_hud/Setting/curling_hud.hand_row": 1598;
  "curling_hud/Setting/curling_hud.prompt": 1599;
  "curling_hud/Setting/curling_hud.hint_name": 1600;
  "curling_hud/Setting/curling_hud.hint_1": 1601;
  "curling_hud/Setting/curling_hud.hint_2": 1602;
  "curling_hud/Setting/curling_hud.hint_3": 1603;
  "curling_hud/Setting/curling_recruit.revision": 1604;
  "curling_hud/Setting/curling_recruit.shown": 1605;
  "curling_hud/Setting/curling_recruit.player": 1606;
  "curling_hud/Setting/curling_recruit.opponent": 1607;
  "curling_hud/Setting/curling_recruit.player_throws": 1608;
  "curling_hud/Setting/curling_recruit.opponent_throws": 1609;
  "curling_hud/Setting/curling_recruit.perfect": 1610;
  "curling_hud/Setting/curling_cup.shown": 1611;
  "curling_hud/Setting/curling_cup.standings": 1612;
  "curling_hud/Setting/curling_cup.name": 1613;
  "curling_hud/Setting/curling_cup.match": 1614;
  "curling_hud/Setting/curling_cup.matches": 1615;
  "curling_hud/Setting/curling_cup.rows": 1616;
  "curling_hud/Setting/curling_cup.row.<n>.team": 1617;
  "curling_hud/Setting/curling_cup.row.<n>.won": 1618;
  "curling_hud/Setting/curling_cup.row.<n>.points": 1619;
  "curling_hud/Setting/curling_cup.result": 1620;
  "curling_hud/Setting/curling_cup.next": 1621;
  "save_indicator/Setting/save_indicator.shown": 1622;
  "evolution_notice/Setting/evolution.active": 1623;
  "lives_box/Setting/lives_box.shown": 1624;
  "partner_menu/Setting/partner.meter.count": 1625;
  "field_numbers/Setting/field.numbers": 1626;
  "field_numbers/Setting/field.numbers.revision": 1627;
  "egg_box/Setting/egg_box_eggs": 1628;
  "egg_box/Setting/egg_box_egg_1_shell": 1629;
  "egg_box/Setting/egg_box_egg_1_icon": 1630;
  "egg_box/Setting/egg_box_egg_2_shell": 1631;
  "egg_box/Setting/egg_box_egg_2_icon": 1632;
  "egg_box/Setting/egg_box_egg_3_shell": 1633;
  "egg_box/Setting/egg_box_egg_3_icon": 1634;
  "egg_box/Setting/egg_box_egg_4_shell": 1635;
  "egg_box/Setting/egg_box_egg_4_icon": 1636;
  "egg_box/Setting/egg_box_egg_5_shell": 1637;
  "egg_box/Setting/egg_box_egg_5_icon": 1638;
  "egg_box/Setting/egg_box_egg_6_shell": 1639;
  "egg_box/Setting/egg_box_egg_6_icon": 1640;
  "egg_box/Setting/egg_box_egg_7_shell": 1641;
  "egg_box/Setting/egg_box_egg_7_icon": 1642;
  "egg_box/Setting/egg_box_egg_8_shell": 1643;
  "egg_box/Setting/egg_box_egg_8_icon": 1644;
  "fishing_bait/Setting/fishing_baits": 1645;
  "fishing_bait/Setting/fishing_bait_name.<n>": 1646;
  "fishing_bait/Setting/fishing_bait_count.<n>": 1647;
  "fishing_hud/Setting/fishing_hud.tension": 1648;
  "card_duel_hub/Setting/entry.mode": 1654;
  "card_duel_hub/Setting/card_duel_hub.cards": 1655;
  "card_duel_hub/Command/card_duel_hub_action": 1656;
  "card_duel/Setting/card_duel.view": 1657;
  "card_duel/Setting/card_duel.stage": 1658;
  "card_duel/Setting/card_duel.step": 1659;
  "card_duel/Setting/card_duel.turn": 1660;
  "card_duel/Setting/card_duel.round": 1661;
  "card_duel/Setting/card_duel.wins_needed": 1662;
  "card_duel/Setting/card_duel.result": 1663;
  "card_duel/Setting/card_duel.table": 1664;
  "card_duel/Setting/card_duel.choosing": 1665;
  "card_duel/Setting/card_duel.spot": 1666;
  "card_duel/Setting/card_duel.spot.slot": 1667;
  "card_duel/Setting/card_duel.button": 1668;
  "card_duel/Setting/card_duel.goal": 1669;
  "card_duel/Setting/card_duel.can_charge": 1670;
  "card_duel/Setting/card_duel.can_redraw": 1671;
  "card_duel/Setting/card_duel.can_draw_support": 1672;
  "card_duel/Setting/card_duel.menu": 1673;
  "card_duel/Setting/card_duel.ask": 1674;
  "card_duel/Setting/card_duel.ask.yes": 1675;
  "card_duel/Setting/card_duel.notes": 1676;
  "card_duel/Setting/card_duel.note.kind": 1677;
  "card_duel/Setting/card_duel.note.side": 1678;
  "card_duel/Setting/card_duel.note.card": 1679;
  "card_duel/Setting/card_duel.note.value": 1680;
  "card_duel/Setting/card_duel.cursor": 1681;
  "card_duel/Setting/card_duel.details": 1682;
  "card_duel/Setting/card_duel.detail.index": 1683;
  "card_duel/Setting/card_duel.detail.count": 1684;
  "card_duel/Setting/card_duel.detail.<id>": 1685;
  "card_duel/Setting/card_duel.detail.kind": 1686;
  "card_duel/Setting/card_duel.detail.picture": 1687;
  "card_duel/Setting/card_duel.detail.attack.<n>": 1688;
  "card_duel/Setting/card_duel.hand.<n>.<id>": 1689;
  "card_duel/Setting/card_duel.hand.<n>.kind": 1690;
  "card_duel/Setting/card_duel.hand.<n>.picture": 1691;
  "card_duel/Setting/card_duel.hand.<n>.attack.<n>": 1692;
  "card_duel/Setting/card_duel.hand.<n>.use": 1693;
  "card_duel/Setting/card_duel.hand.<n>.useful": 1694;
  "card_duel/Setting/card_duel.hand.<n>.charge": 1695;
  "card_duel/Setting/card_duel.hand.<n>.evolvable": 1696;
  "card_duel/Setting/card_duel.hand.<n>.divisor": 1697;
  "card_duel/Setting/card_duel.side.<n>.deck_id": 1698;
  "card_duel/Setting/card_duel.side.<n>.back": 1699;
  "card_duel/Setting/card_duel.side.<n>.portrait": 1700;
  "card_duel/Setting/card_duel.side.<n>.deck": 1701;
  "card_duel/Setting/card_duel.side.<n>.discard": 1702;
  "card_duel/Setting/card_duel.side.<n>.hand": 1703;
  "card_duel/Setting/card_duel.side.<n>.hp": 1704;
  "card_duel/Setting/card_duel.side.<n>.hp_full": 1705;
  "card_duel/Setting/card_duel.side.<n>.hp_lost": 1706;
  "card_duel/Setting/card_duel.side.<n>.points": 1707;
  "card_duel/Setting/card_duel.side.<n>.wins": 1708;
  "card_duel/Setting/card_duel.side.<n>.choice": 1709;
  "card_duel/Setting/card_duel.side.<n>.first": 1710;
  "card_duel/Setting/card_duel.side.<n>.attack.<n>": 1711;
  "card_duel/Setting/card_duel.side.<n>.attack.<n>.change": 1712;
  "card_duel/Setting/card_duel.side.<n>.active.<id>": 1713;
  "card_duel/Setting/card_duel.side.<n>.active.kind": 1714;
  "card_duel/Setting/card_duel.side.<n>.active.picture": 1715;
  "card_duel/Setting/card_duel.side.<n>.active.attack.<n>": 1716;
  "card_duel/Setting/card_duel.side.<n>.played.<id>": 1717;
  "card_duel/Setting/card_duel.side.<n>.played.kind": 1718;
  "card_duel/Setting/card_duel.side.<n>.played.picture": 1719;
  "card_duel/Setting/card_duel.side.<n>.played.attack.<n>": 1720;
  "card_duel/Setting/card_duel.side.<n>.discard_top.<id>": 1721;
  "card_duel/Setting/card_duel.side.<n>.discard_top.kind": 1722;
  "card_duel/Setting/card_duel.side.<n>.discard_top.picture": 1723;
  "card_duel/Setting/card_duel.side.<n>.discard_top.attack.<n>": 1724;
  "card_duel/Setting/card_duel.side.<n>.points_card.count": 1725;
  "card_duel/Setting/card_duel.side.<n>.points_card.<n>.<id>": 1726;
  "card_duel/Setting/card_duel.side.<n>.points_card.<n>.kind": 1727;
  "card_duel/Setting/card_duel.side.<n>.points_card.<n>.picture": 1728;
  "card_duel/Setting/card_duel.side.<n>.points_card.<n>.attack.<n>": 1729;
  "card_duel/Setting/card_duel.side.<n>.below.count": 1730;
  "card_duel/Setting/card_duel.side.<n>.below.<n>.<id>": 1731;
  "card_duel/Setting/card_duel.side.<n>.below.<n>.kind": 1732;
  "card_duel/Setting/card_duel.side.<n>.below.<n>.picture": 1733;
  "card_duel/Setting/card_duel.side.<n>.below.<n>.attack.<n>": 1734;
  "card_duel/Setting/card_duel.deck.<n>.<id>": 1735;
  "card_duel/Setting/card_duel.deck.<n>.kind": 1736;
  "card_duel/Setting/card_duel.deck.<n>.picture": 1737;
  "card_duel/Setting/card_duel.deck.<n>.attack.<n>": 1738;
  "card_duel/Command/card_duel_action": 1739;
  "save_slots/Argument/fresh": 1900;
  "main_menu/Setting/title.hour": 1901;
  "card_market/Command/card_market_action": 1902;
  "card_market/Setting/card_market.revision": 1903;
  "card_market/Setting/card_market.view": 1904;
  "card_market/Setting/card_market.shop": 1905;
  "card_market/Setting/card_market.money": 1906;
  "card_market/Setting/card_market.points": 1907;
  "card_market/Setting/card_market.note": 1908;
  "card_market/Setting/card_market.art": 1909;
  "card_market/Setting/card_market.pack.count": 1910;
  "card_market/Setting/card_market.pack.cursor": 1911;
  "card_market/Setting/card_market.pack.<n>.id": 1912;
  "card_market/Setting/card_market.pack.<n>.price": 1913;
  "card_market/Setting/card_market.pack.<n>.owned": 1914;
  "card_market/Setting/card_market.pack.<n>.total": 1915;
  "card_market/Setting/card_market.pack.<n>.free": 1916;
  "card_market/Setting/card_market.amount.cursor": 1917;
  "card_market/Setting/card_market.amount.<n>.packs": 1918;
  "card_market/Setting/card_market.amount.<n>.price": 1919;
  "card_market/Setting/card_market.amount.<n>.enough": 1920;
  "card_market/Setting/card_market.size": 1921;
  "card_market/Setting/card_market.always_new": 1922;
  "card_market/Setting/card_market.slot.count": 1923;
  "card_market/Setting/card_market.slot.<n>.count": 1924;
  "card_market/Setting/card_market.slot.<n>.chance.<n>": 1925;
  "card_market/Setting/card_market.last.<n>": 1926;
  "card_market/Setting/card_market.long.pack.<n>": 1927;
  "card_market/Setting/card_market.long.card.<n>": 1928;
  "card_market/Setting/card_market.shiny_one_in": 1929;
  "card_market/Setting/card_market.luck.opened": 1930;
  "card_market/Setting/card_market.luck.since_s": 1931;
  "card_market/Setting/card_market.luck.s_within": 1932;
  "card_market/Setting/card_market.luck.since_ss": 1933;
  "card_market/Setting/card_market.luck.ss_from": 1934;
  "card_market/Setting/card_market.luck.ss_step": 1935;
  "card_market/Setting/card_market.luck.ss_base": 1936;
  "card_market/Setting/card_market.luck.ss_at": 1937;
  "card_market/Setting/card_market.luck.featured_sure": 1938;
  "card_market/Setting/card_market.luck.last.count": 1939;
  "card_market/Setting/card_market.luck.last.<n>": 1940;
  "card_market/Setting/card_market.rarity.<n>.owned": 1941;
  "card_market/Setting/card_market.rarity.<n>.total": 1942;
  "card_market/Setting/card_market.card.count": 1943;
  "card_market/Setting/card_market.card.cursor": 1944;
  "card_market/Setting/card_market.card.<n>.<id>": 1945;
  "card_market/Setting/card_market.card.<n>.kind": 1946;
  "card_market/Setting/card_market.card.<n>.picture": 1947;
  "card_market/Setting/card_market.card.<n>.name": 1948;
  "card_market/Setting/card_market.card.<n>.attack.<n>": 1949;
  "card_market/Setting/card_market.card.<n>.rarity": 1950;
  "card_market/Setting/card_market.card.<n>.copies": 1951;
  "card_market/Setting/card_market.card.<n>.count": 1952;
  "card_market/Setting/card_market.card.<n>.worth": 1953;
  "card_market/Setting/card_market.card.<n>.new": 1954;
  "card_market/Setting/card_market.card.<n>.shiny": 1955;
  "card_market/Setting/card_market.card.<n>.featured": 1956;
  "card_market/Setting/card_market.card.<n>.marked": 1957;
  "card_market/Setting/card_market.open.stage": 1958;
  "card_market/Setting/card_market.open.tear": 1959;
  "card_market/Setting/card_market.open.light": 1960;
  "card_market/Setting/card_market.open.pack": 1961;
  "card_market/Setting/card_market.open.packs": 1962;
  "card_market/Setting/card_market.result.packs": 1963;
  "card_market/Setting/card_market.result.box": 1964;
  "card_market/Setting/card_market.result.cards": 1965;
  "card_market/Setting/card_market.result.new": 1966;
  "card_market/Setting/card_market.result.before": 1967;
  "card_market/Setting/card_market.result.after": 1968;
  "card_market/Setting/card_market.result.total": 1969;
  "card_market/Setting/card_market.result.spares": 1970;
  "card_market/Setting/card_market.result.spare_bits": 1971;
  "card_market/Setting/card_market.result.spare_points": 1972;
  "card_market/Setting/card_market.result.step": 1973;
  "card_market/Setting/card_market.sell.marked": 1974;
  "card_market/Setting/card_market.sell.bits": 1975;
  "card_market/Setting/card_market.sell.points": 1976;
  "card_market/Setting/card_market.sell.focus": 1977;
  "card_market/Setting/card_market.sell.top": 1978;
  "card_market/Setting/card_market.sell.total": 1979;
  "card_market/Setting/card_market.sell.rarity.<n>.count": 1980;
  "card_market/Setting/card_market.sell.rarity.<n>.bits": 1981;
  "card_market/Setting/card_market.album.set": 1982;
  "card_market/Setting/card_market.album.missing": 1983;
  "card_market/Setting/card_market.album.owned": 1984;
  "card_market/Setting/card_market.album.total": 1985;
  "card_market/Setting/card_market.album.steps_done": 1986;
  "card_market/Setting/card_market.album.steps": 1987;
  "card_market/Setting/card_market.album.choices": 1988;
  "card_market/Setting/card_market.album.set.count": 1989;
  "card_market/Setting/card_market.album.set.<n>.id": 1990;
  "card_market/Setting/card_market.album.set.<n>.back": 1991;
  "card_market/Setting/card_market.album.set.<n>.owned": 1992;
  "card_market/Setting/card_market.album.set.<n>.total": 1993;
  "card_market/Setting/card_market.album.step.count": 1994;
  "card_market/Setting/card_market.album.step.<n>.id": 1995;
  "card_market/Setting/card_market.album.step.<n>.cards": 1996;
  "card_market/Setting/card_market.album.step.<n>.done": 1997;
  "card_market/Setting/card_market.place": 1998;
  "card_market/Setting/card_market.keep": 1999;
  "pause_menu/Option/card_shop": 2000;
  "options/Query/options.available": 2001;
  "options/Setting/options.available.<name>": 2002;
  "pause_menu/Option/map_art": 2003;
  "pause_menu/Option/item_art": 2004;
  "options/Query/options.style": 2005;
  "options/Action/options.set_style": 2006;
  "options/Query/options.follows_host": 2007;
  "options/Setting/options.host.<name>": 2008;
  "card_market/Setting/card_market.look.set": 2009;
  "card_market/Setting/card_market.look.place": 2010;
  "card_market/Setting/card_market.look.total": 2011;
  "card_market/Setting/card_market.amount.<n>.in_stock": 2012;
  "card_market/Setting/card_market.shelf.size": 2013;
  "card_market/Setting/card_market.shelf.left": 2014;
  "card_market/Setting/card_market.shelf.per_day": 2015;
  "card_market/Setting/card_market.shelf.full_in": 2016;
  "pause_menu/Option/fair_trades": 2017;
  "card_market/Setting/card_market.exchange": 2018;
  "card_market/Setting/card_market.look.points": 2019;
  "card_market/Setting/card_market.duel_wins": 2020;
  "card_market/Setting/card_market.duels_won": 2021;
  "world_map/Command/world_map_tool": 2022;
  "world_map/Command/world_map_level": 2023;
  "world_map/Command/world_map_filter": 2024;
  "world_map/Command/world_map_way": 2025;
  "world_map/Command/world_map_result": 2026;
  "world_map/Command/world_map_write": 2027;
  "world_map/Command/world_map_player": 2028;
  "world_map/Setting/world_map.level": 2029;
  "world_map/Setting/world_map.world": 2030;
  "world_map/Setting/world_map.land_key": 2031;
  "world_map/Setting/world_map.zone_key": 2032;
  "world_map/Setting/world_map.view_revision": 2033;
  "world_map/Setting/world_map.top": 2034;
  "world_map/Setting/world_map.pan_x": 2035;
  "world_map/Setting/world_map.pan_y": 2036;
  "world_map/Setting/world_map.labels": 2037;
  "world_map/Setting/world_map.label.<n>.name": 2038;
  "world_map/Setting/world_map.label.<n>.zone": 2039;
  "world_map/Setting/world_map.label.<n>.x": 2040;
  "world_map/Setting/world_map.label.<n>.y": 2041;
  "world_map/Setting/world_map.label.<n>.size": 2042;
  "world_map/Setting/world_map.label.<n>.dim": 2043;
  "world_map/Setting/world_map.badges": 2044;
  "world_map/Setting/world_map.badge.<n>.service": 2045;
  "world_map/Setting/world_map.badge.<n>.x": 2046;
  "world_map/Setting/world_map.badge.<n>.y": 2047;
  "world_map/Setting/world_map.badge.<n>.found": 2048;
  "world_map/Setting/world_map.partner": 2049;
  "world_map/Setting/world_map.me_key": 2050;
  "world_map/Setting/world_map.me_full": 2051;
  "world_map/Setting/world_map.me_plate": 2052;
  "world_map/Setting/world_map.me_plate_x": 2053;
  "world_map/Setting/world_map.me_plate_y": 2054;
  "world_map/Setting/world_map.me_x": 2055;
  "world_map/Setting/world_map.me_y": 2056;
  "world_map/Setting/world_map.goal": 2057;
  "world_map/Setting/world_map.goal_x": 2058;
  "world_map/Setting/world_map.goal_y": 2059;
  "world_map/Setting/world_map.plate": 2060;
  "world_map/Setting/world_map.plate_x": 2061;
  "world_map/Setting/world_map.plate_y": 2062;
  "world_map/Setting/world_map.plate_key": 2063;
  "world_map/Setting/world_map.plate_note": 2064;
  "world_map/Setting/world_map.plate_done": 2065;
  "world_map/Setting/world_map.plate_total": 2066;
  "world_map/Setting/world_map.plate_services": 2067;
  "world_map/Setting/world_map.plate_of": 2068;
  "world_map/Setting/world_map.card": 2069;
  "world_map/Setting/world_map.card_key": 2070;
  "world_map/Setting/world_map.card_note": 2071;
  "world_map/Setting/world_map.card_done": 2072;
  "world_map/Setting/world_map.card_total": 2073;
  "world_map/Setting/world_map.card_services": 2074;
  "world_map/Setting/world_map.card_of": 2075;
  "world_map/Setting/world_map.card_about": 2076;
  "world_map/Setting/world_map.card_maps": 2077;
  "world_map/Setting/world_map.card_goal": 2078;
  "world_map/Setting/world_map.card_enter": 2079;
  "world_map/Setting/world_map.card_player": 2080;
  "world_map/Setting/world_map.card_bird": 2081;
  "world_map/Setting/world_map.ways": 2082;
  "world_map/Setting/world_map.way.<n>.name": 2083;
  "world_map/Setting/world_map.way.<n>.kind": 2084;
  "world_map/Setting/world_map.way.<n>.side": 2085;
  "world_map/Setting/world_map.route": 2086;
  "world_map/Setting/world_map.route_key": 2087;
  "world_map/Setting/world_map.route_steps": 2088;
  "world_map/Setting/world_map.route_kinds": 2089;
  "world_map/Setting/world_map.filters_open": 2090;
  "world_map/Setting/world_map.filters": 2091;
  "world_map/Setting/world_map.filter.<n>.id": 2092;
  "world_map/Setting/world_map.filter.<n>.count": 2093;
  "world_map/Setting/world_map.filter.<n>.on": 2094;
  "world_map/Setting/world_map.filter.<n>.focus": 2095;
  "world_map/Setting/world_map.search_open": 2096;
  "world_map/Setting/world_map.search_text": 2097;
  "world_map/Setting/world_map.results": 2098;
  "world_map/Setting/world_map.result.<n>.name": 2099;
  "world_map/Setting/world_map.result.<n>.zone": 2100;
  "world_map/Setting/world_map.result.<n>.focus": 2101;
  "world_map/Setting/world_map.letters": 2102;
  "world_map/Setting/world_map.letter.<n>.text": 2103;
  "world_map/Setting/world_map.letter.<n>.focus": 2104;
  "world_map/Setting/world_map.legend_open": 2105;
  "world_map/Setting/world_map.below": 2106;
  "world_map/Setting/world_map.notice": 2107;
  "world_map/Setting/world_map.notices": 2108;
  "world_map/Setting/world_map.names": 2109;
  "world_map/Setting/world_map.name.<n>.id": 2110;
  "world_map/Setting/world_map.name.<n>.key": 2111;
  "world_map/Setting/world_map.player.<n>.partner": 2112;
  "world_map/Setting/world_map.player.<n>.shown": 2113;
  "world_map/Setting/world_map.player.<n>.picked": 2114;
  "world_map/Setting/world_map.player.<n>.left": 2115;
  "world_map/Setting/world_map.player.<n>.top": 2116;
  "world_map/Report/world_map.names": 2117;
  "world_map/Report/world_map.look": 2118;
  "world_map/Report/world_map.panels": 2119;
  "world_map/Report/world_map.fingers": 2120;
  "pause_box/Argument/options": 2121;
  "hud/Setting/safe_area.left": 2122;
  "hud/Setting/safe_area.top": 2123;
  "hud/Setting/safe_area.right": 2124;
  "hud/Setting/safe_area.bottom": 2125;
  "pause_menu/Option/living_maps": 2126;
  "pause_menu/Option/camera_depth": 2127;
  "pause_menu/Option/nature_volume": 2128;
  "pause_menu/Option/island_nature": 2129;
  "card_market/Setting/card_market.deck": 2130;
  "card_market/Setting/card_market.card.<n>.in_deck": 2131;
  "card_deck/Command/card_deck_action": 2132;
  "card_deck/Setting/card_deck.revision": 2133;
  "card_deck/Setting/card_deck.open": 2134;
  "card_deck/Setting/card_deck.area": 2135;
  "card_deck/Setting/card_deck.deck.count": 2136;
  "card_deck/Setting/card_deck.deck.most": 2137;
  "card_deck/Setting/card_deck.deck.cursor": 2138;
  "card_deck/Setting/card_deck.deck.in_use": 2139;
  "card_deck/Setting/card_deck.deck.<n>.name": 2140;
  "card_deck/Setting/card_deck.deck.<n>.cards": 2141;
  "card_deck/Setting/card_deck.deck.<n>.ready": 2142;
  "card_deck/Setting/card_deck.filter.cursor": 2143;
  "card_deck/Setting/card_deck.filter.type.<n>": 2144;
  "card_deck/Setting/card_deck.filter.support": 2145;
  "card_deck/Setting/card_deck.filter.level": 2146;
  "card_deck/Setting/card_deck.filter.order": 2147;
  "card_deck/Setting/card_deck.cards.total": 2148;
  "card_deck/Setting/card_deck.cards.first": 2149;
  "card_deck/Setting/card_deck.cards.shown": 2150;
  "card_deck/Setting/card_deck.cards.cursor": 2151;
  "card_deck/Setting/card_deck.card.<n>.<id>": 2152;
  "card_deck/Setting/card_deck.card.<n>.kind": 2153;
  "card_deck/Setting/card_deck.card.<n>.picture": 2154;
  "card_deck/Setting/card_deck.card.<n>.attack.<n>": 2155;
  "card_deck/Setting/card_deck.card.<n>.id": 2156;
  "card_deck/Setting/card_deck.card.<n>.copies": 2157;
  "card_deck/Setting/card_deck.card.<n>.usable": 2158;
  "card_deck/Setting/card_deck.card.<n>.missing": 2159;
  "card_deck/Setting/card_deck.picked": 2160;
  "card_deck/Setting/card_deck.picked.<id>": 2161;
  "card_deck/Setting/card_deck.picked.kind": 2162;
  "card_deck/Setting/card_deck.picked.picture": 2163;
  "card_deck/Setting/card_deck.picked.attack.<n>": 2164;
  "card_deck/Setting/card_deck.picked.id": 2165;
  "card_deck/Setting/card_deck.picked.copies": 2166;
  "card_deck/Setting/card_deck.picked.usable": 2167;
  "card_deck/Setting/card_deck.picked.missing": 2168;
  "card_deck/Setting/card_deck.pair.count": 2169;
  "card_deck/Setting/card_deck.pair.<n>.<id>": 2170;
  "card_deck/Setting/card_deck.pair.<n>.kind": 2171;
  "card_deck/Setting/card_deck.pair.<n>.picture": 2172;
  "card_deck/Setting/card_deck.pair.<n>.attack.<n>": 2173;
  "card_deck/Setting/card_deck.pair.<n>.id": 2174;
  "card_deck/Setting/card_deck.pair.<n>.copies": 2175;
  "card_deck/Setting/card_deck.pair.<n>.usable": 2176;
  "card_deck/Setting/card_deck.pair.<n>.missing": 2177;
  "card_deck/Setting/card_deck.pair.<n>.reason": 2178;
  "card_deck/Setting/card_deck.stack.count": 2179;
  "card_deck/Setting/card_deck.stack.creatures": 2180;
  "card_deck/Setting/card_deck.stack.columns": 2181;
  "card_deck/Setting/card_deck.stack.cursor": 2182;
  "card_deck/Setting/card_deck.stack.<n>.<id>": 2183;
  "card_deck/Setting/card_deck.stack.<n>.kind": 2184;
  "card_deck/Setting/card_deck.stack.<n>.picture": 2185;
  "card_deck/Setting/card_deck.stack.<n>.attack.<n>": 2186;
  "card_deck/Setting/card_deck.stack.<n>.id": 2187;
  "card_deck/Setting/card_deck.stack.<n>.copies": 2188;
  "card_deck/Setting/card_deck.stack.<n>.usable": 2189;
  "card_deck/Setting/card_deck.stack.<n>.missing": 2190;
  "card_deck/Setting/card_deck.size": 2191;
  "card_deck/Setting/card_deck.total": 2192;
  "card_deck/Setting/card_deck.creatures": 2193;
  "card_deck/Setting/card_deck.support": 2194;
  "card_deck/Setting/card_deck.level.<n>": 2195;
  "card_deck/Setting/card_deck.type.<n>": 2196;
  "card_deck/Setting/card_deck.fault": 2197;
  "card_deck/Setting/card_deck.fault.card": 2198;
  "card_deck/Setting/card_deck.fault.count": 2199;
  "card_deck/Setting/card_deck.dialog": 2200;
  "card_deck/Setting/card_deck.dialog.cursor": 2201;
  "card_deck/Setting/card_deck.name": 2202;
  "card_deck/Setting/card_deck.menu.count": 2203;
  "card_deck/Setting/card_deck.menu.<n>.id": 2204;
  "card_deck/Setting/card_deck.menu.<n>.enabled": 2205;
  "card_deck/Setting/card_deck.note": 2206;
  "card_deck/Setting/card_deck.note.card": 2207;
  "card_deck/Setting/card_deck.note.count": 2208;
  "versus/Setting/versus.error_species": 2209;
  "online/Setting/online.current.species": 2210;
  "online/Setting/online.current.start_anyway": 2211;
  "hud/Setting/hud.care.<n>.slot": 2212;
  "hud/Setting/hud.care.<n>.item": 2213;
  "hud/Setting/hud.care.<n>.item_count": 2214;
  "controls/Setting/controls.actions": 2215;
  "controls/Setting/controls.keyboard.<action>": 2216;
  "controls/Setting/controls.gamepad.<action>": 2217;
  "controls/Setting/controls.changed.<action>": 2218;
  "controls/Setting/controls.any_changed": 2219;
  "controls/Setting/controls.capture": 2220;
  "controls/Setting/controls.capture_side": 2221;
  "controls/Setting/controls.capture_seconds": 2222;
  "controls/Setting/controls.taken": 2223;
  "controls/Setting/controls.taken_by": 2224;
  "controls/Setting/controls.can_swap": 2225;
  "controls/Command/controls_open": 2226;
  "controls/Command/controls_done": 2227;
  "controls/Command/controls_capture": 2228;
  "controls/Command/controls_capture_cancel": 2229;
  "controls/Command/controls_swap": 2230;
  "controls/Command/controls_reset": 2231;
  "controls/Command/controls_reset_all": 2232;
  "dev_menu/Command/dev_menu_filter": 2233;
  "dev_menu/Setting/dev_menu.filter": 2234;
  "dev_menu/Setting/dev_menu.filtering": 2235;
  "dev_menu/Setting/dev_menu.revision": 2236;
  "dev_menu/Setting/dev_menu.answer": 2237;
  "dev_menu/Setting/dev_menu.<id>.<n>.picture": 2238;
  "dev_menu/Setting/dev_menu.<id>.<n>.picture_rect": 2239;
  "dev_menu/Setting/dev_menu.<id>.<n>.group": 2240;
  "dev_menu/Setting/dev_menu.day": 2241;
  "dev_menu/Setting/dev_menu.year": 2242;
  "dev_menu/Setting/dev_menu.days_per_year": 2243;
  "dev_menu/Setting/dev_menu.hour": 2244;
  "dev_menu/Setting/dev_menu.minute": 2245;
  "dev_menu/Setting/dev_menu.clock_speed": 2246;
  "dev_menu/Setting/dev_menu.can_jump": 2247;
  "dev_menu/Setting/dev_menu.money": 2248;
  "dev_menu/Setting/dev_menu.map": 2249;
  "dev_menu/Setting/dev_menu.next_cup": 2250;
  "dev_menu/Setting/dev_menu.days.<n>.cup": 2251;
  "dev_menu/Setting/dev_menu.days.<n>.open": 2252;
  "dev_menu/Setting/dev_menu.partner.name": 2253;
  "dev_menu/Setting/dev_menu.partner.species": 2254;
  "dev_menu/Setting/dev_menu.partner.level": 2255;
  "dev_menu/Setting/dev_menu.partner.hp": 2256;
  "dev_menu/Setting/dev_menu.partner.mp": 2257;
  "dev_menu/Setting/dev_menu.partner.offense": 2258;
  "dev_menu/Setting/dev_menu.partner.defense": 2259;
  "dev_menu/Setting/dev_menu.partner.speed": 2260;
  "dev_menu/Setting/dev_menu.partner.brains": 2261;
  "dev_menu/Setting/dev_menu.partner.happiness": 2262;
  "dev_menu/Setting/dev_menu.partner.discipline": 2263;
  "dev_menu/Setting/dev_menu.partner.tiredness": 2264;
  "dev_menu/Setting/dev_menu.partner.weight": 2265;
  "dev_menu/Setting/dev_menu.partner.care": 2266;
  "dev_menu/Setting/dev_menu.partner.lives": 2267;
  "pause_menu/Option/reduced_motion": 2268;
  "calendar/Setting/hud.clock.year": 2269;
  "calendar/Setting/hud.clock.day": 2270;
  "calendar/Setting/season": 2271;
  "calendar/Option/reduced_motion": 2272;
  "calendar/Setting/calendar.revision": 2273;
  "calendar/Setting/calendar.arena_open": 2274;
  "calendar/Setting/calendar.partner": 2275;
  "calendar/Setting/calendar.days": 2276;
  "calendar/Setting/calendar.day.<n>.cups": 2277;
  "calendar/Setting/calendar.cups": 2278;
  "calendar/Setting/calendar.cup.<n>.state": 2279;
  "calendar/Setting/calendar.cup.<n>.name": 2280;
  "calendar/Setting/calendar.cup.<n>.index": 2281;
  "calendar/Setting/calendar.cup.<n>.grade": 2282;
  "calendar/Setting/calendar.cup.<n>.banner": 2283;
  "calendar/Setting/calendar.cup.<n>.admits": 2284;
  "calendar/Setting/calendar.cup.<n>.rivals": 2285;
  "calendar/Setting/calendar.cup.<n>.rivals_needed": 2286;
  "calendar/Setting/calendar.cup.<n>.recruits": 2287;
  "calendar/Setting/calendar.cup.<n>.recruits_needed": 2288;
  "calendar/Setting/calendar.cup.<n>.grade_a_needed": 2289;
  "calendar/Setting/calendar.cup.<n>.grade_a_won": 2290;
  "calendar/Setting/calendar.signed": 2291;
  "calendar/Setting/calendar.signed_day": 2292;
  "calendar/Setting/calendar.sign_up_until": 2293;
  "calendar/Setting/calendar.enter_until": 2294;
  "calendar/Option/graphics_preset": 2295;
  "pause_menu/Option/card_motion": 2296;
  "card_duel/Setting/card_duel.guide": 2297;
  "card_duel/Setting/card_duel.guide.<n>.<id>": 2298;
  "card_duel/Setting/card_duel.guide.<n>.kind": 2299;
  "card_duel/Setting/card_duel.guide.<n>.picture": 2300;
  "card_duel/Setting/card_duel.guide.<n>.attack.<n>": 2301;
  "card_duel/Setting/card_duel.lesson.line": 2302;
  "card_duel/Setting/card_duel.lesson.zone": 2303;
  "card_duel/Setting/card_duel.lesson.do": 2304;
  "card_duel/Setting/card_duel.lesson.step": 2305;
  "card_duel/Setting/card_duel.lesson.steps": 2306;
  "card_duel/Setting/card_duel.lesson.portrait": 2307;
  "card_duel/Option/card_motion": 2308;
  "card_duel_hub/Setting/card_duel_hub.new": 2309;
  "card_duel/Command/card_sound": 2310;
  "card_duel/Option/reduced_motion": 2311;
  "card_duel/Report/card_duel.fingers": 2312;
  "hud/Setting/hud.minimap_exit": 2313;
  "pause_menu/Option/notebook_style": 2314;
  "pause_menu/Option/notebook_hints": 2315;
  "pause_menu/Setting/notebook.owned": 2316;
  "notebook/Option/notebook_style": 2317;
  "notebook/Option/notebook_hints": 2318;
  "notebook/Option/reduced_motion": 2319;
  "notebook/Option/graphics_preset": 2320;
  "notebook/Setting/season": 2321;
  "notebook/Setting/notebook.revision": 2322;
  "notebook/Setting/notebook.owned": 2323;
  "notebook/Setting/notebook.title": 2324;
  "notebook/Setting/notebook.ask": 2325;
  "notebook/Setting/notebook.map": 2326;
  "notebook/Setting/notebook.map_title": 2327;
  "notebook/Setting/notebook.goals": 2328;
  "notebook/Setting/notebook.goal": 2329;
  "notebook/Setting/notebook.goal.title": 2330;
  "notebook/Setting/notebook.goal.stamp": 2331;
  "notebook/Setting/notebook.goal.picture": 2332;
  "notebook/Setting/notebook.done": 2333;
  "notebook/Setting/notebook.tallies": 2334;
  "notebook/Setting/notebook.tally.<n>.label": 2335;
  "notebook/Setting/notebook.tally.<n>.count": 2336;
  "notebook/Setting/notebook.tally.<n>.goal": 2337;
  "notebook/Setting/notebook.entries": 2338;
  "notebook/Setting/notebook.entry.<n>.id": 2339;
  "notebook/Setting/notebook.entry.<n>.level": 2340;
  "notebook/Setting/notebook.entry.<n>.seen": 2341;
  "notebook/Setting/notebook.entry.<n>.name": 2342;
  "notebook/Setting/notebook.entry.<n>.place": 2343;
  "notebook/Setting/notebook.entry.<n>.note.<n>": 2344;
  "notebook/Setting/notebook.entry.<n>.drawing": 2345;
  "notebook/Setting/notebook.entry.<n>.x": 2346;
  "notebook/Setting/notebook.entry.<n>.y": 2347;
  "notebook/Command/notebook_action": 2348;
  "notebook/Setting/notebook.tab.<n>.icon": 2349;
  "notebook/Setting/notebook.goal.finished": 2350;
  "coop_trade/Command/coop_trade_ask": 2351;
  "pause_menu/Option/card_figures": 2352;
  "card_duel/Setting/card_duel.side.<n>.figure": 2353;
  "card_duel/Setting/card_duel.side.<n>.figure.left": 2354;
  "card_duel/Setting/card_duel.side.<n>.figure.top": 2355;
  "card_duel/Setting/card_duel.side.<n>.figure.width": 2356;
  "card_duel/Setting/card_duel.side.<n>.figure.height": 2357;
}

/** The index of every screen (contract.ids), by which a backend is told what to show. */
export interface ScreenIds {
  "hud": 0;
  "pause_menu": 1;
  "ui_notice": 2;
  "screenshot_notice": 3;
  "stream_notice": 4;
  "software_notice": 5;
  "field_item_notice": 6;
  "award_notice": 7;
  "fishing_notice": 8;
  "save_indicator": 9;
  "evolution_notice": 10;
  "coop_hud": 11;
  "coop_battle": 12;
  "coop_trade": 13;
  "coop_duel": 14;
  "money_box": 15;
  "bird_transport": 16;
  "lives_box": 17;
  "partner_menu": 18;
  "skin_picker": 19;
  "story": 20;
  "dialog": 21;
  "naming": 22;
  "clock": 23;
  "field": 24;
  "partner": 25;
  "bag": 26;
  "player": 27;
  "options": 28;
  "battle": 29;
  "tournament_match": 30;
  "versus": 31;
  "online": 32;
  "carer": 33;
  "weather": 34;
  "main_menu": 35;
  "save_slots": 36;
  "new_game_mode": 37;
  "new_game_rules": 38;
  "new_game_randomizer": 39;
  "sleep_menu": 40;
  "save_machine": 41;
  "egg_box": 42;
  "collections": 43;
  "destination_choice": 44;
  "fishing_bait": 45;
  "world_map": 46;
  "shop_menu": 47;
  "shop_haggle": 48;
  "shop_job_rules": 49;
  "care_menu": 50;
  "card_shop": 51;
  "merit_shop": 52;
  "item_keeper": 53;
  "jukebox": 54;
  "trade_menu": 55;
  "discard_menu": 56;
  "tournament_schedule": 57;
  "ds_settings": 58;
  "touch_layout_editor": 59;
  "tamer_look": 60;
  "dev_menu": 61;
  "gym_stats": 62;
  "gym_slots": 63;
  "tournament_bracket": 64;
  "curling_hud": 65;
  "field_numbers": 66;
  "fishing_hud": 67;
  "story_textbox": 68;
  "naming_box": 69;
  "pause_box": 70;
  "panel_home": 71;
  "care_hud": 72;
  "care_achievements": 73;
  "bug_report": 74;
  "online_hub": 75;
  "online_profile": 76;
  "online_rooms": 77;
  "online_room": 78;
  "online_status": 79;
  "card_duel_hub": 80;
  "card_duel": 81;
  "card_market": 82;
  "card_deck": 83;
  "controls": 84;
  "calendar": 85;
  "notebook": 86;
}
