#pragma once

#include <Curling.hpp>
#include <SessionSystem.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace dwe::session {

class StoryAdapter;

struct CurlingAdapterDesc {
  // The story (the opponent it picked, the result it reads); it must outlive the adapter.
  StoryAdapter* story = nullptr;
};

// The stones game the story starts (call_partner_routine 1: kar.c: KAR_start): the match against
// the opponent in the story's opponent variable, and its result in the result variable when it is
// over (KAR_finishMatch). The app draws it and gives it the buttons.
class CurlingAdapter final : public SessionSystem {
public:
  explicit CurlingAdapter(CurlingAdapterDesc desc) : desc_{desc} {}

  core::Result<void> readRules(const ruleset::Ruleset& rules) override;

  // Whether the ruleset has the stones game.
  [[nodiscard]] bool enabled() const { return rules_.has_value(); }
  // KAR_start: a match from the start. Fails when there are no rules or no story.
  core::Result<void> begin(GameSession& session);
  // The stones game's rules, nullptr without them.
  [[nodiscard]] const game::curling::CurlingRules* rules() const {
    return rules_ ? &*rules_ : nullptr;
  }
  [[nodiscard]] const game::curling::Match* match() const { return match_ ? &*match_ : nullptr; }
  // The target's rings and the map objects that light them, none without rules.
  [[nodiscard]] std::span<const game::curling::Ring> rings() const {
    return rules_ ? std::span<const game::curling::Ring>{rules_->rings}
                  : std::span<const game::curling::Ring>{};
  }
  // KAR_renderScene: where the throwers' hands are drawn this frame, the held stones' place;
  // nothing when no match runs.
  void setHands(game::curling::Point player, game::curling::Point opponent) {
    if (match_) {
      match_->setHands(player, opponent);
    }
  }
  // One frame of the original (20 a second); nothing when no match runs.
  std::span<const game::curling::CurlingEvent> play(GameSession& session,
                                                    const game::curling::CurlingButtons& buttons);
  // KAR_finishMatch: writes the result where the story reads it and ends the match. The result.
  core::Result<std::int32_t> finish();
  // A curling cup's match (apps/docs/modding/collections.md#curling-cups): against `opponent`,
  // and kept off the story. Fails when there are no rules.
  core::Result<void> beginCup(GameSession& session, game::curling::Opponent opponent);
  // Ends a cup's match: both scores, the player's first; the story is left as it was.
  core::Result<std::array<std::int32_t, 2>> finishCup();

private:
  CurlingAdapterDesc desc_;
  std::optional<game::curling::CurlingRules> rules_;
  std::optional<game::curling::Match> match_;
};

} // namespace dwe::session
