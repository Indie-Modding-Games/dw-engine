---@meta
-- The UI API 0.77.0 (docs/modding/ui-api.md) for the Lua language server. The game
-- tests write it with DWE_WRITE_API_DOC=1: do not edit it by hand.

ui = {}

--- The value of a setting the game publishes; nil if it does not publish it.
---@param name string
---@return any
function ui.setting(name) end

--- Sends a command to the game, which handles it once.
---@param name string
---@param value any?
function ui.send(name, value) end

--- Tells the game a state; the game reads the last value when it needs it.
---@param name string
---@param value any?
function ui.report(name, value) end

--- Shows a screen; modal takes the navigation. args reaches its on_show.
---@param screen string
---@param modal boolean?
---@param args table?
function ui.show(screen, modal, args) end

--- Hides a screen.
---@param screen string
function ui.hide(screen) end

--- Whether a screen is visible.
---@param screen string
---@return boolean
function ui.is_visible(screen) end

--- The value the skin gives a layout option on this screen; nil without one.
---@param option string
---@return string?
function ui.layout(option) end

--- The name of the control that performs an action on the device in use.
---@param action string
---@return string
function ui.prompt(action) end

--- The device in use: keyboard_mouse or gamepad.
---@return string
function ui.device() end

--- The family of the gamepad in use.
---@return string
function ui.gamepad_family() end

--- The frames drawn so far: after a slow one, on_tick runs many times before the next.
---@return number
function ui.frames() end

--- The languages the player can choose.
---@return string[]
function ui.languages() end

--- The text in capitals, accented, Vietnamese, Greek and Cyrillic letters too (`string.upper` only knows ASCII), as the language writes them (Turkish İ, Greek without accents): the one given, else the player's.
---@param text string
---@param language? string
---@return string
function ui.upper(text, language?) end

--- The text in small letters, in the same alphabets and languages.
---@param text string
---@param language? string
---@return string
function ui.lower(text, language?) end

--- The skins the player can choose.
---@return string[]
function ui.skins() end

--- The text key of a skin's name; empty if it does not exist.
---@param id string
---@return string
function ui.skin_name_key(id) end

--- Plays box_open, box_close or confirm; false for any other name.
---@param name string
---@return boolean
function ui.cue(name) end

--- The text of a key in the player's language, with its placeholders filled in.
---@param key string
---@param args table?
---@return string
function t(key, args) end

--- The name the interface loaded the document with.
---@type string
document_name = nil

hooks = {}

--- Calls handler each time the event arrives; up to 64 per document.
---@param event string
---@param handler fun(event: table, document: Element)
function hooks.on(event, handler) end

--- Stops calling handler for that event.
---@param event string
---@param handler function
function hooks.off(event, handler) end

--- Called by the interface when the document is shown.
---@param document Element
---@param args table
function on_show(document, args) end

--- Called by the interface when the document is hidden.
---@param document Element
function on_hide(document) end

--- Called by the interface when a setting changes, with the document visible.
---@param document Element
---@param name string
function on_setting(document, name) end

--- A navigation action (confirm, cancel, menu...); true if the document handles it.
---@param document Element
---@param action string
---@return boolean?
function on_action(document, action) end

--- Every frame while the document is visible.
---@param document Element
---@param seconds number
function on_tick(document, seconds) end

--- The device in use or the player's controls changed.
---@param document Element
function on_device(document) end

--- The language changed.
---@param document Element
function on_language(document) end

---@class Element
---@field id string Its id (a read-only field).
local Element = {}

--- Whether the element exists.
---@return boolean
function Element:valid() end

--- The element with that id inside this one.
---@param id string
---@return Element
function Element:get(id) end

--- Sets its text.
---@param text string
function Element:set_text(text) end

--- Turns it into the picture of the control that performs the action; `key:<name>` (`key:enter`, `key:backspace`) is that key itself, on the keyboard only.
---@param action string
---@param icon boolean?
function Element:set_prompt(action, icon) end

--- Sets a text with its {prompt:action} marks drawn as controls.
---@param text string
---@param original boolean?
function Element:set_prompt_text(text, original) end

--- Its content.
---@return string
function Element:text() end

--- Adds or removes a class.
---@param name string
---@param on boolean
function Element:set_class(name, on) end

--- Whether it has a class.
---@param name string
---@return boolean
function Element:has_class(name) end

--- The value of an attribute; nil without one.
---@param name string
---@return string?
function Element:attribute(name) end

--- Sets an attribute; not an event one (on...).
---@param name string
---@param value string
function Element:set_attribute(name, value) end

--- Sets a style property.
---@param name string
---@param value string
function Element:set_property(name, value) end

--- Removes a property that set_property set.
---@param name string
function Element:remove_property(name) end

--- Its box in dp from the window's corner: left, top, width and height.
---@return number
---@return number
---@return number
---@return number
function Element:rect() end

