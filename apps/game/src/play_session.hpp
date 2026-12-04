#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/raise_table.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/debug/debug_ui.hpp>
#include <dwe/game/battle/moves.hpp>
#include <dwe/game/battle/state.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/render/upscale_cache.hpp>
#include <dwe/rhi/device.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {
class InventoryAdapter;
}

#include "Composition.hpp"
#include "app_flow.hpp"
#include "autotest/Autotest.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "battle_speed.hpp"
#include "boss_arrival_scene.hpp"
#include "bug_report.hpp"
#include "care_commands.hpp"
#include "chart_requirements.hpp"
#include "commands/SharedCommandTargets.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/roam/CoopNpcMirror.hpp"
#include "coop/roam/CoopNpcPresence.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "coop/world/CoopWorldState.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "danger_alert.hpp"
#include "death_scene.hpp"
#include "dev/control/RemoteControl.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "egg_box_screen.hpp"
#include "evolution_notice.hpp"
#include "evolution_scene.hpp"
#include "feed_scene.hpp"
#include "field_care.hpp"
#include "field_hud.hpp"
#include "field_items_screen.hpp"
#include "field_numbers.hpp"
#include "field_poop.hpp"
#include "field_scene.hpp"
#include "field_story_props.hpp"
#include "field_toilet.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "frame_stats.hpp"
#include "free_exploration.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "minimap_enemies.hpp"
#include "minimap_items.hpp"
#include "minimap_setting.hpp"
#include "mode_options.hpp"
#include "movie_rules.hpp"
#include "naming_box.hpp"
#include "options.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner_menu.hpp"
#include "play/RulesetSpecies.hpp"
#include "player_commands.hpp"
#include "praise_scold_call.hpp"
#include "recruit_bar.hpp"
#include "rule_options.hpp"
#include "save_command.hpp"
#include "save_indicator.hpp"
#include "save_machine.hpp"
#include "session_start.hpp"
#include "shared_pause.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "shop_job_bar.hpp"
#include "sleep_screen.hpp"
#include "state_trace.hpp"
#include "story_field_link.hpp"
#include "story_scene_glue.hpp"
#include "story_state_json.hpp"
#include "story_textbox.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "tournament_schedule_screen.hpp"
#include "weather_ambience.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

// Smooth motion: a UI setting and the pause menu's command with the same name (true or false), on
// by default (game::field::Field::setSmoothMotion).
inline constexpr std::string_view SmoothMotionSetting = "smooth_motion";
// The time in digits: a UI setting and the pause menu's command with the same name (true or false),
// on by default. The field HUD (ui/hud) shows the game time as HH:MM under its dial clock with it.
inline constexpr std::string_view DigitalTimeSetting = "digital_time";
// The pause menu's "Translated signs" (FieldScene::setTranslatedSigns).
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
// default. The naming box takes names of up to LongNameLength letters with it (naming_box.hpp).
inline constexpr std::string_view LongNamesSetting = "long_names";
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
// Hold to cancel the evolution (an engine improvement, on unless turned off; EvolutionScene::
// holdCancel): holding cancel stops an evolution the hours chose; never in co-op.
inline constexpr std::string_view HoldToCancelEvolutionSetting = "hold_to_cancel_evolution";
// The generous talk range (an engine improvement, off unless turned on;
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
// The canyon shop's job (game::shop_job; session::ShopJobAdapter): improved, the default, plays the
// line of customers and the haggle screen; original plays the original's price menus.
inline constexpr std::string_view ShopJobModeSetting = "shop_job_mode";
// The battle system row: fixed unless the game's mode lists more than one, and for a co-op guest.
inline constexpr std::string_view BattleSystemSetting = "battle_system";
inline constexpr std::string_view ShopJobImproved = "improved";
inline constexpr std::string_view ShopJobOriginal = "original";
// Co-op difficulty (an engine improvement; apps/docs/architecture/coop-difficulty.md): how a co-op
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
// The stance a Folder battle starts the partner in (apps/docs/architecture/folder-battle.md):
// aggressive, the default, hold, distance or guard; the saved one as the battles take it
// (aggressive when not chosen or unknown).
inline constexpr std::string_view BattleStartStanceSetting = "battle_start_stance";
[[nodiscard]] game::battle::Stance startStanceOf(const std::optional<std::string>& saved);
// The console's and the developer menu's warp("<map> [exit]"): the player goes to that map, at that
// exit (0 when not given), as a script's map change takes him (FieldScene::startScriptedMapChange),
// whatever the story. A debug aid.
inline constexpr std::string_view WarpCommand = "warp";
// The weather (an engine improvement, on unless turned off): a UI setting and the options'
// command with the same name (true or false), on the title screen and in the game.
inline constexpr std::string_view WeatherSetting = "weather";
// The seasons (an engine improvement, on unless turned off): a UI setting and the options' command
// with the same name (true or false), on the title screen and in the game.
inline constexpr std::string_view SeasonsSetting = "seasons";
// The calendar's season for the menus (spring, summer, autumn, winter; empty with the option off).
inline constexpr std::string_view SeasonNameSetting = "season";

