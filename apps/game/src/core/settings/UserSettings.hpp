#pragma once

#include <CoreError.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>

namespace dwe::app {

// The language, the text's look, the UI's skin, addon and scale, and how the player walks and
// names.
struct UiSettings {
  // The language of the texts ("en", "es"); the system's when not chosen yet.
  std::optional<std::string> language = std::nullopt;
  // The font of "original look" text (text_font: modern, original); the packs' default when not
  // chosen yet.
  std::optional<std::string> textFont = std::nullopt;
  // The skin of the UI (ui_skin: the id of a skin the packs offer); the packs' default when not
  // chosen yet.
  std::optional<std::string> uiSkin = std::nullopt;
  // The UI addon on (ui_addon: the id of a whole UI under ui/addons, default for the game's own);
  // the game's own when not chosen yet (docs/modding/ui-addons.md).
  std::optional<std::string> uiAddon = std::nullopt;
  // Whether the UI plugins are on (ui_plugins: true, false); on when not chosen yet.
  std::optional<bool> uiPlugins = std::nullopt;
  // The UI's scale, a display row of the options page (ui_scale: a factor, 1 the default size,
  // kept within ui::Ui's range; display_settings.hpp); 1 when not chosen yet.
  std::optional<float> uiScale = std::nullopt;
  // Translated signs (translated_signs: true, false): the signs painted in the maps are written in
  // the player's language; on when not chosen yet.
  std::optional<bool> translatedSigns = std::nullopt;
  // What walks the player in the field (walk_control: keys, mouse; walk_control.hpp): the keyboard
  // and the pad, or the mouse, never both; the keys when not chosen yet.
  std::optional<std::string> walkControl = std::nullopt;
  // Long names (long_names: true, false): the naming box takes names of up to LongNameLength
  // letters (flow/options/NamingBox.hpp) instead of the ruleset's six; on when not chosen yet.
  std::optional<bool> longNames = std::nullopt;
  // Optional partner name (optional_partner_name: true, false): the naming box takes no name for
  // the partner, which then keeps its species' name as it evolves; on when not chosen yet.
  std::optional<bool> optionalPartnerName = std::nullopt;
  // Space after names (name_spacing: true, false; story_text_rows.hpp): a name a text inserts gets
  // a space when the original's text runs it into the next word; on when not chosen yet.
  std::optional<bool> nameSpacing = std::nullopt;
  // Reduce flashes (reduce_flashes: true, false; off by default): the lightning and the
  // techniques' whole-screen flashes are drawn soft and dim (PlayChoices).
  std::optional<bool> reduceFlashes = std::nullopt;
  // Reduced motion (reduced_motion: true, false; off by default): the screens' decorative motion
  // stands still.
  std::optional<bool> reducedMotion = std::nullopt;
  // The need bubble's style (need_bubble_style: classic, tidy_pill, balloon_chips, thought_cloud;
  // NeedBubbleOptions.hpp); balloon_chips when not chosen yet.
  std::optional<std::string> needBubbleStyle = std::nullopt;
  // How the duel's cards move (card_motion: normal, fast, off; CardMotionOptions.hpp); normal when
  // not chosen yet.
  std::optional<std::string> cardMotion = std::nullopt;
  // The island notebook's design (notebook_style: book, board, map; NotebookStyleOptions.hpp); book
  // when not chosen yet.
  std::optional<std::string> notebookStyle = std::nullopt;
  // Whether this player has already been offered How to play (CardDuelScreen).
  std::optional<bool> cardGuideShown = std::nullopt;
  // The drawings of the maps and of the item icons (map_art, item_art: classic, retail;
  // StyleOptions.hpp); the renewed ones when not chosen yet.
  std::optional<std::string> mapArt = std::nullopt;
  std::optional<std::string> itemArt = std::nullopt;
  // Island sounds (island_nature: true, false; NatureAmbience::setIslandMaps): the original's maps
  // have nature sound too; on when not chosen yet.
  std::optional<bool> islandNature = std::nullopt;
};

// What the field's HUD and the menus show beyond the original: the minimap and its marks, the need
// meters, the alerts and the extra pages.
struct HudSettings {
  // Whether the HUD shows the minimap (minimap: auto, on, off); auto when not chosen yet.
  std::optional<std::string> minimap = std::nullopt;
  // The minimap's size (minimap_size: small, medium, large; display_settings.hpp); medium when not
  // chosen yet.
  std::optional<std::string> minimapSize = std::nullopt;
  // The save indicator (save_notice: true, false): a small figure and "Saving" in a corner while
  // the game saves; on when not chosen yet.
  std::optional<bool> saveNotice = std::nullopt;
  // The time in digits (digital_time: true, false): a small box with the game time as HH:MM under
  // the field HUD's dial clock; on when not chosen yet.
  std::optional<bool> digitalTime = std::nullopt;
  // The evolution requirements on the chart (evolution_requirements: true, false); on when not
  // chosen yet.
  std::optional<bool> evolutionRequirements = std::nullopt;
  // The status page's extras (status_extras: true, false): the partner's tiredness bar and its care
  // mistakes, which the original keeps hidden; on when not chosen yet.
  std::optional<bool> statusExtras = std::nullopt;
  // The canonical stages (canonical_stages: true, false): the chart names the stages as the series
  // does (Digi-Egg to Ultra) and draws a Mega box; off when not chosen yet.
  std::optional<bool> canonicalStages = std::nullopt;
  // The shop job's progress bar (shop_job_bar: true, false; ShopJobBar.hpp): the canyon shop's
  // tally against the join while its job runs; on when not chosen yet.
  std::optional<bool> shopJobBar = std::nullopt;
  // The need bubble with several needs at once (need_bubble_stack: true, false; ui/hud): up to
  // five of the partner's needs side by side in one balloon, the one that does harm soonest first,
  // instead of the original's two taking turns; on when not chosen yet.
  std::optional<bool> needBubbleStack = std::nullopt;
  // The need meters on the field (need_meters: true, false; ui/hud): hunger, the toilet and
  // tiredness as bars that fill as each need nears; on when not chosen yet.
  std::optional<bool> needMeters = std::nullopt;
  // The danger alert (danger_alert: true, false; danger_alert.hpp): a mark over each wild monster
  // on the field that would crush the partner; on when not chosen yet.
  std::optional<bool> dangerAlert = std::nullopt;
  // Whether M opens the island map (world_map: true, false; world_map.hpp); on when not chosen.
  std::optional<bool> worldMap = std::nullopt;
  // The enemies on the minimap (minimap_enemies: true, false; minimap_enemies.hpp): a dot for each
  // NPC on the map that can start a battle; on when not chosen yet.
  std::optional<bool> minimapEnemies = std::nullopt;
  // The items on the minimap (minimap_items: true, false; minimap_items.hpp): a mark for each item
  // lying on the map's ground; on when not chosen yet.
  std::optional<bool> minimapItems = std::nullopt;
  // Enemy life bars (enemy_hp_bars: true, false; BattleScreen::setEnemyHpBars): a bar over every
  // enemy still standing in every fight, cups too, instead of the original's (a while after a wild
  // enemy is hit, never in a cup); off when not chosen yet.
  std::optional<bool> enemyHpBars = std::nullopt;
  // The evolution timer info (evolution_timer_info: true, false): the hours left to the evolution
  // check and the short-life warning on the partner page, the requirements and the field; on when
  // not chosen yet.
  std::optional<bool> evolutionTimerInfo = std::nullopt;
  // Shop extras (shop_extras: true, false; the shop document reads it): the focused item's
  // description under a shop's list, the bag's count of each item and the money a trade leaves; on
  // when not chosen yet.
  std::optional<bool> shopExtras = std::nullopt;
  // Remember the chart's place (remember_chart_place: true, false; the pause menu reads it): the
  // chart opens on its last tab, page and cursor, and its requirements card again; on when not
  // chosen yet.
  std::optional<bool> rememberChartPlace = std::nullopt;
  // Animated icons (animated_icons: true, false; the pause menu reads it): the chart's and the
  // City's icons show their two idle frames; on when not chosen yet.
  std::optional<bool> animatedIcons = std::nullopt;
  // Favourite food (favorite_food: true, false; the partner menu and the shop read it): the status
  // page names the partner's favourite food and the item lists mark it; on when not chosen yet.
  std::optional<bool> favoriteFood = std::nullopt;
};

// The quality of life options (docs/guides/quality-of-life.md): shortcuts to what the game
// already knows, each on when not chosen yet.
struct QualityOfLifeSettings {
  // The care menu (care_menu: true, false; care/field/CareMenu.hpp): the C key's list of the
  // partner's needs and the HUD's badge when one is urgent; on when not chosen yet.
  std::optional<bool> careMenu = std::nullopt;
  // The care bubbles (care_bubbles: true, false; ui/hud): low HP, low MP and a scold that would
  // count join the partner's need bubble; on when not chosen yet.
  std::optional<bool> careBubbles = std::nullopt;
  // Sprint (sprint: true, false; player_commands.hpp): holding `sprint` runs faster; on when not
  // chosen yet.
  std::optional<bool> sprint = std::nullopt;
  // The battle bag's filter (battle_bag_filter: true, false; ui/partner_menu): the bag in a fight
  // lists only the items a fight can use; on when not chosen yet.
  std::optional<bool> battleBagFilter = std::nullopt;
  // The partner's HP and MP under the field menu (menu_vitals: true, false; ui/pause_menu); on when
  // not chosen yet.
  std::optional<bool> menuVitals = std::nullopt;
  // The farm bubble (farm_bubble: true, false; care/field/FarmBubble.hpp): Meat over the farmer
  // while a harvest waits; on when not chosen yet.
  std::optional<bool> farmBubble = std::nullopt;
  // The damage arrows beside a hit's number in battle (damage_arrows: true, false; ui/battle); on
  // when not chosen yet.
  std::optional<bool> damageArrows = std::nullopt;
};

// The window and the field's drawing.
struct GraphicsSettings {
  // The display rows of the options page (display_settings.hpp): the window mode (fullscreen:
  // true, false; a window when not chosen yet) and vsync (vsync: true, false; on when not chosen
  // yet). The command line's --fullscreen and --no-vsync win for their run.
  std::optional<bool> fullscreen = std::nullopt;
  std::optional<bool> vsync = std::nullopt;
  // Smooth motion (smooth_motion: true, false): the characters and the camera are drawn gliding
  // between the original's 20 Hz frames; on when not chosen yet.
  std::optional<bool> smoothMotion = std::nullopt;
  // 3D characters (model_characters: true, false): the characters some maps draw as sprites are
  // drawn as their species' models; on when not chosen yet.
  std::optional<bool> modelCharacters = std::nullopt;
  // The chibi style (chibi_style: off, external; an old all reads as external; chibi_style.hpp):
  // whether models from elsewhere that are not chibi are drawn with the original's proportions.
  std::optional<std::string> chibiStyle = std::nullopt;
  // The characters' shadows (shadows: off, round, sun; GraphicsOptions.hpp): none, the original's
  // round ones, or those with a soft one cast by the sun; sun when not chosen.
  std::optional<std::string> shadows = std::nullopt;
  // Enhanced lighting (enhanced_lighting: true, false): the time of day's tint and the maps' point
  // lights over the field; on when not chosen.
  std::optional<bool> enhancedLighting = std::nullopt;
  // Vivid colours (vivid_colors: true, false): vibrance, a gentle contrast and a soft bloom over
  // the field; on when not chosen.
  std::optional<bool> vividColors = std::nullopt;
  // HD scenery's quality (scenery_quality: smooth, upscaled), antialiasing (antialiasing: true,
  // false) and the models' textures (texture_filter: nearest, smooth, upscaled); the best when not
  // chosen (GraphicsOptions.hpp).
  std::optional<std::string> sceneryQuality = std::nullopt;
  std::optional<bool> antialiasing = std::nullopt;
  std::optional<std::string> textureFilter = std::nullopt;
  std::optional<std::string> renderScale = std::nullopt;
  std::optional<std::string> frameLimit = std::nullopt;
  std::optional<bool> autoQuality = std::nullopt;
  // Whether the field shows the weather (weather: true, false; game::weather, an engine
  // improvement); on when not chosen.
  std::optional<bool> weather = std::nullopt;
  bool weatherDefault = true;
  // Whether the field shows the seasons (seasons: true, false; game::weather, an engine
  // improvement); on when not chosen.
  std::optional<bool> seasons = std::nullopt;
  // HD scenery (hd_scenery: true, false; hd_scenery_setting.hpp): the field's background and depth
  // layers drawn smooth at the window's resolution instead of the original's pixels; on when not
  // chosen yet.
  std::optional<bool> hdScenery = std::nullopt;
  // Widescreen pictures (widescreen_pictures: true, false; the title's documents read it, and
  // MovieScreen::setFillWindow): the title's pictures and the movies fill the window; on when not
  // chosen yet.
  std::optional<bool> widescreenPictures = std::nullopt;
};

// How the maps drawn in layers look (living_maps, camera_depth: true, false; MapLayersOptions.hpp):
// their pieces and water move, their planes slide apart with the camera; on when not chosen yet.
struct MapSettings {
  std::optional<bool> livingMaps = std::nullopt;
  std::optional<bool> cameraDepth = std::nullopt;
  // Whether their water flows while livingMaps is not chosen (software_mode.hpp); never saved.
  bool flowDefault = true;
  // Whether the device has little memory for their pictures (DeviceMemory.hpp); never saved.
  bool shortOfMemory = false;
};

// The card duel's table.
struct CardTableSettings {
  // Its two creatures: live, or still as painted (card_figures); live when not chosen yet.
  std::optional<std::string> figures = std::nullopt;
};

// The volumes and how the music and the effects play.
struct SoundSettings {
  // Continuous music (continuous_music: true, false; session::SessionMusic::setContinuousMusic): a
  // map whose song is the one playing lets it go on instead of playing it again from its start; on
  // when not chosen yet.
  std::optional<bool> continuousMusic = std::nullopt;
  // The music's and the effects' volumes (music_volume, effects_volume: a step from 0, silent, to
  // VolumeSteps, the original's level; VolumeSetting.hpp), the full level when not chosen yet.
  std::optional<int> musicVolume = std::nullopt;
  std::optional<int> effectsVolume = std::nullopt;
  // The field's ambience (nature_volume: the same steps), NatureVolumeDefault when not chosen yet.
  std::optional<int> natureVolume = std::nullopt;
  // The sound chip's reverb (reverb: true, false; VolumeSetting.hpp): on, as the original plays
  // every tone with its reverb bit through it; on when not chosen yet.
  std::optional<bool> reverb = std::nullopt;
};

// The rules a game plays by: the difficulty and the ruleset's choices.
struct RuleSettings {
  // The autosave (autosave: true, false): the game saves by itself to the playthrough's slot when
  // the ruleset says; on when not chosen yet. Off, only the player's own saves write.
  std::optional<bool> autosave = std::nullopt;
  // The rare items (rare_items: true, false): the field's random item spots may lay a rare
  // evolution item of the ruleset's rare_items section; off when not chosen yet.
  std::optional<bool> rareItems = std::nullopt;
  // The difficulty (difficulty: normal, easy, hard; rule_options.hpp): a level of the ruleset's
  // difficulty section; normal, the original's, when not chosen yet.
  std::optional<std::string> difficulty = std::nullopt;
  // The shop job (shop_job_mode: improved, original; play/session/PlaySession.hpp): improved when
  // not chosen yet.
  std::optional<std::string> shopJobMode = std::nullopt;
  // The roaming rares' chance (roaming_rare_chance: original, percent_5, percent_10, percent_25,
  // percent_50; rule_options.hpp): percent_10 when not chosen.
  std::optional<std::string> roamingRareChance = std::nullopt;
  // The stance a Folder battle starts in (battle_start_stance: aggressive, hold, distance, guard;
  // play/session/PlaySession.hpp): aggressive when not chosen.
  std::optional<std::string> battleStartStance = std::nullopt;
  // A won battle's bits multiplier (battle_bits: x1, x2, x3, x5; BattleRewardOptions.hpp): x3 when
  // not chosen, so older settings get the new default; x1 is the original's amount.
  std::optional<std::string> battleBits = std::nullopt;
  // Choose the egg after losing all lives (choose_egg_after_lives_lost: true, false;
  // rule_options.hpp): life.rebirth.random_egg_without_lives off, so a partner reborn with no
  // lives left comes from the egg the player takes in the egg box; off when not chosen yet.
  std::optional<bool> chooseEggAfterLivesLost = std::nullopt;
  // Random eligible evolution (random_eligible_evolution: true, false; rule_options.hpp): the
  // natural check draws among every qualifying target; off when not chosen yet.
  std::optional<bool> randomEligibleEvolution = std::nullopt;
  // Boosted techniques (boosted_techniques: true, false; session::BattleAdapter::setBoostedMoves):
  // the partner hits harder and pays less MP with its species' boosted technique; on when not
  // chosen yet.
  std::optional<bool> boostedTechniques = std::nullopt;
  // Weather effects (weather_effects: true, false; session::WorldWeather::setEffects): the field's
  // weather changes battles, care, fishing, crops and spawns; on when not chosen yet.
  std::optional<bool> weatherEffects = std::nullopt;
  // Card packs (card_shop: true, false; session::CardMarket::setEnabled): with the card pack, the
  // card shops sell packs of duel cards; on when not chosen yet.
  std::optional<bool> cardShop = std::nullopt;
  // Fair trades (fair_trades: true, false; session::InventoryAdapter::setFairTrades): the prices
  // that close the trades repeated for a profit; no row in the options, and on when not in the
  // file.
  std::optional<bool> fairTrades = std::nullopt;
  // Wild evolution (wild_evolution: true, false; session::BattleFighters::setWildEvolution): a
  // ruleset's wild_evolution may make a weaker wild enemy evolve mid-fight; off when not chosen.
  std::optional<bool> wildEvolution = std::nullopt;
};

// The engine's improvements to battles, evolutions, trades and the story's events.
struct TweakSettings {
  // Bulk trades (bulk_trades: true, false): the item trader and the card shop's packs ask how many
  // at once; on when not chosen yet.
  std::optional<bool> bulkTrades = std::nullopt;
  // The island notebook's hints (notebook_hints: true, false; session::Notebook); on when not
  // chosen yet.
  std::optional<bool> notebookHints = std::nullopt;
  // Quick battles (battle_speed: normal, key, fast; battle_speed.hpp): fights at twice the speed,
  // always or switched with a key; normal, the original's, when not chosen yet.
  std::optional<std::string> battleSpeed = std::nullopt;
  // Game speed (game_speed: x1, x2, x4; GameSpeed.hpp): the whole game's logic runs that many
  // ticks for each of the clock's; x1, the original's, when not chosen yet.
  std::optional<std::string> gameSpeed = std::nullopt;
  // Auto pause (auto_pause: true, false; PauseBox::focusLost): Start's pause opens when the window
  // loses its focus; off when not chosen yet.
  std::optional<bool> autoPause = std::nullopt;
  // Batch training (gym_sessions: 1 to 5; gym_batch.hpp): the sessions a course the story starts
  // at a gym runs in a row; 1, the original's, when not chosen yet.
  std::optional<int> gymSessions = std::nullopt;
  // Quick battle start (quick_battle_start: true, false; BattleScreen::setQuickStart): a field
  // fight starts the moment it triggers, without the original's opening; off when not chosen yet.
  std::optional<bool> quickBattleStart = std::nullopt;
  // Skip the evolution (skip_evolution: true, false; EvolutionScene::skip): confirm or cancel ends
  // the evolution's scene at once; off when not chosen yet.
  std::optional<bool> skipEvolution = std::nullopt;
  // Fast tallies (fast_tallies: true, false; rule option): the stats count after training and
  // after a battle waits less and counts several points a frame; off when not chosen yet.
  std::optional<bool> fastTallies = std::nullopt;
  // Frame tall partners (frame_tall_partner: true, false; FieldCamera::setFrameTallPartner): the
  // field's camera shifts a little toward a big partner and settles; off when not chosen yet.
  std::optional<bool> frameTallPartner = std::nullopt;
  // Walk as Rookie (walk_as_rookie: true, false; WalkAsRookie): a partner past Rookie walks the
  // field as the Rookie it was; off when not chosen yet.
  std::optional<bool> walkAsRookie = std::nullopt;
  // Stream effects (stream_effects: true, false; stream::StreamDirector): a stream's viewers vote
  // on or pay for small effects through the streamer's own bot; off when not chosen yet.
  std::optional<bool> streamEffects = std::nullopt;
  // Hold to cancel the evolution (hold_to_cancel_evolution: true, false; EvolutionScene::
  // holdCancel): holding cancel stops an evolution the hours chose; on when not chosen yet.
  std::optional<bool> holdToCancelEvolution = std::nullopt;
  // Generous talk range (generous_talk: true, false; game::field::Field::setGenerousTalk): a
  // confirm reaches characters and signs a little further; on when not chosen yet.
  std::optional<bool> generousTalk = std::nullopt;
  // Extra toilets (extra_toilets: true, false; game::field::ExtraToilet): the toilet booths the
  // game pack lists stand on their maps; off when not chosen yet.
  std::optional<bool> extraToilets = std::nullopt;
  // Poop cleanup (poop_cleanup: true, false; session::PoopCareAdapter): the bag and scoop, the
  // bins and the carer score; on when not chosen yet.
  std::optional<bool> poopCleanup = std::nullopt;
  // Angemon's event zone (angemon_event_zone: true, false; session::StoryImprovement::AngemonZone):
  // once Angemon's light is freed, his event also starts on the Ice Sanctuary ground floor's
  // corridor, whatever way the player came in; on when not chosen yet.
  std::optional<bool> angemonEventZone = std::nullopt;
  // Whamon in the water (whamon_in_water: true, false; session::StoryImprovement::WhamonInWater):
  // before the Ogremon event, Whamon waits in the water by its confirm cell at the Secret Beach
  // Cave; on when not chosen yet.
  std::optional<bool> whamonInWater = std::nullopt;
};

// The online profile and the co-op room's choices.
struct OnlineSettings {
  // Co-op difficulty (coop_difficulty: off, standard, hard; play/session/PlaySession.hpp): standard
  // when not chosen.
  std::optional<std::string> coopDifficulty = std::nullopt;
  std::optional<bool> coopOpenToJoin = std::nullopt;
  // A guest's seat in the last co-op room it joined (coop_seat: "<code>:<key>"), so that a game
  // restarted after a crash gets the same seat back (CoopConnection::SeatTicket).
  std::optional<std::string> coopSeat = std::nullopt;
  // The co-op room's roam (coop_roam: together, free; coop_screen.hpp): together when not chosen.
  std::optional<std::string> coopRoam = std::nullopt;
  // The online profile (online_profile.hpp; kept here, not in a save, so it is the same whatever
  // game is loaded): the name the other players see (online_name), the icon next to it
  // (online_icon: an id of the fixed list) and the online versus record (online_wins,
  // online_losses). A default name and icon when not chosen yet. Relay only (online_relay_only)
  // connects online rooms through the signaling server's relay (TURN), never directly, so the
  // other player never learns this machine's address; off when not chosen.
  std::optional<std::string> onlineName = std::nullopt;
  std::optional<std::string> onlineIcon = std::nullopt;
  std::optional<int> onlineWins = std::nullopt;
  std::optional<int> onlineLosses = std::nullopt;
  std::optional<bool> onlineRelayOnly = std::nullopt;
};

// The launcher's and the phone's choices, and the developer switches.
struct AppSettings {
  // Free exploration (free_exploration: true, false): the scripts' map changes go anywhere they
  // can, whatever the story; off when not chosen yet.
  std::optional<bool> freeExploration = std::nullopt;
  // Developer tools (dev_tools: true, false; dev_tools.hpp): the debug console and the map
  // overlay; when not chosen yet, on in a development build and off in a package.
  std::optional<bool> devTools = std::nullopt;
  // Whether the developer switches left the player's menus already (dev_options_moved: true;
  // migrateDevOptions): the hidden developer menu holds them since.
  std::optional<bool> devOptionsMoved = std::nullopt;
  // Whether the player knows of the two styles (styles_told: true, false; StyleNotice.hpp): false
  // only for one who played before them and was not told yet.
  std::optional<bool> stylesTold = std::nullopt;
  // The launcher's own choices, kept so a save of the file does not lose them.
  std::optional<bool> launcherAutoStart = std::nullopt;
  std::optional<bool> launcherDownloadOnNotice = std::nullopt;
  // The launcher's phone options
  // (docs/architecture/android.md#the-launchers-choices-in-settingsyaml).
  std::optional<int> fpsLimit = std::nullopt;
  std::optional<bool> lowPower = std::nullopt;
  std::optional<int> refreshRate = std::nullopt;
  std::optional<int> touchScale = std::nullopt;
  std::optional<int> touchOpacity = std::nullopt;
  // The player's own touch layout (touch_layout: input::touch::tweaksText), from the layout
  // editor; the fixed one when not made yet or unreadable.
  std::optional<std::string> touchLayout = std::nullopt;
  // The player's changes over the default controls (input::ControlRebinding::changes).
  std::optional<std::string> keyboardControls = std::nullopt;
  std::optional<std::string> gamepadControls = std::nullopt;
};

// What the player chose in the menus and the game keeps between runs, in settings.yaml in the
// user's data folder, by group; the file keeps one flat key per setting (UserSettingsFields.cpp).
struct UserSettings {
  UiSettings ui{};
  HudSettings hud{};
  QualityOfLifeSettings qol{};
  GraphicsSettings graphics{};
  MapSettings maps{};
  CardTableSettings cards{};
  SoundSettings sound{};
  RuleSettings rules{};
  TweakSettings tweaks{};
  OnlineSettings online{};
  AppSettings app{};