--- The window's pixels in one dp, to put a box on whole pixels.
---@return number
function Element:pixel_ratio() end

--- How wide a text would be in its font, in letters' sizes (em).
---@param text string
---@return number
function Element:text_width(text) end

--- Gives it the focus.
function Element:focus() end

--- Whether it has the focus.
---@return boolean
function Element:has_focus() end

--- Presses it.
function Element:click() end

--- Scrolls a list back to the top.
function Element:scroll_to_top() end

---@class Event
---@field type string The event's type (a read-only field).
---@field wheel number How far the wheel turned, positive downward (a read-only field).
local Event = {}

--- Stops the event from bubbling up.
function Event:stop() end

story = {}

--- What the box waits for from the player: page (its confirmation), choice (an option) or "" (nothing).
---@return string
function story.input() end

---@class StoryTextbox
---@field open boolean
---@field kind string
---@field size { columns: integer, rows: integer }
---@field top boolean
---@field opening number
---@field origin? { x: number, y: number }
---@field prompt boolean
---@field input string
---@field page integer
---@field speaker { name: string, kind: string }
---@field rows { runs: { text: string, color: integer }[] }[]
---@field cursor_row integer
---@field cursor_columns integer

--- The box: open, kind, size (columns, rows), top, opening, origin, prompt, input, page, speaker (name, kind), rows (each with runs: text, color), cursor_row and cursor_columns.
---@return StoryTextbox
function story.textbox() end

---@class StoryChoice
---@field options { text: string, row: integer }[]
---@field cursor integer

--- The visible choice: options (text and row of each) and cursor (from 0); nil without a choice.
---@return StoryChoice?
function story.choice() end

--- Asks to confirm: the page goes on or the choice takes the cursor's option.
---@return boolean
---@return string?
function story.advance() end

--- Asks to pick an option of the choice, from 0.
---@param option integer
---@return boolean
---@return string?
function story.choose(option) end

--- Asks to cancel, like the cancel button.
---@return boolean
---@return string?
function story.cancel() end

dialog = {}

---@class DialogState
---@field text_key string
---@field file string
---@field question boolean
---@field start_on_yes boolean
---@field at_title boolean
---@field options { id: string, label_key: string, yes: boolean }[]

--- The dialog: text_key, file, question, start_on_yes, at_title and options.
---@return DialogState
function dialog.state() end

---@class DialogOptions
---@field id string
---@field label_key string
---@field yes boolean

--- Its options in order (id, label_key, yes): yes and no in a question, accept in a notice.
---@return DialogOptions[]
function dialog.options() end

--- Whether the dialog is shown, waiting for its answer.
---@return boolean
function dialog.is_open() end

--- Answers with one of its options, from 0.
---@param option integer
---@return boolean
---@return string?
function dialog.answer(option) end

--- Cancels: no to a question, accept to a notice.
---@return boolean
---@return string?
function dialog.cancel() end

naming = {}

--- Whether the naming box is shown, waiting for a name.
---@return boolean
function naming.is_open() end

---@class NamingState
---@field title_key string
---@field length integer
---@field letters string[]
---@field name string
---@field grid { rows: integer, columns: integer }
---@field cursor { row: integer, column: integer, button?: string }
---@field page { index: integer, count: integer, name_key: string }

--- The box: title_key, length, letters, name, grid (rows, columns), cursor (row, column, button) and page (index, count, name_key).
---@return NamingState
function naming.state() end

--- The letter of a grid cell, from 0; " " if it is empty.
---@param row integer
---@param column integer
---@return string
function naming.cell(row, column) end

--- Asks to type grid letters at the end of the name.
---@param letters string
---@return boolean
---@return string?
function naming.write(letters) end

--- Asks to remove the last letter.
---@return boolean
---@return string?
function naming.erase() end

--- Asks to accept the name; the game does not take an empty one.
---@return boolean
---@return string?
function naming.accept() end

clock = {}

---@class ClockNow
---@field year integer
---@field day integer
---@field hour integer
---@field minute integer
---@field night boolean
---@field phase string
---@field running boolean

