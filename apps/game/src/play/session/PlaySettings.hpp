#pragma once

#include <BattleFolderState.hpp>
#include <CoopProtocol.hpp>
#include <CoopScaling.hpp>
#include <ModeCatalog.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace dwe::session {
class GameSession;
} // namespace dwe::session

namespace dwe::app {

// Smooth motion: a UI setting and the pause menu's command with the same name (true or false), on
// by default (game::field::FieldTiming::smoothMotion).
inline constexpr std::string_view SmoothMotionSetting = "smooth_motion";
// The time in digits: a UI setting and the pause menu's command with the same name (true or false),
// on by default. The field HUD (ui/hud) shows the game time as HH:MM under its dial clock with it.
inline constexpr std::string_view DigitalTimeSetting = "digital_time";
// The pause menu's "Translated signs" (FieldSigns::setTranslatedSigns).
inline constexpr std::string_view TranslatedSignsSetting = "translated_signs";
// The status page's extras: a UI setting and the pause menu's command with the same name (true or
// false), on by default. The partner's menu (ui/partner_menu) shows the tiredness bar and the care
// mistakes with it.
inline constexpr std::string_view StatusExtrasSetting = "status_extras";
// The canonical stages: a UI setting and the pause menu's command with the same name (true or
// false), off by default. The chart (ui/pause_menu) names the stages and draws the Mega box with
// it.
inline constexpr std::string_view CanonicalStagesSetting = "canonical_stages";
// The rare items: a UI setting and the pause menu's command with the same name (true or false), off
// by default. The field items lay the ruleset's rare items with it (FieldItemsAdapter).
inline constexpr std::string_view RareItemsSetting = "rare_items";
// Long names: a UI setting and the pause menu's command with the same name (true or false), on by
// default. The naming box takes names of up to LongNameLength letters with it
// (flow/options/NamingBox.hpp).
inline constexpr std::string_view LongNamesSetting = "long_names";
// Optional partner name: a UI setting and the pause menu's command with the same name, on by
// default. The naming box then takes no name for the partner, which keeps its species' name.
inline constexpr std::string_view OptionalPartnerNameSetting = "optional_partner_name";
// Continuous music: a UI setting and the pause menu's command with the same name (true or false),
// on by default. The session's music lets a map's song go on when it is the one playing
// (session::SessionMusic::setContinuousMusic).
inline constexpr std::string_view ContinuousMusicSetting = "continuous_music";
// The need bubble with several needs at once (an engine improvement, on unless turned off).
inline constexpr std::string_view NeedBubbleStackSetting = "need_bubble_stack";
// Enemy life bars over every enemy still standing, cups too (an engine improvement, off unless
// turned on; BattleScreen::setEnemyHpBars).
inline constexpr std::string_view EnemyHpBarsSetting = "enemy_hp_bars";
// Quick battle start (an engine improvement, off unless turned on; BattleScreen::setQuickStart): a
// field fight starts the moment it triggers.
inline constexpr std::string_view QuickBattleStartSetting = "quick_battle_start";
// Skip the evolution (an engine improvement, off unless turned on; EvolutionScene::skip): confirm
// or cancel ends the evolution's scene at once.
inline constexpr std::string_view SkipEvolutionSetting = "skip_evolution";
inline constexpr std::string_view FastTalliesSetting = "fast_tallies";
inline constexpr std::string_view FrameTallPartnerSetting = "frame_tall_partner";
inline constexpr std::string_view AutoPauseSetting = "auto_pause";
inline constexpr std::string_view ReduceFlashesSetting = "reduce_flashes";
inline constexpr std::string_view IslandNatureSetting = "island_nature";
// Hold to cancel the evolution (an engine improvement, on unless turned off; EvolutionScene::
// holdCancel): holding cancel stops an evolution the hours chose; never in co-op.
inline constexpr std::string_view HoldToCancelEvolutionSetting = "hold_to_cancel_evolution";
// The generous talk range (an engine improvement, on unless turned off;
// game::field::Field::setGenerousTalk): a confirm reaches characters and signs a little further.
inline constexpr std::string_view GenerousTalkSetting = "generous_talk";
// Extra toilets (an engine improvement, off unless turned on; game::field::ExtraToilet): the toilet
// booths field/extra_toilets of the game pack lists stand on their maps.
inline constexpr std::string_view ExtraToiletsSetting = "extra_toilets";
// Poop cleanup (an engine improvement, on unless turned off; session::PoopCareAdapter): the bag
// and scoop, the bins and the carer score.
inline constexpr std::string_view PoopCleanupSetting = "poop_cleanup";
// Angemon's event zone (an engine improvement, on unless turned off;
// session::StoryImprovement::AngemonZone): once Angemon's light is freed, his event also starts on
// the Ice Sanctuary ground floor's corridor, whatever way the player came in.
inline constexpr std::string_view AngemonEventZoneSetting = "angemon_event_zone";
// Whamon in the water (an engine improvement, on unless turned off;
// session::StoryImprovement::WhamonInWater): before the Ogremon event, Whamon waits in the water by
// its confirm cell at the Secret Beach Cave.
inline constexpr std::string_view WhamonInWaterSetting = "whamon_in_water";
// Boosted techniques (a balance improvement, on unless turned off;
// session::BattleAdapter::setBoostedMoves): the partner hits harder and pays less MP with its
// species' boosted technique once it knows it.
inline constexpr std::string_view BoostedTechniquesSetting = "boosted_techniques";
// Weather effects (an engine improvement, on unless turned off; session::WorldWeather::setEffects):
// the field's weather changes some rules (docs/modules/game/weather.md, «Weather effects»).
inline constexpr std::string_view WeatherEffectsSetting = "weather_effects";
// Card packs (an engine addition, on unless turned off; session::CardMarket::setEnabled): with the
// card pack, the card shops sell packs of duel cards; off, they are the original's.
inline constexpr std::string_view CardShopSetting = "card_shop";
// The island notebook's hints (an engine addition, on unless turned off; session::Notebook).
inline constexpr std::string_view NotebookHintsSetting = "notebook_hints";
// Fair trades (an engine fix, on unless a mode pins it off;
// session::InventoryAdapter::setFairTrades): the shops' and the exchange's prices that close the
// trades repeated for a profit.
inline constexpr std::string_view FairTradesSetting = "fair_trades";
// Wild evolution (an engine addition, off by default; session::BattleFighters::setWildEvolution):
// with a ruleset whose battle_extras has wild_evolution, a weaker wild enemy may evolve mid-fight.
inline constexpr std::string_view WildEvolutionSetting = "wild_evolution";
// The canyon shop's job (game::shop_job; session::ShopJobAdapter): improved, the default, plays the
// line of customers and the haggle screen; original plays the original's price menus.
inline constexpr std::string_view ShopJobModeSetting = "shop_job_mode";
// The battle system row: fixed unless the game's mode lists more than one, and for a co-op guest.
inline constexpr std::string_view BattleSystemSetting = "battle_system";
inline constexpr std::string_view ShopJobImproved = "improved";
inline constexpr std::string_view ShopJobOriginal = "original";
// Co-op difficulty (an engine improvement; docs/architecture/coop-difficulty.md): how a co-op
// battle scales its enemies by the partners that fight and the players who help. Standard is the
// default; off keeps the original's numbers. Only the host's counts: its game runs the battles.
inline constexpr std::string_view CoopDifficultySetting = "coop_difficulty";
inline constexpr std::string_view CoopDifficultyOff = "off";
inline constexpr std::string_view CoopDifficultyStandard = "standard";
inline constexpr std::string_view CoopDifficultyHard = "hard";
// The saved coop_difficulty as the battles take it (standard when not chosen or unknown), and its
// name.
[[nodiscard]] game::battle::CoopLevel coopLevelOf(const std::optional<std::string>& saved);
[[nodiscard]] std::string_view coopLevelName(game::battle::CoopLevel level);
[[nodiscard]] game::coop::CoopDifficulty coopDifficultyOf(game::battle::CoopLevel level);
[[nodiscard]] game::battle::CoopLevel coopLevelOf(game::coop::CoopDifficulty difficulty);
// The stance a Folder battle starts the partner in (docs/architecture/folder-battle.md):
// aggressive, the default, hold, distance or guard; the saved one as the battles take it
// (aggressive when not chosen or unknown).
inline constexpr std::string_view BattleStartStanceSetting = "battle_start_stance";
[[nodiscard]] game::battle::Stance startStanceOf(const std::optional<std::string>& saved);
// The console's and the developer menu's warp("<map> [exit]"): the player goes to that map, at that
// exit (0 when not given), as a script's map change takes him
// (game::field::Field::startScriptedMapChange), whatever the story. A debug aid.
inline constexpr std::string_view WarpCommand = "warp";
// The weather (an engine improvement, on unless turned off): a UI setting and the options'
// command with the same name (true or false), on the title screen and in the game.
inline constexpr std::string_view WeatherSetting = "weather";
// The seasons (an engine improvement, on unless turned off): a UI setting and the options' command
// with the same name (true or false), on the title screen and in the game.
inline constexpr std::string_view SeasonsSetting = "seasons";
// The calendar's season for the menus (spring, summer, autumn, winter; empty with the option off).
inline constexpr std::string_view SeasonNameSetting = "season";

// The game's mode in the app's catalog; null without a catalog or when it has none of that name
// (logged).
[[nodiscard]] const game::modes::GameMode* modeOf(const game::modes::ModeCatalog* modes,
                                                  const session::GameSession& session);

} // namespace dwe::app
