#pragma once

#include <InputState.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "dev/control/ControlHost.hpp"
#include "dev/control/ControlRequest.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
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
  // The care menu's key (care_menu.hpp): opens the menu over the field when `canOpen`, as the
  // island map's, and the option allows it.
  void pressCare(const input::InputState& input, bool canOpen);
  void type(std::string_view text, bool enter);
  // The player's page of the pause menu, published just before the menu shows (Tab, Esc, the
  // HUD's button), so it draws it once as it opens (#221).
  void preparePauseMenu() { parts_.hud.partnerMenu.publishPlayer(true); }
  // The developer menu's keys (Ctrl+Shift+F9), with the developer tools on: opens it over the
  // field, or closes it. Nothing while another menu or screen is up.
  void toggleDevMenu();
  // The developer menu handed a line to the console: its answer follows with the values it left.
  void devMenuLineSent() { parts_.menus.devMenu.lineSent(); }

private:
  void leaveWithEscape();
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
  // the code sent in place of the packs' (StoryModules::stageSection); refused while a story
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
  explicit PlayModes(PlayParts& parts) : parts_(parts) {}

  // Applies the play options of the user's settings (quick battle start, skip the evolution, a
  // cancel closes a choice and the rules' options: rule_options.hpp) after one of them changed.
  void applyPlayOptions() { playing::applyPlayOptions(parts_); }
  // A co-op guest's own partner (#451): the egg choice after the last life follows the guest's
  // variant, as in its own game, not the host's.
  void followOwnVariant(const game::modes::GameMode* own);
  // A co-op guest plays the options that change the game as its host does.
  void followHostOptions(std::span<const game::modes::OptionPin> host);
  void changeBattleSystem(std::string_view name);
  // Whether the session autosaves (the autosave option, GameRuleOptions).
  void setAutosaveEnabled(bool on);
  bool refusesFixedOption(const ui::UiCommand& command);
  [[nodiscard]] UserSettings playSettings() const { return playing::playSettings(parts_); }
  [[nodiscard]] const std::string& modeId() const;
  // The co-op difficulty the battles this game runs scale their enemies by (coop_difficulty).
  [[nodiscard]] game::battle::CoopLevel coopLevel() const { return parts_.rules.coopLevel; }
  // Whether the game loaded is one saved after the ending: ED2 plays before its field (main.c:
  // main, MAIN_STATE 2). Routine 53's end of the game is published as GameEnded (MAIN_STATE 3).
  [[nodiscard]] bool loadedFinishedGame() const { return parts_.flags.loadedFinishedGame; }
  // A movie over this game holds its music, and lets it go once over (main.c: main, finalizeMusic
  // and initializeMusic around playMovie; session::SessionMusic::holdForMovie).
  void holdMusicForMovie(bool hold);

private:
  PlayParts& parts_;
};

} // namespace dwe::app
