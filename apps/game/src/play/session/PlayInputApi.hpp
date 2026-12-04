#pragma once

#include <dwe/input/input_state.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "dev/control/ControlHost.hpp"
#include "dev/control/ControlRequest.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettingRoutes.hpp"
#include "player_commands.hpp"
#include "state_trace.hpp"
#include "story_set_command.hpp"
#include "story_state_json.hpp"

namespace dwe::app {

// The player's buttons and keys for the screens the game runs.
class PlayInputs {
public:
  explicit PlayInputs(PlayParts& parts) : parts_(parts) {}

  // Feeds the story's textboxes the player's keys, once per tick while no menu takes them.
  void pressStory(const PlayerCommands& commands, const input::InputState& pointerInput);
  // Feeds the battle the buttons it reads outside its document: `extra`, the original's square,
  // calls the finisher.
  void pressBattle(const input::InputState& input);
  // The item keeper's, the discard menu's and the trade menu's buttons the menus do not navigate
  // with (move by tens, move all, the jump to the ends, the description), and the confirm button
  // held for a chest's notice.
  void pressItemKeeper(const input::InputState& input);
  // The partner menu's buttons the menus do not navigate with: `extra` opens the tech help.
  void pressPartnerMenu(const input::InputState& input);
  // Free exploration's chooser: `settings` (Escape, F10, the pad's Back) stays, as cancel does.
  void pressDestinationChoice(const input::InputState& input) const {
    parts_.scenes.freeExploration.pressSettings(input.wasPressed("settings"));
  }
  // The stones game's arrows and confirm button, while it runs.
  void pressCurling(const input::InputState& input) { parts_.field.curlingScreen.press(input); }
  // The island map's key (world_map.hpp): opens the map when `canOpen` (the player walks freely and
  // no window, pause or fade holds the game) and the option allows it, or closes it.
  void pressWorldMap(const input::InputState& input, bool canOpen);
  void type(std::string_view text, bool enter);
  // The player's page of the pause menu, published just before the menu shows (Tab, Esc, the
  // HUD's button), so it draws it once as it opens (#221).
  void preparePauseMenu() { parts_.hud.partnerMenu.publishPlayer(true); }
  // F2 with the developer tools on: opens the developer menu (dev_menu_screen.hpp) over the field,
  // or closes it. Nothing while another menu or screen is up.
  void toggleDevMenu();

private:
  void openWorldMap();

  PlayParts& parts_;
};

// The remote control's and the tracer's hold on the game (dev/control).
class PlayControls {
public:
  explicit PlayControls(PlayParts& parts) : parts_(parts) {}

  // Where the characters and the battle's fighters stand after this tick, and the buttons held in
  // it, for --trace (state_trace.hpp).
  [[nodiscard]] TraceFrame traceFrame(std::uint64_t tick, const input::InputState& input) const;
  // The control channel's reload_map (MapEntry::reloadMap): the current map read again from the
  // packs and entered again, by `exit` or where the player stands, and the story's modules and
  // patches read again on its next section (the story's state kept). Refused during a battle or
  // while a story section runs (mapEditable).
  core::Result<void> reloadMap(std::optional<std::int32_t> exit);
  // Why the map editor's commands may not change the map now: a battle runs, or a story script or
  // section runs; nothing when they may.
  [[nodiscard]] core::Result<void> mapEditable() const;
  // Whether a story script or section runs or is about to start.
  [[nodiscard]] bool storyBusy() const { return playing::storyBusy(parts_); }
  // The control channel's preview_map (MapPreviewer::previewMap): `text` over the map's data and
  // patches, with the rights of `pack` when it names a mounted pack (no base rights otherwise).
  // Refused as mapEditable says. True when the map was entered again.
  core::Result<bool> previewMap(const std::string& mapId, std::string text,
                                const std::optional<std::string>& pack);
  // The control channel's preview_clear (MapPreviewer::clearPreview); false without a preview.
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

private:
  PlayParts& parts_;
};

// The game's mode, its options and the movies it asks for.
class PlayModes {
public:
  explicit PlayModes(PlayParts& parts) : parts_(parts), settingRoutes_(parts) {}

  // Takes the UI's commands the routes do not take yet; false for any other.
  bool handle(const ui::UiCommand& command);
  // Applies the play options of the user's settings (quick battle start, skip the evolution, a
  // cancel closes a choice and the rules' options: rule_options.hpp) after one of them changed.
  void applyPlayOptions() { playing::applyPlayOptions(parts_); }
  // A co-op guest's own partner (#451): the egg choice after the last life follows the guest's
  // variant, as in its own game, not the host's.
  void followOwnVariant(const game::modes::GameMode* own);
  void changeBattleSystem(std::string_view name);
  bool refusesFixedOption(const ui::UiCommand& command);
  [[nodiscard]] UserSettings playSettings() const { return playing::playSettings(parts_); }
  [[nodiscard]] const std::string& modeId() const;
  // The co-op difficulty the battles this game runs scale their enemies by (coop_difficulty).
  [[nodiscard]] game::battle::CoopLevel coopLevel() const { return parts_.rules.coopLevel; }
  // The movie the game asks the app for (main.c: main): ED2 once a game saved after the ending is
  // loaded (MAIN_STATE 2, asked as the session is created), EDR once routine 53 ends the game
  // (MAIN_STATE 3). Taking the request clears it.
  void requestMovie(MovieMoment moment) { parts_.flags.movieRequest = moment; }
  [[nodiscard]] std::optional<MovieMoment> takeMovieRequest() {
    return std::exchange(parts_.flags.movieRequest, std::nullopt);
  }
  // A movie over this game holds its music, and lets it go once over (main.c: main, finalizeMusic
  // and initializeMusic around playMovie; session::SessionMusic::holdForMovie).
  void holdMusicForMovie(bool hold);

private:
  PlayParts& parts_;
  PlaySettingRoutes settingRoutes_;
};

} // namespace dwe::app
