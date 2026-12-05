#pragma once

#include <CoreError.hpp>
#include <SessionAudio.hpp>
#include <SessionAutosave.hpp>
#include <SessionCare.hpp>
#include <SessionField.hpp>
#include <SessionParts.hpp>
#include <SessionProgress.hpp>
#include <SessionRuleBook.hpp>
#include <SessionSaves.hpp>
#include <SessionWorldClock.hpp>

#include <memory>
#include <utility>

namespace dwe::session {

// One game session (apps/docs/modules/apps/session.md): the ruleset store, the game clock, the
// partner, the save and the systems that plug in, glued together, as the game and dwe-sim play it.
// Each tick it advances the clock (only while the field runs game time, at the clock's fast-forward
// speed), runs the partner's care and the systems, routes their events (autosaves, the tamer's
// level, rebirth, map changes) and writes a requested autosave. The field is the scene's: the
// session drives it through field().attachField. Each part of its calls lives in its own class:
// saves, autosave, care, activities (sleep and training), the co-op world clock, the player's
// progress, the field, the audio and the rules. It lives behind the pointer create() gives: its
// parts point back to it.
class GameSession {
public:
  // Loads the ruleset with the checks of every system, the species and the save settings.
  static core::Result<std::unique_ptr<GameSession>> create(SessionDesc desc);

  // Starts a new game from the ruleset's new_game section: the clock at its start, the partner, the
  // tamer; the opening's choice, when it ran, gives the partner and the names.
  core::Result<void> startNewGame(const NewGameChoice& choice = {});

  // One tick of the game loop, of real seconds (the menu, which pauses the game, does not tick).
  void tick(double realSeconds);

  // Whether a game was started or loaded.
  [[nodiscard]] bool playing() const;

  // The partner; only while playing().
  template <class Self>
  [[nodiscard]] auto& partner(this Self& self) {
    return std::forward_like<Self&>(self.parts_->state->partner);
  }
  template <class Self>
  [[nodiscard]] auto& clock(this Self& self) {
    return std::forward_like<Self&>(self.parts_->state->clock);
  }
  // The random numbers of the systems besides the partner (an evolution's special roll, a chip's
  // tamer level, the items lost in a defeat), saved with the game. A new game starts them from the
  // seed.
  template <class Self>
  [[nodiscard]] auto& random(this Self& self) {
    return std::forward_like<Self&>(self.parts_->state->random);
  }
  // The game events mods handle (GameHooks.hpp); they fire once ModScripts bound them.
  template <class Self>
  [[nodiscard]] auto& hooks(this Self& self) {
    return std::forward_like<Self&>(self.parts_->hooks);
  }
  template <class Self>
  [[nodiscard]] auto& rules(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->rules);
  }
  template <class Self>
  [[nodiscard]] auto& saves(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->saves);
  }
  template <class Self>
  [[nodiscard]] auto& autosave(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->autosave);
  }
  template <class Self>
  [[nodiscard]] auto& care(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->care);
  }
  // Sleep and training (SessionActivities.hpp).
  template <class Self>
  [[nodiscard]] auto& activities(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->activities);
  }
  template <class Self>
  [[nodiscard]] auto& world(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->world);
  }
  template <class Self>
  [[nodiscard]] auto& progress(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->progress);
  }
  template <class Self>
  [[nodiscard]] auto& field(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->field);
  }
  template <class Self>
  [[nodiscard]] auto& audio(this Self& self) {
    return std::forward_like<Self&>(*self.parts_->audio);
  }

private:
  GameSession(SessionDesc desc, ruleset::RulesetStore store);

  std::unique_ptr<SessionParts, SessionPartsDeleter> parts_;
};

} // namespace dwe::session