// What every game uses of the app; all of it outlives the games.
struct PlayContext {
  const Options* options = nullptr;
  // False for an autotest, which writes no save unless --saves names a folder.
  bool keepsSaves = true;
  const assets::VirtualFileSystem* files = nullptr;
  rhi::Device* device = nullptr;
  render::Renderer* renderer = nullptr;
  ui::Ui* ui = nullptr;
  // Where the game's sounds play; nullptr plays none.
  audio::Audio* sound = nullptr;
  debug::DebugUi* debugUi = nullptr;
  UserSettings* userSettings = nullptr;
  // Where the player's settings are saved; nothing for runs that must not touch them (autotests).
  std::optional<std::filesystem::path> settingsFile;
  const game::modes::ModeCatalog* modes = nullptr;
  // The app's composition root; the game starts its own features there and stops them when it ends.
  Composition* composition = nullptr;
  // Where HD scenery's upscaler keeps what it made; nothing keeps nothing.
  std::shared_ptr<const render::UpscaleCache> upscaleCache = nullptr;
  // The run began at the Android launcher: the pause menu's quit asks to save and go back to it
  // (game.cpp starts the app again there) instead of closing the app.
  bool returnsToLauncher = false;
};

// The console's and the scripts' commands on the game being played (give_item, use_item, drop_item,
// battle, evolve, the care commands and save). The script VM outlives the games, so they are bound
// once and queued here; the game being played applies them between frames.
struct SessionCommands {
  std::optional<std::string> gift;
  std::optional<std::string> use;
  std::optional<std::string> groundDrop;
  std::optional<std::string> battle;
  bool battleWin = false;
  bool battleLose = false;
  std::optional<std::string> battleTimeUp;
  std::optional<std::string> evolution;
  CareCommands care;
  SaveCommand save;
  bool saveMachine = false;
  std::optional<std::string> gym;
  // model_characters("on"|"off"): the 3D characters option for this game, not saved.
  std::optional<bool> modelCharacters;
  // place("<who> <x> <z> <rotation>") commands, in order (place_command.hpp).
  std::vector<std::string> placements;
  // story_set("trigger <n> on|off" | "var <n> <value>") commands, in order (story_set_command.hpp).
  std::vector<std::string> storyWrites;
  // partner_set("<value> <amount>") commands, in order (partner_set_command.hpp).
  std::vector<std::string> partnerWrites;
  // learn_move("<move>") commands, in order (partner_events.hpp).
  std::vector<std::string> lessons;
  // learn_all(""): every technique of the partner's species learned (partner_events.hpp).
  bool learnAll = false;
  // warp("<map> [exit]"): the player goes to that map's exit as a script's map change takes him
  // (WarpCommand).
  std::optional<std::string> warp;

  void bind(script::ScriptVm& scripts);
  // Forgets what was queued with no game to apply it to, and says so; a route that asked for a save
  // fails.
  void drop(Autotest* autotest);
};