  template <typename Group>
  [[nodiscard]] Group& group() {
    return std::get<Group&>(
        std::tie(ui, hud, qol, graphics, maps, cards, sound, rules, tweaks, online, app));
  }
  template <typename Group>
  [[nodiscard]] const Group& group() const {
    return std::get<const Group&>(
        std::tie(ui, hud, qol, graphics, maps, cards, sound, rules, tweaks, online, app));
  }
};

// A setting of any group, for the tables that list settings of several groups.
template <typename T>
using SettingMember =
    std::variant<std::optional<T> UiSettings::*, std::optional<T> HudSettings::*,
                 std::optional<T> QualityOfLifeSettings::*, std::optional<T> GraphicsSettings::*,
                 std::optional<T> MapSettings::*, std::optional<T> CardTableSettings::*,
                 std::optional<T> SoundSettings::*, std::optional<T> RuleSettings::*,
                 std::optional<T> TweakSettings::*, std::optional<T> OnlineSettings::*,
                 std::optional<T> AppSettings::*>;

template <typename T>
[[nodiscard]] std::optional<T>& settingIn(UserSettings& settings, const SettingMember<T>& member) {
  return std::visit(
      [&settings]<typename Group>(std::optional<T> Group::* field) -> std::optional<T>& {
        return settings.group<Group>().*field;
      },
      member);
}

template <typename T>
[[nodiscard]] const std::optional<T>& settingIn(const UserSettings& settings,
                                                const SettingMember<T>& member) {
  return std::visit(
      [&settings]<typename Group>(std::optional<T> Group::* field) -> const std::optional<T>& {
        return settings.group<Group>().*field;
      },
      member);
}

// Reads the settings. Keys it does not know are left out, so an older game reads a newer file.
core::Result<UserSettings> parseUserSettings(std::string_view yaml);

// Writes the settings as YAML.
core::Result<std::string> formatUserSettings(const UserSettings& settings);

// The file the settings are kept in, or nothing (logged) when the system gives no data folder.
std::optional<std::filesystem::path> userSettingsFile();

// Reads the settings from a file: the defaults when it does not exist, and (logged) when it cannot
// be read.
UserSettings loadUserSettings(const std::filesystem::path& file);

// Only one who played before the two styles is told of them (StyleNotice.hpp). Every game since the
// hidden developer menu writes devOptionsMoved, so a file without it is new or the launcher's. Goes
// before migrateDevOptions, which writes it.
void markStylesTold(UserSettings& settings);

// Once per settings file, the developer switches a player turned on from the old options page
// (free exploration, the developer tools) go off, as they now live in the hidden developer menu.
// True when it changed the settings, which the caller then saves.
bool migrateDevOptions(UserSettings& settings);

// Writes the settings to a file, logging a failure.
void saveUserSettings(const std::filesystem::path& file, const UserSettings& settings);

} // namespace dwe::app