--- The time: year, day, hour, minute, night, phase (morning, day, late, night) and running (whether the game's time runs).
---@return ClockNow
function clock.now() end

field = {}

--- How dark the map change's fade is, from 0 to 1.
---@return number
function field.fade() end

--- The text key of the map name shown on arrival, or nil.
---@return string?
function field.map_title() end

---@class FieldMinimap
---@field shown boolean
---@field covered boolean
---@field size string
---@field exit? string

--- The minimap: shown (the option and the field allow it), covered (a window covers it), size and exit (the text key of the place the way out beside the player leads to, once they have been there; nil otherwise).
---@return FieldMinimap
function field.minimap() end

--- Whether the field's status panels show (not in battles, events or menus).
---@return boolean
function field.panels_shown() end

---@class FieldPlayer
---@field x number
---@field y number

--- Where the player is in the window: x and y as a percentage.
---@return FieldPlayer
function field.player() end

---@class FieldShopJob
---@field tally integer
---@field goal integer
---@field better_pay integer
---@field customer integer
---@field customers integer
---@field top integer
---@field bonus integer
---@field bonus_icon string
---@field bonus_icon_rect string
---@field tier string
---@field improved boolean

--- The shop job's tally while it lasts (tally, goal, better_pay, customer, customers, top, bonus, bonus_icon, bonus_icon_rect, tier, improved), or nil.
---@return FieldShopJob?
function field.shop_job() end

---@class FieldDangers
---@field slot integer
---@field x number
---@field y number

--- The danger marks over the wild monsters that would crush the partner: slot, x and y (percentage); empty with the option off or the field stopped.
---@return FieldDangers[]
function field.dangers() end

---@class FieldFarmBubble
---@field x number
---@field y number
---@field icon string
---@field icon_rect string

--- The Meat bubble over the meat farmer: x and y (percentage), icon and icon_rect; nil while no harvest waits, the farmer is off the window, the field is stopped or the option is off.
---@return FieldFarmBubble?
function field.farm_bubble() end

partner = {}

---@class PartnerStatus
---@field meters { id: string, label_key: string, value: integer, min: integer, max: integer, two_tone: boolean, mood: string }[]
---@field pools { id: string, label_key: string, value: integer, max: integer }[]
---@field area? string

--- The bars (meters: id, label_key, value, min, max, two_tone, mood), the HP and MP (pools) and what it thinks of the map (area: liked, disliked or nil).
---@return PartnerStatus
function partner.status() end

---@class PartnerNeeds
---@field id string
---@field label_key string
---@field active boolean
---@field urgency integer

--- The needs in order: id, label_key, active and urgency (1 the most urgent; 0 if it does not have it).
---@return PartnerNeeds[]
function partner.needs() end

---@class PartnerAlerts
---@field id string
---@field label_key string
---@field active boolean
---@field icon string
---@field icon_rect string

--- The alerts in order (low_hp, low_mp, scold): id, label_key, active, icon and icon_rect.
---@return PartnerAlerts[]
function partner.alerts() end

---@class PartnerCare
---@field rows { need: string, filter: string, urgent: boolean, slot?: integer, item: string, item_count: integer }[]
---@field urgent boolean

--- The care menu's rows, the most urgent first: need, filter, urgent and the item it spends at once (slot, or nil, item and item_count); and urgent, whether any is.
---@return PartnerCare
function partner.care() end

---@class PartnerGauges
---@field id string
---@field label_key string
---@field value integer
---@field max integer
---@field fill integer
---@field active boolean

--- The need meters in order (hunger, toilet, tired): id, label_key, value, max, fill (percentage) and active.
---@return PartnerGauges[]
function partner.gauges() end

---@class PartnerBubble
---@field visible boolean
---@field x number
---@field y number
---@field evolving? integer

--- Where its head is in the window: visible, x, y (percentage) and evolving (the evolution bubble's box, or nil).
---@return PartnerBubble
function partner.bubble() end

---@class PartnerExtras
---@field care_mistakes integer
---@field battles integer
---@field lifetime_hours integer

--- Care mistakes, battles and hours lived; nil if the player has the status extras off.
---@return PartnerExtras?
function partner.extras() end

--- Asks to praise it.
---@return boolean
function partner.praise() end

--- Asks to scold it.
---@return boolean
function partner.scold() end

--- Asks to equip or remove the move of that slot of the species.
---@param slot integer
---@return boolean
---@return string?
function partner.toggle_technique(slot) end

bag = {}

--- The bag's slots.
---@return integer
function bag.count() end

--- The player's money.
---@return integer
function bag.money() end

--- A piece of data of a slot, or its default value.
---@param index integer
---@param name string
---@return any
function bag.field(index, name) end

---@class BagSlot
---@field empty boolean
---@field name string
---@field description string
---@field description_species string
---@field count integer
---@field dimmed boolean
---@field usable boolean
---@field discardable boolean
---@field item_color integer
---@field icon string
---@field icon_rect string
---@field favorite boolean
---@field care string

--- A slot: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite, care (the kinds of care it answers: food, hp, mp, medicine).
---@param index integer
---@return BagSlot
function bag.slot(index) end

---@class BagResult
---@field key string
---@field item string

--- The answer to the last action: key (the message's key) and item; nil before any.
---@return BagResult?
function bag.result() end

--- Asks to use the item of a slot.
---@param index integer
---@return boolean
---@return string?
function bag.use(index) end

--- Asks to drop the item of a slot.
---@param index integer
---@return boolean
---@return string?
function bag.drop(index) end

--- Asks to swap two slots.
---@param from integer
---@param to integer
---@return boolean
---@return string?
function bag.move(from, to) end

--- Asks to sort the bag in an order.
---@param order integer
---@return boolean
---@return string?
function bag.sort(order) end

player = {}

---@class PlayerProfile
---@field name string
---@field level? number
---@field bits? number
---@field seconds? number
---@field raised? number
---@field medals? number
---@field items table<integer, integer>
---@field cards table<integer, integer>

--- The player: name, level, bits, seconds, raised, medals, items, cards.
---@return PlayerProfile
function player.profile() end

---@class PlayerMedals
---@field held boolean
---@field name_key string

--- The medals the game publishes (not a fixed number): held and name_key.
---@return PlayerMedals[]
function player.medals() end

---@class PlayerTools
---@field id string
---@field owned boolean
---@field sprite string
---@field icon string
---@field icon_rect string
---@field gauge string
---@field gauge_full boolean

--- The player page's tool slots in order: id, owned, sprite, icon, icon_rect, gauge, gauge_full.
---@return PlayerTools[]
function player.tools() end

---@class PlayerCity
---@field recruited string
---@field species string
---@field total integer
---@field prosperity integer

--- The city: recruited, total and prosperity.
---@return PlayerCity
function player.city() end

options = {}

---@class OptionsList
---@field name string
---@field kind string
---@field label_key string
---@field help_key string
---@field help_prompt? string
---@field tab string
---@field default any
---@field original? any
---@field values? string[]
---@field texts? string
---@field min? integer
---@field max? integer
---@field classic? any
---@field retail? any

--- The options page's options in order, or with `developer` the ones that only the hidden developer menu lists: name, kind (toggle, list, range), label_key, help_key, help_prompt (the action whose control `{key}` in the help names), tab, default, original, values, texts, min, max, and classic and retail (what each style gives an option of the style group).
---@param menu string?
---@return OptionsList[]
function options.list(menu) end

--- An option's value now (or its default value); nil if it does not exist.
---@param name string
---@return any
function options.get(name) end

--- The value an option (its name, or one of options.list()) takes for a published value, by its rules as options.list() gives them (min and max, values, or on and off): a number rounded and kept from min to max, one of its values, or true or false; its default for any other value.
---@param option table|string
---@param value any
---@return any
function options.value_of(option, value) end

--- Asks to give an option a value; checks the type and the values it accepts, and refuses an option the game fixes.
---@param name string
---@param value any
---@return boolean
---@return string?
function options.set(name, value) end

--- The name key of the game variant (the game mode) of the game being played; nil at the title.
---@return string?
function options.variant() end

--- Whether the game being played fixes the option at one value (Classic Enhanced fixes those that change the rules); set refuses it while the game lasts.
---@param name string
---@return boolean
function options.locked(name) end

--- Whether the option is fixed at the co-op host's value: the ones that change the game, while a guest plays in the host's world.
---@param name string
---@return boolean
function options.follows_host(name) end

--- Whether the content the option switches is installed: false for card packs without the card game, for one. The page leaves its row out.
---@param name string
---@return boolean
function options.available(name) end

--- The style the options of the style group add up to: classic or retail when every one that is installed and free is on that side, custom otherwise. It is worked out each time, never saved.
---@return string
function options.style() end

--- Asks to put every option of the style group on one side, classic or retail; those the game fixes stay as they are.
---@param style string
---@return boolean
---@return string?
function options.set_style(style) end

battle = {}

---@class BattleState
---@field phase string
---@field active boolean
---@field fast boolean
---@field frame_seconds number
---@field bag { available: boolean, open: boolean, item_in_flight: boolean }
---@field revive_seconds? integer
---@field match_seconds? integer
---@field cup boolean
---@field helper boolean

--- The battle: phase, active, fast, frame_seconds, bag (available, open, item_in_flight), revive_seconds and match_seconds (or nil), cup (a cup battle) and helper (a co-op guest whose partner is not in the fight: no orders, its finisher key cheers).
---@return BattleState
function battle.state() end

---@class BattleFighters
---@field name_key string
---@field status_key string
---@field hp integer
---@field max_hp integer
---@field mp integer
---@field max_mp integer
---@field fainted boolean
---@field hp_bar boolean
---@field id integer
---@field tag string
---@field targeted boolean
---@field queued boolean
---@field revive_seconds? integer

--- The fighters, the partner first: name_key, status_key, hp, max_hp, mp, max_mp, fainted, hp_bar, id, tag, targeted and queued.
---@return BattleFighters[]
function battle.fighters() end

---@class BattleAllies
---@field name_key string
---@field status_key string
---@field hp integer
---@field max_hp integer
---@field mp integer
---@field max_mp integer
---@field fainted boolean
---@field hp_bar boolean
---@field id integer
---@field tag string
---@field targeted boolean
---@field queued boolean
---@field revive_seconds? integer
---@field order_key string
---@field throw_target boolean

--- The other players' partners fighting beside this player's in a co-op battle (empty otherwise): name_key, status_key, hp, max_hp, mp, max_mp, fainted and revive_seconds (a fallen ally's countdown, or nil).
---@return BattleAllies[]
function battle.allies() end

---@class BattleCommands
---@field command integer
---@field label_key string
---@field icon string
---@field available boolean
---@field current boolean
---@field mp_cost integer
---@field problem_key string
---@field area string
---@field friendly_fire boolean
---@field icon_image string

--- The command strip, the finisher first: command, label_key, icon, available, current, mp_cost, problem_key (folder battle: why the move cannot be ordered now, or ""), area and friendly_fire (folder battle: the technique's area, "" for one target, and whether it hits allies), icon_image (a pack's added specialty's icon, or "").
---@return BattleCommands[]
function battle.commands() end

---@class BattleFinisher
---@field progress integer
---@field goal integer
---@field ready boolean
---@field charging boolean
---@field charge integer
---@field gauge? { x: number, y: number }

--- The finisher: progress, goal, ready, charging (the aura), charge (as a percentage) and gauge (the charge gauge's top-left corner over the partner: x, y as percentages, or nil).
---@return BattleFinisher
function battle.finisher() end

---@class BattleFolder
---@field active boolean
---@field move_key string
---@field phase string
---@field phase_percent integer
---@field committed boolean
---@field active_target_key string
---@field active_tag string
---@field queue string[]
---@field queue_targets string[]
---@field queue_tags string[]
---@field stance string
---@field broken_seconds integer
---@field stance_delay_seconds integer
---@field target_tag string
---@field bar integer
---@field bar_max integer
---@field broken boolean
---@field target_key string
---@field notice? { key: string, move_key: string, reason_key: string, by_key: string }

--- The folder battle's order panel: active, move_key, phase, phase_percent, committed, active_target_key, active_tag, queue (move keys), queue_targets (their foes' name keys), queue_tags, target_key, target_tag, stance, bar, bar_max, broken, broken_seconds, stance_delay_seconds and notice (an order that just ended other than done: key, move_key, reason_key, by_key; or nil).
---@return BattleFolder
function battle.folder() end

---@class BattleStrip
---@field top integer
---@field bottom integer
---@field blink boolean
---@field hp_x? number
---@field mp_x? number

--- Where the strip and the partner's bars are when entering and leaving: top, bottom, blink, hp_x and mp_x (or nil).
---@return BattleStrip
function battle.strip() end

---@class BattleIntro
---@field step string
---@field anger { shown: boolean, x: number, y: number }[]
---@field flee { shown: boolean, x: number, y: number }[]
---@field anger_scale integer
---@field flash integer
---@field pieces { key: string, x: number, y: number, width: number, height: number, texture: number, trail: number, left: number }[]

--- The opening: step, anger (3 marks), flee (8), anger_scale, flash and pieces (the banner's pieces, with key).
---@return BattleIntro
function battle.intro() end

---@class BattleNumbers
---@field x number
---@field y number
---@field dx number
---@field dy number
---@field value integer
---@field kind string
---@field icon? string
---@field advantage integer

--- The numbers over the fighters: x, y (percentage), dx, dy, value, kind (damage, gain, poison), icon and advantage (2 and 1 an advantage, -1 and -2 a disadvantage, 0 none or with damage_arrows off).
---@return BattleNumbers[]
function battle.numbers() end

---@class BattleHpBars
---@field always boolean
---@field bars { enemy: integer, x: number, y: number, left: number, top: number, fill: number, red: number, green: number, hp: number }[]

--- The enemies' health bars: always and bars (enemy, x, y, left, top, fill, red, green, hp).
---@return BattleHpBars
function battle.hp_bars() end

---@class BattleMarkers
---@field fighter integer
---@field x number
---@field y number

--- The 1P and COM markers: fighter (0 the partner, 1 the rival), x and y (percentage).
---@return BattleMarkers[]
function battle.markers() end

---@class BattleStunSigns
---@field left number
---@field top number
---@field width number
---@field height number

--- The stun signs over the fighters: left, top, width and height (percentage).
---@return BattleStunSigns[]
function battle.stun_signs() end

---@class BattleDeathCountdown
---@field x number
---@field y number
---@field digit number
---@field digit_scale number
---@field badge_scale number
---@field turn number
---@field palette number

--- The countdown over the fainted partner (x, y, digit, digit_scale, badge_scale, turn, palette), or nil.
---@return BattleDeathCountdown?
function battle.death_countdown() end

---@class BattleShout
---@field text_key string
---@field x number
---@field y number
---@field node_x integer
---@field node_y integer
---@field line integer
---@field hop integer
---@field scale number

--- The player's shout (text_key, x, y, node_x, node_y, line, hop, scale), or nil.
---@return BattleShout?
function battle.shout() end

---@class BattleResult
---@field outcome_key string
---@field lines { parts: string[], name_key: string, subject_key: string, amount: integer }[]
---@field stats { value: integer, max: integer, gain: integer }[]
---@field bits integer
---@field money integer
---@field count_delay_frames integer
---@field wait_frames integer

--- The end box: outcome_key, lines (parts, name_key, subject_key, amount), stats (value, max, gain), bits, money, count_delay_frames and wait_frames.
---@return BattleResult
function battle.result() end

---@class BattleMatch
---@field shown boolean
---@field name string
---@field name_y number
---@field stats boolean
---@field counted boolean
---@field stat { label: string, value: number, width: number }[]
---@field time_up boolean
---@field time_up_label string
---@field box boolean
---@field partner string
---@field rival string
---@field damage_label string
---@field dealt number
---@field taken number
---@field wipe integer[]

--- What a cup battle shows on top: shown, name, name_y, stats, counted, stat, time_up, time_up_label, box, partner, rival, damage_label, dealt, taken and wipe.
---@return BattleMatch
function battle.match() end

--- Asks the partner to follow a command of the strip (its command); only in the fight phase, or a stance in a Folder battle's opening.
---@param command integer
---@return boolean
---@return string?
function battle.command(command) end

--- A press of the finisher's charge; only in the fight phase.
---@return boolean
---@return string?
function battle.charge() end

--- Asks to open the bag over the battle (the partner_menu screen); only in the fight phase.
---@return boolean
---@return string?
function battle.open_bag() end

--- Asks to close the bag and return to the battle.
---@return boolean
---@return string?
function battle.close_bag() end

--- The end box has finished: the battle closes; only in the end phase.
---@return boolean
---@return string?
function battle.close() end

--- A point or a bit counted in the end box (its sound); only in the end phase.
---@return boolean
---@return string?
function battle.end_count() end

--- All the bits in (the sound that ends the count); only in the end phase.
---@return boolean
---@return string?
function battle.end_counted() end

versus = {}

---@class VersusState
---@field view string
---@field cursor integer
---@field battles integer
---@field round integer
---@field clock integer
---@field side integer
---@field wins integer[]
---@field stalled boolean
---@field leave_asked boolean
---@field blink boolean
---@field arena? string

--- The view, the cursor, the series' battles and, in a battle: round, clock, side (the player's side), wins, stalled, leave_asked, blink and arena (what the arena shows, or nil without one).
---@return VersusState
function versus.state() end

---@class VersusSetup
---@field series integer
---@field series_count integer
---@field arena integer
---@field arena_row integer
---@field arenas integer

--- The host's setup: series and series_count, arena, arena_row and arenas.
---@return VersusSetup
function versus.setup() end

---@class VersusConnection
---@field stage string
---@field code string

--- The connection: stage (creating, waiting, connecting) and code (the room code).
---@return VersusConnection
function versus.connection() end

---@class VersusEntry
---@field typed string
---@field bad boolean

--- The code typed (typed) and whether the last one was not valid (bad).
---@return VersusEntry
function versus.entry() end

---@class VersusSaves
---@field player string
---@field nickname string
---@field partners integer
---@field usable boolean

--- The saves: player, nickname, partners and usable.
---@return VersusSaves[]
function versus.saves() end

---@class VersusLineup
---@field partners { name: string, species_key: string, stats: string, picked: boolean }[]
---@field picks string[]

--- The partners (name, species_key, stats, picked) and the chosen ones (picks, their names).
---@return VersusLineup
function versus.lineup() end

---@class VersusFighters
---@field hp integer
---@field max_hp integer
---@field mp integer
---@field max_mp integer
---@field segments integer
---@field finisher_ready boolean
---@field hover integer
---@field icons string[]
---@field icon_images string[]
---@field command_key string

--- The two sides, the host first: hp, max_hp, mp, max_mp, segments, finisher_ready, hover, icons (the strip), icon_images (an added specialty's image per icon, or "") and command_key (the command pointed at).
---@return VersusFighters[]
function versus.fighters() end

---@class VersusLog
---@field key string
---@field who string
---@field what_key string
---@field amount integer

--- What has happened, the latest last: key, who, what_key and amount.
---@return VersusLog[]
function versus.log() end

---@class VersusResults
---@field rounds string[]
---@field winner string

--- The battles played (rounds: won, lost, draw) and the series' winner (winner).
---@return VersusResults
function versus.results() end

---@class VersusScore
---@field round integer
---@field offset integer
---@field flash boolean
---@field black number
---@field results string[]
---@field sides { wins: integer, losses: integer, faces: integer[] }[]

--- The score screen: round, offset, flash, black, results and sides (wins, losses, faces).
---@return VersusScore
function versus.score() end

---@class VersusError
---@field key string
---@field detail string
---@field species string

--- Why it stopped: key (text key), detail and species (the name of the installed species it is about, or empty).
---@return VersusError
function versus.error() end

--- A step in the view: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next or finisher (the finisher, with its meter full).
---@param step string
---@return boolean
---@return string?
function versus.step(step) end

--- Goes to a row of the view (or to a command of the player's strip) and confirms it.
---@param row integer
---@return boolean
---@return string?
function versus.pick(row) end

online = {}

---@class OnlineState
---@field open boolean
---@field sample boolean
---@field sample_offered boolean
---@field field string
---@field filter string
---@field code string
---@field code_length integer
---@field quick string
---@field notice string
---@field notice_key string
---@field can_retry boolean

--- The screens' state: open, sample, sample_offered, field, filter, code, code_length, quick, notice, notice_key and can_retry.
---@return OnlineState
function online.state() end

---@class OnlineProfile
---@field name string
---@field named boolean
---@field icon string
---@field wins integer
---@field losses integer
---@field draft string
---@field relay_only boolean

--- The player's online profile: name, named, icon, wins, losses, draft and relay_only.
---@return OnlineProfile
function online.profile() end

---@class OnlineIcons
---@field id string
---@field label_key string

--- The icons a profile can pick: id and label_key.
---@return OnlineIcons[]
function online.icons() end

---@class OnlineList
---@field state string
---@field error string
---@field error_key string
---@field total integer
---@field rooms { id: string, code: string, name: string, message: string, host_name: string, state: string, mode: string, mode_key: string, players: integer, capacity: integer, ping: number, ping_level: integer, full: boolean, in_progress: boolean, joinable: boolean }[]

--- The room list: state, error, error_key, total and the rooms matching the filter (id, code, name, message, host_name, state, mode, mode_key, players, capacity, ping, ping_level, full, in_progress, joinable).
---@return OnlineList
function online.list() end

---@class OnlineModes
---@field id string
---@field label_key string
---@field description_key string
---@field short_key string
---@field available boolean
---@field selected boolean

--- The game modes: id, label_key, description_key, short_key, available and selected.
---@return OnlineModes[]
function online.modes() end

---@class OnlineRoom
---@field code string
---@field name string
---@field host boolean
---@field listed boolean
---@field phase string
---@field phase_key string
---@field mode string
---@field mode_key string
---@field capacity integer
---@field error string
---@field error_key string
---@field detail string
---@field species string
---@field start_anyway boolean
---@field start_key string
---@field can_start boolean
---@field can_ready boolean
---@field ready boolean
---@field in_progress boolean
---@field open_to_join boolean
---@field coop_difficulty string
---@field coop_difficulty_key? string
---@field coop_roam string
---@field coop_roam_key? string
---@field members { name: string, icon: string, host: boolean, ready: boolean, local: boolean, arriving: boolean }[]

--- The room the player is in, or nil: code, name, host, listed, phase, phase_key, mode, mode_key, capacity, error, error_key, detail, species, start_anyway, start_key, can_start, can_ready, ready, in_progress, open_to_join, coop_difficulty, coop_difficulty_key, coop_roam, coop_roam_key and members (name, icon, host, ready, local).
---@return OnlineRoom?
function online.room() end

--- The text key of an error code; unknown codes give online.error.unknown.
---@param code string?
---@return string
function online.error_key(code) end

--- The text key of a notice code.
---@param code string?
---@return string
function online.notice_key(code) end

--- The rooms screens opened.
---@return boolean
function online.open() end

--- The rooms screens closed.
---@return boolean
function online.close() end

--- Asks for the list again.
---@return boolean
function online.refresh() end

--- The text field that takes the keyboard: filter, code, name or nil.
---@param field string?
---@return boolean
---@return string?
function online.edit(field) end

--- Replaces the room search's text.
---@param value string
---@return boolean
---@return string?
function online.set_filter(value) end

--- Replaces the code field's text.
---@param value string
---@return boolean
---@return string?
function online.set_code(value) end

--- Opens a room: public (listed) or private (by code only).
---@param public boolean
---@return boolean
---@return string?
function online.host(public) end

--- Joins a listed room.
---@param room_id string
---@return boolean
---@return string?
function online.join(room_id) end

--- Joins a room by a code, or by the typed one.
---@param code string?
---@return boolean
---@return string?
function online.join_by_code(code) end

--- Joins the first open playable room, or answers quick = none.
---@return boolean
function online.quick_match() end

--- The host picks the room's mode.
---@param id string
---@return boolean
---@return string?
function online.set_mode(id) end

--- The guest marks itself ready or not.
---@param ready boolean
---@return boolean
---@return string?
function online.set_ready(ready) end

--- The host starts the game.
---@return boolean
function online.start() end

--- The host says whether its game, once under way, takes new players or only guests coming back.
---@param open boolean
---@return boolean
---@return string?
function online.set_open_to_join(open) end

--- The host sets the room's roam before its game starts: together or free.
---@param roam string
---@return boolean
---@return string?
function online.set_coop_roam(roam) end

--- Leaves the room.
---@return boolean
function online.leave() end

--- Replaces the name being typed on the profile screen.
---@param value string
---@return boolean
---@return string?
function online.set_name_draft(value) end

--- Keeps the typed name as the profile's.
---@return boolean
function online.save_name() end

--- Changes the profile's icon.
---@param id string
---@return boolean
---@return string?
function online.set_icon(id) end

--- Connects the next rooms through the server's relay only, or directly when possible.
---@param on boolean
---@return boolean
---@return string?
function online.set_relay_only(on) end

--- Asks again for the room last asked for, after a failure.
---@return boolean
function online.retry() end

--- Clears the notice, the quick match's answer and a closed room.
---@return boolean
function online.dismiss() end

--- Switches to the sample rooms and back.
---@param on boolean
---@return boolean
---@return string?
function online.set_sample(on) end

carer = {}

---@class CarerState
---@field kit boolean
---@field prompt string
---@field prompt_x number
---@field prompt_y number
---@field hint string
---@field hint_x number
---@field hint_y number
---@field hint_angle integer
---@field bag integer
---@field capacity integer
---@field score integer
---@field level integer
---@field level_key string
---@field level_from integer
---@field next integer
---@field progress integer
---@field title boolean
---@field popup integer
---@field popup_revision integer
---@field streak integer
---@field streak_next integer

--- The score, the level and the bag, or nil while the poop cleanup is off: kit, prompt, prompt_x, prompt_y, hint, hint_x, hint_y, hint_angle, bag, capacity, score, level, level_key, level_from, next, progress, title, popup, popup_revision, streak and streak_next (-1 past the last streak prize).
---@return CarerState?
function carer.state() end

---@class CarerNextReward
---@field items { name_key: string, count: integer }[]
---@field gifts integer
---@field bits integer
---@field happiness integer
---@field level_key string
---@field from integer
---@field bag_size integer
---@field title boolean

--- The next level's prize, or nil at the top level: level_key, from, items (name_key and count each), gifts, bits, happiness, bag_size and title.
---@return CarerNextReward?
function carer.next_reward() end

---@class CarerNotice
---@field key string
---@field name_key string
---@field thing_key string
---@field number integer

--- The notice shown now, or nil: key, name_key, thing_key and number.
---@return CarerNotice?
function carer.notice() end

---@class CarerAchievements
---@field id string
---@field name_key string
---@field description_key string
---@field held boolean
---@field partner boolean
---@field progress? integer
---@field goal? integer
---@field reward? { items: { name_key: string, count: integer }[], gifts: integer, bits: integer, happiness: integer }

--- The achievements in order: id, name_key, description_key, held, partner, progress and goal (nil for one without a counter), and reward (items, gifts, bits and happiness; nil without one).
---@return CarerAchievements[]
function carer.achievements() end

---@class CarerLegacy
---@field species_key string
---@field life integer
---@field id string
---@field name_key string

--- The achievements earlier partners kept: species_key, life, id and name_key.
---@return CarerLegacy[]
function carer.legacy() end

weather = {}

---@class WeatherBattle
---@field kind string
---@field up string[]
---@field down string[]

--- The field's weather in the battle under way: kind (empty without weather), up and down (the name keys of the specialties it favours and hinders).
---@return WeatherBattle
function weather.battle() end

---@alias UiEventName string
---| "story.changed" The box changed: it opened, grew, another page, the cursor.
---| "story.text" A new page appears.
---| "story.input" The box started or stopped waiting for the player.
---| "dialog.changed" The game set the text of a dialog.
---| "naming.changed" The name, the cursor or the grid changed.
---| "clock.changed" The field state changed, the time included.
---| "field.fade" The fade changed.
---| "field.map_title" The map name shown changed.
---| "field.minimap" Whether the minimap can be seen, whether something covers it, or the way out beside the player, changed.
---| "field.shop_job" The shop job changed.
---| "field.danger" The danger marks changed.
---| "field.farm" The farm bubble changed.
---| "partner.changed" Something about the partner changed; name says which setting.
---| "partner.bubble_moved" Its head moved in the window.
---| "bag.changed" The bag changed.
---| "bag.result" The game answered a bag action.
---| "options.changed" An option changed; name says which and value its value.
---| "battle.started" A battle starts (battle.active becomes true).
---| "battle.ended" A battle ends, after the end box closes (battle.active becomes false).
---| "battle.phase" The phase changed; value says which.
---| "battle.changed" The fighters, the strip, the finisher, the bag or the counts changed.
---| "battle.speed" The battle switched to fast or to normal speed.
---| "battle.strip_moved" The strip or the partner's bars moved, or the icon under the cursor blinked.
---| "battle.intro" The opening changed.
---| "battle.numbers" The numbers over the fighters changed.
---| "battle.overlays" The enemies' health bars, the 1P and COM markers or the fainted partner's countdown changed.
---| "battle.shout" The player's shout changed.
---| "battle.match" What a cup battle shows on top changed.
---| "versus.changed" The versus changed.
---| "online.changed" The list, the room or the screens' state changed.
---| "carer.changed" The score, the bag or the achievements changed.
---| "carer.notice" A new notice is shown.
