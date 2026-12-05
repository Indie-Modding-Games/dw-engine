#pragma once

#include <StoryOrders.hpp>
#include <StoryPorts.hpp>
#include <StoryRunner.hpp>
#include <StorySectionRules.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::ruleset {
class Random;
} // namespace dwe::ruleset

namespace dwe::session {

class GameSession;

// The story orders' view of the story's state (script_interp.c: isTriggerSet, setTrigger,
// unsetTrigger, readPStat and writePStat).
class StoryStateLink final : public game::story::StoryStatePort {
public:
  explicit StoryStateLink(game::story::StoryState& state) : state_(&state) {}

  [[nodiscard]] std::int64_t triggerCount() const override { return state_->triggerCount(); }
  [[nodiscard]] std::int64_t variableCount() const override { return state_->variableCount(); }
  [[nodiscard]] core::Result<bool> trigger(std::int64_t trigger) const override;
  core::Result<void> setTrigger(std::int64_t trigger, bool set) override;
  [[nodiscard]] core::Result<std::int64_t> variable(std::int64_t variable) const override;
  core::Result<void> setVariable(std::int64_t variable, std::int64_t value) override;

private:
  game::story::StoryState* state_;
};

// The session's random numbers as the original's rand() gave them, 0 to 0x7FFF (math.c:5:
// randomLimit draws from it). Bound to the session at each tick, the only time scripts run.
class StoryRandomRelay final : public game::story::StoryRandomPort {
public:
  void bind(ruleset::Random& source) { source_ = &source; }
  std::int64_t next() override;

private:
  ruleset::Random* source_ = nullptr;
};

// The VM is built before any session, so its sound orders go through here to the session's sound
// slots of the tick (GameSession::sound()); none bound, or a silent session, plays nothing.
class StorySoundRelay final : public game::story::SoundPort {
public:
  void bind(game::story::SoundPort* target) { target_ = target; }
  void playSound(std::int64_t slot, std::int64_t sound) override;

private:
  game::story::SoundPort* target_ = nullptr;
};

// The same for the music orders and the session's music (GameSession::music()).
class StoryMusicRelay final : public game::story::MusicPort {
public:
  void bind(game::story::MusicPort* target) { target_ = target; }
  void playBgm(std::int64_t font) override;
  void resetBgm() override;
  void enterMap() override;
  void mapHeadDone() override;

private:
  game::story::MusicPort* target_ = nullptr;
};

// The roaming rares' rolls (StorySectionRules::roamingRares) the option roaming_rare_chance tunes.
class StoryRoamingRares final : public game::story::StoryRollPort {
public:
  // The runner tells which section rolls; it must outlive this.
  explicit StoryRoamingRares(const std::optional<game::story::StoryRunner>& runner)
      : runner_{&runner} {}

  [[nodiscard]] std::optional<game::story::TunedRoll> tuned(std::int64_t variable,
                                                            std::int64_t highest) const override;
  void follow(std::vector<RoamingRareRoll> rolls) { rolls_ = std::move(rolls); }
  // The chance in 100 that a roaming rare's roll places it; nothing rolls as the original.
  void setChance(std::optional<std::int32_t> percent) { chance_ = percent; }

private:
  const std::optional<game::story::StoryRunner>* runner_;
  std::vector<RoamingRareRoll> rolls_;
  std::optional<std::int32_t> chance_;
};

// The ports the story's orders reach the session through, bound to it at each tick.
struct StorySessionPorts {
  explicit StorySessionPorts(const std::optional<game::story::StoryRunner>& runner)
      : roaming{runner} {}

  void bind(GameSession& session);

  StoryRandomRelay random;
  StorySoundRelay sound;
  StoryMusicRelay music;
  StoryRoamingRares roaming;
};

} // namespace dwe::session
