#pragma once

#include <FieldParts.hpp>
#include <RaiseTable.hpp>
#include <ScreenSettings.hpp>
#include <VirtualFileSystem.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "battle_speed.hpp"
#include "bug_report.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "gym/training/GymGate.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"

namespace dwe::game::fishing {
class Fishing;
} // namespace dwe::game::fishing

namespace dwe::app {

// What the app reads of the game being played: the field, the fades, the session and the partner.
class PlayView {
public:
  explicit PlayView(PlayParts& parts) : parts_(parts) {}

  [[nodiscard]] FieldFeature& scene() { return *parts_.core.scene; }
  [[nodiscard]] const FieldFeature& scene() const { return *parts_.core.scene; }
  // Counts a tick of play time (GameSession::countPlayTime, clock.c: tickPlaytime): the app calls
  // it on every tick of a played game but the paused ones and those of a movie, menus, battles and
  // scenes included.
  void countPlayTime(double seconds) {
    parts_.core.game.session->progress().countPlayTime(seconds);
  }
  // How much the map change's or the sleep's fade takes away from the screen, from 0 to 1.
  [[nodiscard]] float fadeLevel() const { return playing::fadeLevel(parts_); }
  // How much white the story's fade to white adds to the screen, from 0 to 1.
  [[nodiscard]] float whiteLevel() const { return parts_.scenes.storyProps.whiteness(); }
  // What the fight on screen asks of a quick battle's speed (battle_speed.hpp).
  [[nodiscard]] BattleSpeedMoment battleSpeedMoment() const {
    return {.fighting = parts_.scenes.battleScreen.fighting(),
            .reacting = parts_.scenes.battleScreen.reacting()};
  }
  // Whether the field ran on the last update: false while a menu, a talk, a fade or a battle stops
  // its game time, as the field HUD's panels hide (the co-op tag hides with them).
  [[nodiscard]] bool fieldRunning() const { return parts_.flags.fieldRunning; }
  // Whether the save indicator is on screen, so the app draws its figure this frame.
  [[nodiscard]] bool saveIndicatorShown() const {
    return parts_.notices.saveIndicator && parts_.notices.saveIndicator->shown();
  }
  // Saves the game to a slot (AppFlow, for a new game's slot).
  [[nodiscard]] core::Result<void> saveTo(game::save::SlotId slot) const {
    return parts_.core.game.session->saves().save(slot);
  }
  // The game's session: co-op tells it the world's clock (coop_training.hpp).
  [[nodiscard]] session::GameSession& gameSession() { return *parts_.core.game.session; }
  // The partner's status as the status page shows it (partner.* settings).
  [[nodiscard]] screens::ScreenSettings partnerStatus() const;
  // The story's triggers and variables, when the game runs the story (autotest's story.* settings).
  [[nodiscard]] const game::story::StoryState* storyState() const;
  [[nodiscard]] std::string_view partnerSpecies() const {
    return parts_.core.game.session->partner().state().species;
  }
  [[nodiscard]] std::string drawnPartnerSpecies() const {
    return parts_.core.scene->parts().actors.speciesModels.drawnSpeciesOf(partnerSpecies());
  }
  [[nodiscard]] const game::partner::Conditions& partnerConditions() const {
    return parts_.core.game.session->partner().state().conditions;
  }
  // The game's raise table with its ruleset's species patches: where the status portrait places a
  // form the patches add (the hidden content), which the disc's table lacks, and a form with no
  // row the developer's evolve reaches (an enemy's, a character's), as its stand-in.
  [[nodiscard]] core::Result<assets::RaiseTable>
  raiseTable(const assets::VirtualFileSystem& files) const;
  // A species' size in the field (its patch's field_scale, else 1), which the portrait keeps too.
  [[nodiscard]] float speciesScale(std::string_view species) const {
    return playing::speciesScale(parts_, species);
  }
  // The guest: what its view of the host's battle plays the techniques' effects with.
  [[nodiscard]] const assets::VirtualFileSystem* files() const { return &parts_.core.files; }

private:
  PlayParts& parts_;
};

// What the game holds of the player's input now: the text, the menus, the walk and the screens
// that take the buttons.
class PlayHolds {
public:
  explicit PlayHolds(PlayParts& parts) : parts_(parts) {}