// What lives as long as one game (apps/docs/architecture/save-and-load.md, 3.1): the session, the
// field, the battle, the partner's menu and the HUD. It is built whole from a new game or a save
// and torn down whole. The game's own questions, its menu gate and its quit answer the shared
// commands (SharedCommands).
class PlaySession final : public DialogAnswerTarget,
                          public MenuButtonTarget,
                          public QuitTarget,
                          public StoryTarget {
  // Only create builds a game, which needs make_unique to reach the constructor.
  struct Key {
    explicit Key() = default;
  };

public:
  static core::Result<std::unique_ptr<PlaySession>> create(const PlayContext& context,
                                                           const PlayStart& start);

  PlaySession(const PlaySession&) = delete;
  PlaySession& operator=(const PlaySession&) = delete;
  PlaySession(PlaySession&&) = delete;
  PlaySession& operator=(PlaySession&&) = delete;
  ~PlaySession();
  PlaySession(Key key, const PlayContext& context, GameStart game,
              std::unique_ptr<FieldScene> scene);

  [[nodiscard]] FieldScene& scene() { return *scene_; }
  [[nodiscard]] const FieldScene& scene() const { return *scene_; }

  // One logic tick: the battle, or the field and the game time unless a menu pauses them. A tick in
  // which the field does not take the player's walk (a menu, a screen or scene that runs instead,
  // a gym course) drops the click-to-move target, so the player never walks on to it afterwards.
  // `guests`: each co-op guest's field intent on the host (#352), none in a single-player game.
  void tick(const PlayerCommands& commands, std::span<const GuestFieldIntent> guests = {});
  // Counts a tick of play time (GameSession::countPlayTime, clock.c: tickPlaytime): the app calls
  // it on every tick of a played game but the paused ones and those of a movie, menus, battles and
  // scenes included.
  void countPlayTime(double seconds) { game_.session->countPlayTime(seconds); }
  // Whether a click on the ground is a walk order now: the last tick gave the field the player's
  // walk and nothing held him (no script or textbox, care scene, map change or screen).
  [[nodiscard]] bool walksByPointer() const;
  // The fishing holds the player (its rod is out or a notice is up).
  [[nodiscard]] bool fishing() const { return fishingScreen_.active(); }

  static constexpr std::string_view Name = "play";
  // The pause menu's save and back-to-title entries and the island map's answers.
  static constexpr auto routes() {
    using contract::CommandId;
    using S = PlaySession;
    return routing::commands(routing::on<CommandId::QuickSave>(&S::quickSaveFromMenu),
                             routing::on<CommandId::ToTitle>(&S::askToTitle),
                             routing::on<CommandId::WorldMapAction>(&S::worldMapAction),
                             routing::on<CommandId::WorldMapGoTo>(&S::goToPlayer));
  }
  void quickSaveFromMenu();
  void askToTitle();
  void worldMapAction(const ui::UiValue& action);
  void goToPlayer(const ui::UiValue& player);
  // Takes the UI's commands the routes do not take yet; false for any other.
  bool handle(const ui::UiCommand& command);
  // The lock notice, the to-title and the quit questions (DialogAnswerOrder::Play).
  bool answerDialog(const ui::UiValue& answer) override;
  // The HUD's menu button follows Tab's gate; false once the menu may show (MenuButtonOrder::Play).
  bool pressMenu() override;
  // The pause menu's quit entry asks to save first (QuitOrder::Play).
  bool quit() override;
  // The story box's and the naming box's commands (StoryOrder::Play).
  bool answerStory(const ui::UiCommand& command) override;
  // The player's page of the pause menu, published just before the menu shows (Tab, Esc, the
  // HUD's button), so it draws it once as it opens (#221).
  void preparePauseMenu() { partnerMenu_.publishPlayer(true); }

  // Once per frame after the commands: runs the queued session commands, follows the map changes
  // and publishes the HUD. An autotest hears of map changes and failed saves.
  void update(SessionCommands& commands, Autotest* autotest, FrameStats& stats, double frameSeconds,
              float alpha);

  // How much the map change's or the sleep's fade takes away from the screen, from 0 to 1.
  [[nodiscard]] float fadeLevel() const;
  // How much white the story's fade to white adds to the screen, from 0 to 1.
  [[nodiscard]] float whiteLevel() const { return storyProps_.whiteness(); }
  // Feeds the story's textboxes the player's keys, once per tick while no menu takes them.
  void pressStory(const PlayerCommands& commands, const input::InputState& pointerInput);
  // Feeds the battle the buttons it reads outside its document: `extra`, the original's square,
  // calls the finisher.
  void pressBattle(const input::InputState& input);
  // Batch training (gym_batch.hpp): the sessions a course the story starts runs in a row.
  void setGymSessions(int sessions) { gymScreen_.setSessions(sessions); }
  void setGymGate(GymGate* gate) { gymScreen_.setGate(gate); }
  // Applies the play options of the user's settings (quick battle start, skip the evolution, a
  // cancel closes a choice and the rules' options: rule_options.hpp) after one of them changed.
  void applyPlayOptions();
  // A co-op guest's own partner (#451): the egg choice after the last life follows the guest's
  // variant, as in its own game, not the host's.
  void followOwnVariant(const game::modes::GameMode* own);
  void changeBattleSystem(std::string_view name);
  // What the fight on screen asks of a quick battle's speed (battle_speed.hpp).
  [[nodiscard]] BattleSpeedMoment battleSpeedMoment() const {
    return {.fighting = battleScreen_.fighting(), .reacting = battleScreen_.reacting()};
  }
  // The item keeper's, the discard menu's and the trade menu's buttons the menus do not navigate
  // with (move by tens, move all, the jump to the ends, the description), and the confirm button
  // held for a chest's notice.
  void pressItemKeeper(const input::InputState& input);
  // The partner menu's buttons the menus do not navigate with: `extra` opens the tech help.
  void pressPartnerMenu(const input::InputState& input);
  // The DS format's panel holds the game's menus while the field runs on (the stick walks the
  // partner).
  void setPanelPlay(bool on) { panelPlay_ = on; }
  // Free exploration's chooser: `settings` (Escape, F10, the pad's Back) stays, as cancel does.
  void pressDestinationChoice(const input::InputState& input) const {
    freeExploration_.pressSettings(input.wasPressed("settings"));
  }
  // The stones game's arrows and confirm button, while it runs.
  void pressCurling(const input::InputState& input) { curlingScreen_.press(input); }
  // The island map's key (world_map.hpp): opens the map when `canOpen` (the player walks freely and
  // no window, pause or fade holds the game) and the option allows it, or closes it.
  void pressWorldMap(const input::InputState& input, bool canOpen);
  [[nodiscard]] bool worldMapOpen() const { return worldMapScreen_.isOpen(); }
  // What the keyboard typed, for the story's naming box while it is open (takesText).
  [[nodiscard]] bool takesText() const;
  // Whether the menu button belongs to the game rather than opening the menu: a naming box takes
  // it, and a gym course takes it as the original's cancel.
  [[nodiscard]] bool holdsMenu() const;
  // F2 with the developer tools on: opens the developer menu (dev_menu_screen.hpp) over the field,
  // or closes it. Nothing while another menu or screen is up.
  void toggleDevMenu();
  [[nodiscard]] bool devMenuOpen() const { return devMenu_.isOpen(); }
  // Why the game menu stays shut now (player_menu_gate.hpp: a fade, a script, the dialogue, a
  // battle or scene, the player held), or empty when Tab or the HUD's button opens it.
  [[nodiscard]] std::string_view menuShutBy() const;
  // Whether a fade runs (fade.c: FADE_PROTECTION, or any other fade darkening the screen): the
  // pause and the pad's Select options wait for its end (utils2.c: handlePause).
  [[nodiscard]] bool fadeProtected() const;
  void type(std::string_view text, bool enter);

  // Where the characters and the battle's fighters stand after this tick, and the buttons held in
  // it, for --trace (state_trace.hpp).
  [[nodiscard]] TraceFrame traceFrame(std::uint64_t tick, const input::InputState& input) const;

  // The control channel's reload_map (FieldScene::reloadMap): the current map read again from the
  // packs and entered again, by `exit` or where the player stands, and the story's modules and
  // patches read again on its next section (the story's state kept). Refused during a battle or
  // while a story section runs (mapEditable).
  core::Result<void> reloadMap(std::optional<std::int32_t> exit);
  // Why the map editor's commands may not change the map now: a battle runs, or a story script or
  // section runs; nothing when they may.
  [[nodiscard]] core::Result<void> mapEditable() const;
  // Whether a story script or section runs or is about to start.
  [[nodiscard]] bool storyBusy() const;
  // The control channel's preview_map (FieldScene::previewMap): `text` over the map's data and
  // patches, with the rights of `pack` when it names a mounted pack (no base rights otherwise).
  // Refused as mapEditable says. True when the map was entered again.
  core::Result<bool> previewMap(const std::string& mapId, std::string text,
                                const std::optional<std::string>& pack);
  // The control channel's preview_clear (FieldScene::clearPreview); false without a preview.
  core::Result<bool> clearPreview();
  // The control channel's story_set: a trigger or a variable written; refused while a story script
  // runs.
  core::Result<void> storySet(const StoryWrite& write);
  // The control channel's story_run: the section asked for at the next frame of the story, with
  // the code sent in place of the packs' (StoryLuaHost::stageSection); refused while a story
  // script runs.
  core::Result<void> storyRun(const StoryRun& run);
  // Where the characters stand and the view, for the control channel's live, in the mode "field"
  // or "battle"; a movie or the opening's questions over it, and the log, are the caller's.
  [[nodiscard]] ControlLive live() const;
  // The story's triggers, variables and running script, and the camera, for story_state.
  [[nodiscard]] StoryStateView storyStateView() const;

  // Whether the field ran on the last update: false while a menu, a talk, a fade or a battle stops
  // its game time, as the field HUD's panels hide (the co-op tag hides with them).
  [[nodiscard]] bool fieldRunning() const { return fieldRunning_; }
  // Whether a training course runs: Cancel (the touch controls' Back) ends its session.
  [[nodiscard]] bool training() const { return gymScreen_.active(); }

  // Whether the save indicator is on screen, so the app draws its figure this frame.
  [[nodiscard]] bool saveIndicatorShown() const {
    return saveIndicator_ && saveIndicator_->shown();
  }

  // Saves the game to a slot (AppFlow, for a new game's slot).
  [[nodiscard]] core::Result<void> saveTo(game::save::SlotId slot) const {
    return game_.session->save(slot);
  }

  // Whether the player chose to go back to the title screen, once (apps/docs/architecture/
  // save-and-load.md, 3.8).
  [[nodiscard]] bool takeToTitle() { return std::exchange(toTitle_, false); }

  // Whether the player chose to save and quit the game from the pause menu, once: the app closes
  // the window when it takes it.
  [[nodiscard]] bool takeQuitGame() { return std::exchange(quitGame_, false); }

  // Whether the co-op room started this game (PlayStart::coop): only such a game joins the room.
  [[nodiscard]] bool coopGame() const { return coopGame_; }
  // Whether this is a co-op guest's game: the host's world in memory, never saved; its save
  // entries say so and its quit closes without saving (multiplayer.md, "Saves in co-op").
  [[nodiscard]] bool coopGuest() const { return coopGuest_; }
  // Co-op free roam (#450): the maps this player may go to now (StoryFieldLink::setCoopMapGate).
  void setCoopMapGate(std::function<bool(std::string_view to)> gate);
  // Whether the rules make `mapId` a map the whole group plays together (story.yaml:
  // coop_group_maps).
  [[nodiscard]] bool coopGroupMap(std::string_view mapId) const;
  // The other players on the island map (WorldMapScreen::setPlayers); none outside free roam.
  void showCoopOnWorldMap(std::vector<WorldMapPlayer> players) {
    worldMapScreen_.setPlayers(*scene_, std::move(players));
  }
  // The player picked on the island map to go to («Go to», #450), once.
  [[nodiscard]] std::optional<game::coop::PlayerId> takeCoopGoTo() {
    return std::exchange(coopGoTo_, std::nullopt);
  }
  // The gym course this player's partner runs now (gym.yaml: courses), empty when none: the other
  // co-op players see who trains (#365).
  [[nodiscard]] std::string trainingCourse() const;
  // The game's session: co-op tells it the world's clock (coop_training.hpp).
  [[nodiscard]] session::GameSession& gameSession() { return *game_.session; }
  bool refusesFixedOption(const ui::UiCommand& command);
  [[nodiscard]] UserSettings playSettings() const;

  // The partner's status as the status page shows it (partner.* settings).
  [[nodiscard]] screens::ScreenSettings partnerStatus() const;
  // The story's triggers and variables, when the game runs the story (autotest's story.* settings).
  [[nodiscard]] const game::story::StoryState* storyState() const;
  // What co-op shares of this game's world after the last tick (#357, coop_world_state.hpp): its
  // story, its ground items and chests, and the map edits its scripts made in that tick (handed
  // once). Only a co-op game records the map edits.
  [[nodiscard]] CoopWorldView takeCoopWorld();
  // After co-op applied the shared world's changes of a tick: the NPCs the other players' story
  // changes (`facts`) bring to or take off this map, and those this game's own (`ownFacts`) bring
  // to it, shown once it stands still (coop_npc_presence.hpp).
  void followCoopFacts(std::span<const CoopFactChange> facts,
                       std::span<const CoopFactChange> ownFacts = {});
  // NPCs where the host's snapshots put them; with none or in a co-op battle they walk alone.
  void mirrorCoopNpcs(const PresentedCoopWorld* world, net::Millis now);
  [[nodiscard]] std::string_view partnerSpecies() const {
    return game_.session->partner().state().species;
  }
  [[nodiscard]] std::string drawnPartnerSpecies() const {
    return scene_->drawnSpeciesOf(partnerSpecies());
  }
  [[nodiscard]] const game::partner::Conditions& partnerConditions() const {
    return game_.session->partner().state().conditions;
  }
  // The game's raise table with its ruleset's species patches: where the status portrait places a
  // form the patches add (the hidden content), which the disc's table lacks, and a form with no
  // row the developer's evolve reaches (an enemy's, a character's), as its stand-in.
  [[nodiscard]] core::Result<assets::RaiseTable>
  raiseTable(const assets::VirtualFileSystem& files) const;
  // A species' size in the field (its patch's field_scale, else 1), which the portrait keeps too.
  [[nodiscard]] float speciesScale(std::string_view species) const;

  // What a bug report says of the game now (bug_report.hpp; the app fills in the build and the
  // date).
  [[nodiscard]] BugReportState reportState() const;
  // The save a bug report holds, as a save file's text: the game as it is when it could be saved
  // now, else the last snapshot of a free field (`save` says which, and why); nothing when there is
  // neither.
  [[nodiscard]] std::optional<std::string> reportSave(ReportSave& save) const;

  [[nodiscard]] std::optional<game::save::SaveFile> coopGuestSave() const;
  [[nodiscard]] std::optional<CoopReturnNote> takeCoopReturnNote();

  // The movie the game asks the app for (main.c: main): ED2 once a game saved after the ending is
  // loaded (MAIN_STATE 2, asked as the session is created), EDR once routine 53 ends the game
  // (MAIN_STATE 3). Taking the request clears it.
  void requestMovie(MovieMoment moment) { movieRequest_ = moment; }
  [[nodiscard]] std::optional<MovieMoment> takeMovieRequest() {
    return std::exchange(movieRequest_, std::nullopt);
  }
  // A movie over this game holds its music, and lets it go once over (main.c: main, finalizeMusic
  // and initializeMusic around playMovie; session::SessionMusic::holdForMovie).
  void holdMusicForMovie(bool hold);

  // Co-op battles (play_session_coop.cpp, coop_battles.hpp; apps/docs/architecture/multiplayer.md,
  // §6 decision 3): one battle at a time, on the host's game.
  [[nodiscard]] BattleScreen& battleScreen() { return battleScreen_; }
  [[nodiscard]] const BattleScreen& battleScreen() const { return battleScreen_; }
  // The host: whether a battle cannot start now (one runs, or a screen, a scene or a script holds
  // the game).
  [[nodiscard]] bool coopBattleBlocked() const;
  // The host: starts guest `owner`'s battle against the map's NPCs in `npcs` with that guest's
  // partner, where the guest and its partner stand in this field. This player's partner joins it
  // when BattleScreen::setCoopAllies names it; otherwise this player watches and helps.
  core::Result<void> startVisitorBattle(game::field::PlayerId owner,
                                        const std::vector<std::int32_t>& npcs,
                                        session::VisitingPartner visitor, bool fixedFight,
                                        bool predefined);
  // The host: a friendly duel (#458, play_session_duel.cpp): `rival`'s partner against this
  // player's own, or against `visitor`'s when two guests duel, where they stand in this field.
  // Nothing of it reaches the session (BattleScreen::duelRival).
  struct DuelFighter {
    game::field::PlayerId owner = 0;
    session::VisitingPartner partner;
  };
  core::Result<void> startDuelBattle(std::optional<DuelFighter> visitor, DuelFighter rival);
  // The guest: the battles its story asks for go to the host (StorySceneGlue::handBattlesOver).
  void handBattlesToHost(bool on) { storyScenes_.handBattlesOver(on); }
  [[nodiscard]] bool partnerDying() const { return deathScene_.active(); }
  // The death holds co-op battles on its map, but not while the player picks its egg (#451).
  [[nodiscard]] bool partnerDeathHoldsBattles() const {
    return deathScene_.active() && !eggBoxScreen_.open();
  }
  // deathHoldsWakeMap: a co-op guest stays on its own wake map meanwhile.
  [[nodiscard]] bool ownDeathHoldsMap() const { return deathScene_.active() || deathScript_; }
  void holdCoopBattles(bool on) { storyScenes_.holdBattles(on); }
  [[nodiscard]] bool takeHeldCoopBattle() { return storyScenes_.takeHeldBattle(); }
  [[nodiscard]] std::optional<StorySceneGlue::HandedBattle> takeHandedBattle() {
    return storyScenes_.takeHandedBattle();
  }
  void finishHandedBattle(game::story::BattleOutcome outcome) {
    storyScenes_.finishHandedBattle(outcome);
  }
  // The guest: the handed battle runs in this game, solo (the host could not run it).
  void runHandedBattleHere() { storyScenes_.runHandedBattleHere(); }
  // The guest: its partner as the host's battle builds its fighter.
  [[nodiscard]] session::VisitingPartner coopFighter() const;
  [[nodiscard]] std::optional<game::battle::Fighter> coopBattleFighter() const;
  [[nodiscard]] const game::battle::MoveCatalog* coopMoves() const;
  // The guest: what its view of the host's battle plays the techniques' effects with.
  [[nodiscard]] const assets::VirtualFileSystem* files() const { return context_.files; }
  [[nodiscard]] game::story::SoundPort* coopSound();
  [[nodiscard]] const game::battle::EffectRules* coopEffectRules() const;
  // The NPCs the other players' events hold here (coop_events.hpp): their contacts are dropped.
  void leaveNpcsBe(std::vector<std::int32_t> npcs) { coopContacts_.leaveNpcsBe(std::move(npcs)); }
  // The field took this tick's confirm (an item, a pile, a bin): nothing else acts on that press.
  [[nodiscard]] bool fieldTookConfirm() const { return fieldTookConfirm_; }
  // The NPCs (by slot) fighting another player's battle on this map: they touch no one here.
  void leaveFightersBe(std::vector<std::size_t> slots) {
    coopContacts_.leaveFightersBe(std::move(slots));
  }
  // Another player's battle took NPCs off this map: an event whose NPC went with them ends.
  void endEventOfGoneNpc();
  [[nodiscard]] bool sleepWaitsForWorld() const { return sleepScreen_.waitsForWorld(); }
  [[nodiscard]] bool asleep() const { return sleepScreen_.active(); }
  [[nodiscard]] std::optional<std::int32_t> eventNpc() const;
  [[nodiscard]] const std::string& modeId() const;
  // The co-op difficulty the battles this game runs scale their enemies by (coop_difficulty).
  [[nodiscard]] game::battle::CoopLevel coopLevel() const { return coopLevel_; }
  // The guest: the field holds while the host's battle runs (its figures are the host's).
  // A field bag or notice open then goes; the notice opens again once the battle is over.
  void holdForCoopBattle(bool on);
  // Co-op: this player's menus and pause no longer stop the world (shared_pause.hpp).
  void shareWorld(bool shared) { worldShared_ = shared; }
  [[nodiscard]] bool worldShared() const { return worldShared_; }
  [[nodiscard]] bool heldForCoopBattle() const { return coopBattleHold_; }
  // A menu, partner page or dialog of this player's is open (localScreensBusy).
  [[nodiscard]] bool localScreensBusy() const;
  // A menu or partner page of this player's covers the field (localMenusOpen).
  [[nodiscard]] bool localMenusOpen() const;
  // The guest: what the host's battle left its partner, given as its own battle's result.
  core::Result<void> applyCoopSpoils(const game::battle::BattleResult& result);
  void useCoopBattleSounds(std::span<const std::string> enemies,
                           std::span<const std::string> partners);
  [[nodiscard]] const assets::DigimonTable* speciesTable() const { return species_.table(); }
  // The guest: the items of its bag that can be thrown in a battle, with how many it has.
  [[nodiscard]] std::vector<std::pair<std::string, std::int32_t>> coopThrowableItems() const;
  // The guest: takes one of an item from its bag for a throw; false when it has none.
  bool takeCoopItem(std::string_view itemId);
  // The text keys of the species' and the items' names, for the guest's battle document.
  [[nodiscard]] screens::NameKeys coopNameKeys() const;
  // The bag a co-op trade swaps items on (coop_trades.hpp); null in a game without one.
  [[nodiscard]] session::InventoryAdapter* coopInventory();
  [[nodiscard]] const session::InventoryAdapter* coopInventory() const;

private:
  [[nodiscard]] bool safeForMenuEntry() const;
  void addSharedTargets();
  void removeSharedTargets();
  // Takes the play options' commands (applyPlayOptions): keeps the value in the settings, saves
  // them and applies it. False for any other command.
  bool handlePlayOption(const ui::UiCommand& command);
  void tickSystems(const game::field::FieldInput& intent, const FishingButtons& fishing,
                   std::span<const GuestFieldIntent> guests);
  void tickWater();
  [[nodiscard]] bool paused() const;
  [[nodiscard]] LocalScreens localScreens() const;
  void putAwayFieldMenus();
  // How the field animates: running, resting behind the game menu, in a battle or frozen
  // (field_clock.hpp).
  [[nodiscard]] FieldClock fieldClock() const;
  // A screen, a scene or a battle that stops the field, the menus aside.
  [[nodiscard]] bool screenStops() const;
  // The screens besides a battle that stop the field.
  [[nodiscard]] bool otherScreenStops() const;
  // The screens that hold the player while the world's clock runs on.
  [[nodiscard]] bool heldScreenOpen() const;
  // What keeps the game from being saved as it is now (a battle, a script, a scene), or empty when
  // the field is free.
  [[nodiscard]] std::string_view busyWith() const;
  // Keeps a snapshot of the game while the field is free, every few seconds, for a bug report
  // made while it is not.
  void keepFieldSnapshot(double frameSeconds);
  // The evolution notices for this frame: the cancel prompt and the short-life warning.
  void publishEvolutionNotice(double frameSeconds);
  [[nodiscard]] bool partnerLifeShort() const;
  // The sulking partner's butterfly (butterfly.c), shown or taken away.
  void showButterfly(bool partnerNormal, const session::GameSession& session);
  // The shop job's progress bar (shop_job_bar.hpp), published when what it shows changed.
  void publishShopJob();
  // The danger alert's marks (danger_alert.hpp), published when they changed.
  void publishDangerMarks(bool fieldRunning, const assets::DigimonTable* species);
  void publishBattleSystem();
  [[nodiscard]] bool battleSystemSwitchable() const;
  // Publishes hud.minimap_allowed when it changes.
  // Draws the minimap of the map's collision and of the step cells that change the map now again
  // (on entering a map, after a preview swapped it in place or a trigger changed those cells).
  void refreshMinimap();
  void publishMinimapAllowed(const MinimapScene& scene);
  // The enemies the minimap marks now: none while minimap_enemies is off.
  [[nodiscard]] std::vector<ui::MinimapMarker> minimapEnemyMarkers();
  // The items lying on the ground the minimap marks now: none while minimap_items is off.
  [[nodiscard]] std::vector<ui::MinimapMarker> minimapItemMarkers() const;
  // Shows the story lock's message in the dialog, unless the dialog is on screen already.
  // Opens the island map over the field, with the maps the player has visited.
  void openWorldMap();
  // warp("<map> [exit]"): a map change to that map's exit, as a script's.
  void warpTo(std::string_view where);
  void showLockNotice(const std::string& textKey);
  // The pause menu's quick save (apps/docs/architecture/save-and-load.md, 3.8): writes the game to
  // its home slot, or the first empty manual slot for a playthrough that never saved; a notice
  // when there is no room or the write fails. The save indicator follows the write itself.
  // Whether the game was written.
  bool quickSave();
  // The bulk trades (bulk_amount.hpp), on the trader's screen, the card shop and the pause menu.

  PlayContext context_;
  GameStart game_;
  std::unique_ptr<FieldScene> scene_;
  RulesetSpecies species_;
  ModeOptions modeOptions_;
  FreeExploration freeExploration_;
  FieldBattleGround battleGround_;
  BattleScreen battleScreen_;
  StorySceneGlue storyScenes_;
  // The naming box the story's renaming opens, when the ruleset has the new game's scene.
  std::unique_ptr<NamingBox> namingBox_;
  FeedScene feedScene_;
  FieldToilet fieldToilet_;
  FieldPoop fieldPoop_;
  FieldStoryProps storyProps_;
  BossArrivalScene bossArrival_;
  PartnerMenu partnerMenu_;
  PartnerMenuController partnerMenuRoutes_;
  // The evolution requirements on the pause menu's chart (an engine improvement).
  ChartRequirements chartRequirements_;
  FieldHud fieldHud_;
  // The enemies on the minimap (an engine improvement, minimap_enemies): whether they show and
  // the fighting sections of the map's script.
  bool minimapEnemiesShown_ = true;
  std::optional<MinimapEnemyFinder> minimapEnemies_;
  // Whether the minimap marks the items on the ground (an engine improvement, minimap_items).
  bool minimapItemsShown_ = true;
  // The shop job's progress bar (an engine improvement) and what it last published.
  ShopJobBar shopJobBar_;
  std::optional<ShopJobBarView> publishedShopJob_;
  std::optional<DangerMarks> publishedDanger_;
  SleepScreen sleepScreen_;
  SaveMachine saveMachine_;
  // The story's textboxes, when the game runs the story.
  std::optional<StoryTextbox> storyTextbox_;
  std::unique_ptr<StoryFieldLink> storyLink_;
  std::function<bool(std::string_view to)> coopMapGate_;
  EvolutionScene evolutionScene_;
  DeathScene deathScene_;
  bool deathScript_ = false;
  EndingScene endingScene_;
  EggBoxScreen eggBoxScreen_;
  // The improved shop job's rules panel and counter (game::shop_job).
  ShopJobRulesPanel shopJobRules_;
  ShopHaggleScreen shopHaggleScreen_;
  // The rules panel's tiers and bonus icon for the HUD bar, read once (they come from the rules).
  std::optional<ShopJobRulesView> shopJobBonus_;
  // The improved job's perfect score while its bar shows (publishShopJob).
  std::optional<std::int64_t> shopJobTop_;
  GymScreen gymScreen_;
  ShopScreen shopScreen_;
  DevMenuScreen devMenu_;
  ItemKeeperScreen itemKeeperScreen_;
  DiscardScreen discardScreen_;
  JukeboxScreen jukeboxScreen_;
  TournamentScheduleScreen scheduleScreen_;
  TournamentBracketScreen bracketScreen_;
  TournamentMatchScreen matchScreen_;
  TradeScreen tradeScreen_;
  BulkTrades bulkTrades_;
  Composition& composition_;
  WorldMapScreen worldMapScreen_;
  std::optional<game::coop::PlayerId> coopGoTo_;
  // The rain's and the wind's sound under the weather (an engine improvement).
  std::unique_ptr<WeatherAmbience> weatherAmbience_;
  // The season last published to the menus (SeasonNameSetting).
  std::optional<std::string_view> seasonShown_;
  CardShopScreen cardShopScreen_;
  MeritShopScreen meritShopScreen_;
  MoneyBoxScreen moneyBoxScreen_;
  FieldItemsScreen fieldItemsScreen_;
  // The poop cleanup on the field; none without the session's poop care.
  std::unique_ptr<FieldCare> fieldCare_;
  // The numbers over the partner the story's deal_damage shows on the field.
  std::optional<FieldNumbers> fieldNumbers_;
  AwardScreen awardScreen_;
  PraiseScoldCall praiseScold_;
  FishingScreen fishingScreen_;
  CurlingScreen curlingScreen_;
  std::uint32_t mapSerial_ = 0;
  // The step cells the minimap paints as exits (Field::stepExits when it was last drawn).
  std::vector<std::int32_t> minimapStepExits_;
  // Whether a battle ran last frame: its end may change the bag, the money and the partner.
  bool battleRanLastFrame_ = false;
  // The guest's field holds for the host's battle (holdForCoopBattle).
  bool coopBattleHold_ = false;
  bool worldShared_ = false;
  bool evolutionRanLastFrame_ = false;
  // The play options (applyPlayOptions): skip the evolution's scene on confirm or cancel, and the
  // options that change the running game's rules.
  bool skipEvolution_ = false;
  bool holdToCancelEvolution_ = true;
  game::battle::CoopLevel coopLevel_ = game::battle::CoopLevel::Standard;
  RuleOptions ruleOptions_;
  // What hud.minimap_allowed last said (minimap_setting.hpp: minimapAllowed); nothing before the
  // first frame publishes it.
  std::optional<bool> minimapAllowed_;
  // Whether a command changed what the script warps' guards read (the partner's menu).
  bool guardFactsChanged_ = false;
  // Whether this tick gave the field the player's walk (tick).
  bool fieldWalks_ = false;
  // Whether the field's game time ran on the last update (fieldRunning).
  bool fieldRunning_ = false;
  // Whether the dialog on screen asks to go back to the title screen.
  bool toTitleAsked_ = false;
  bool toTitle_ = false;
  // Whether the dialog on screen asks to save and quit the game.
  bool quitAsked_ = false;
  bool quitGame_ = false;
  // PlayStart::coop and PlayStart::coopGuest of the start that built this game.
  bool coopGame_ = false;
  bool coopGuest_ = false;
  // The DS format's panel holds the menus while the field runs on (setPanelPlay).
  bool panelPlay_ = false;
  // The map edits this tick's scripts made, for co-op to share (takeCoopWorld).
  std::vector<game::coop::WorldEdit> coopMapEdits_;
  CoopContacts coopContacts_;
  bool fieldTookConfirm_ = false;
  // What other players' story changes do to this map's NPCs, and the map heads' spawns it reads
  // (field/npc_spawns, read on the first change).
  CoopNpcPresence coopNpcs_;
  CoopNpcMirror coopNpcMirror_;
  std::optional<std::vector<game::field::NpcSpawnRule>> npcSpawns_;
  // Whether the dialog on screen is the story lock's message.
  bool lockNoticeShown_ = false;
  std::optional<MovieMoment> movieRequest_;
  // Built once the HUD's settings are in, before its document is shown.
  std::optional<SaveIndicator> saveIndicator_;
  // The evolution notices (evolution_notice.hpp) and the timer info option, on unless turned off.
  std::optional<EvolutionNotice> evolutionNotice_;
  LifeWarning lifeWarning_;
  bool evolutionTimerInfo_ = true;
  std::optional<std::int64_t> lifeCheckedHour_;
  bool lifeShort_ = false;
  // The last save of a free field (keepFieldSnapshot) and the real seconds since it was taken.
  std::optional<game::save::SaveFile> fieldSnapshot_;
  double snapshotSeconds_ = 0.0;
};

} // namespace dwe::app
