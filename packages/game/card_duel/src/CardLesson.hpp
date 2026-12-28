#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelMatch.hpp>
#include <CoreError.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ruleset {
struct Section;
}

// rules/<id>/card_lesson.yaml: the duel that teaches how to play, with its decks in order and the
// line said at each step (docs/modules/game/card_duel.md#the-lesson).
namespace dwe::game::card_duel {

inline constexpr std::string_view CardLessonSectionName = "card_lesson";

// What a step asks of the player: to read the line, or one move.
enum class LessonAct : std::uint8_t { Read, Place, Charge, Evolve, Attack, Support };

struct LessonStep {
  // The line (card_duel.lesson.<line>) and the part of the table it speaks of, empty for none.
  std::string line;
  std::string zone{};
  // The duel's turn the line is said in.
  std::uint16_t turn = 1;
  LessonAct act = LessonAct::Read;
  // The card of the move, for every act but Read and Attack.
  std::optional<CardId> card = std::nullopt;
  std::uint8_t attack = 0;
};

struct CardLesson {
  std::uint64_t seed = 0;
  std::uint8_t skill = 0;
  // The preset deck whose seat and way of playing the teacher has.
  std::uint16_t teacher = 0;
  // Both decks as they are drawn: the player's and the teacher's.
  std::vector<CardId> playerDeck;
  std::vector<CardId> teacherDeck;
  std::vector<LessonStep> steps;
  // The line said once the duel is over.
  std::string ending;
};

[[nodiscard]] core::Result<CardLesson> parseCardLesson(const ruleset::Section& section);

// The lesson's duel: the player first, nothing shuffled. An error when the pack lacks the
// teacher's deck.
[[nodiscard]] core::Result<MatchSetup> lessonMatch(const CardLesson& lesson,
                                                   const CardDuelData& data);

} // namespace dwe::game::card_duel