  // What the keyboard typed, for the story's naming box while it is open (takesText).
  [[nodiscard]] bool takesText() const { return playing::takesText(parts_); }
  // Whether the menu button belongs to the game rather than opening the menu: a naming box takes
  // it, and a gym course takes it as the original's cancel.
  [[nodiscard]] bool holdsMenu() const;
  [[nodiscard]] bool devMenuOpen() const { return parts_.menus.devMenu.isOpen(); }
  [[nodiscard]] bool worldMapOpen() const { return parts_.venues.worldMapScreen.isOpen(); }
  // Why the game menu stays shut now (player_menu_gate.hpp: a fade, a script, the dialogue, a
  // battle or scene, the player held), or empty when Tab or the HUD's button opens it.
  [[nodiscard]] std::string_view menuShutBy() const { return playing::menuShutBy(parts_); }
  // Whether a fade runs (fade.c: FADE_PROTECTION, or any other fade darkening the screen): the
  // pause and the pad's Select options wait for its end (utils2.c: handlePause).
  [[nodiscard]] bool fadeProtected() const { return playing::fadeProtected(parts_); }
  // Whether a click on the ground is a walk order now: the last tick gave the field the player's
  // walk and nothing held him (no script or textbox, care scene, map change or screen).
  [[nodiscard]] bool walksByPointer() const { return playing::walksByPointer(parts_); }
  // Whether a click on the ground is the player's, walking or riding.
  [[nodiscard]] bool pointsAtField() const {
    return playing::walksByPointer(parts_) || playing::ridesByPointer(parts_);
  }
  // The fishing holds the player (its rod is out or a notice is up).
  [[nodiscard]] bool fishing() const { return parts_.field.fishingScreen.active(); }
  // Whether a training course runs: Cancel (the touch controls' Back) ends its session.
  [[nodiscard]] bool training() const { return parts_.menus.gymScreen.active(); }
  // The DS format's panel holds the game's menus while the field runs on (the stick walks the
  // partner).
  void setPanelPlay(bool on) { parts_.flags.panelPlay = on; }
  // Batch training (gym_batch.hpp): the sessions a course the story starts runs in a row.
  void setGymSessions(int sessions) {
    parts_.menus.gymScreen.batch().batch().setSessions(sessions);
  }
  void setGymGate(GymGate* gate) { parts_.menus.gymScreen.setGate(gate); }

private:
  PlayParts& parts_;
};

// What a bug report and a co-op guest's return take of the game: what the game is doing now, and a
// save of it (bug_report.hpp).
class PlayReports {
public:
  explicit PlayReports(PlayParts& parts) : parts_(parts) {}

  // What a bug report says of the game now (bug_report.hpp; the app fills in the build and the
  // date).
  [[nodiscard]] BugReportState reportState() const;
  // The save a bug report holds, as a save file's text: the game as it is when it could be saved
  // now, else the last snapshot of a free field (`save` says which, and why); nothing when there is
  // neither.
  [[nodiscard]] std::optional<std::string> reportSave(ReportSave& save) const;
  // The app goes to the background and the system may close it there: writes the game as it is, or
  // the last snapshot of a free field when it cannot be saved now, as the playthrough's recovery
  // point. The player's autosave option turns it off.
  void keepRecoveryPoint() const;
  [[nodiscard]] std::optional<game::save::SaveFile> coopGuestSave() const;
  [[nodiscard]] std::optional<CoopReturnNote> takeCoopReturnNote();
  // The water of the map when it is a fishing map (autotest's fishing.* settings).
  [[nodiscard]] const game::fishing::Fishing* fishingWater() const;

private:
  PlayParts& parts_;
};

} // namespace dwe::app
