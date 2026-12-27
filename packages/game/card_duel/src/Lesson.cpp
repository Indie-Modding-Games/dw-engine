#include <CardDuelRules.hpp>
#include <CardLesson.hpp>
#include <Ruleset.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <iterator>

namespace dwe::game::card_duel {
namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view LessonText = "the card_lesson section";
constexpr std::string_view StepText = "a step of the lesson";
constexpr std::array<std::string_view, 6> ActNames{"read",   "place",  "charge",
                                                   "evolve", "attack", "support"};

std::vector<CardId> lessonDeck(YamlReader& reader, const YamlNode& root, std::string_view key) {
  auto cards = assets::integers<CardId>(reader, root, key);
  if (reader.ok() && cards.size() != DeckSize) {
    reader.fail(root, std::format("{} must have {} cards", key, DeckSize));
  }
  return cards;
}

LessonAct actOf(YamlReader& reader, const YamlNode& node) {
  const auto* const found = std::ranges::find(ActNames, reader.text(node));
  if (found == ActNames.end()) {
    reader.fail(node, "do must be read, place, charge, evolve, attack or support");
    return LessonAct::Read;
  }
  return static_cast<LessonAct>(std::distance(ActNames.begin(), found));
}

LessonStep stepOf(YamlReader& reader, const YamlNode& row) {
  LessonStep step;
  if (!reader.expectKeys(row, StepText, {"turn", "line"}, {"zone", "do", "card", "attack"})) {
    return step;
  }
  step.turn = reader.integer<std::uint16_t>(reader.field(row, "turn"));
  step.line = reader.text(reader.field(row, "line"));
  if (row.find("zone") != nullptr) {
    step.zone = reader.text(reader.field(row, "zone"));
  }
  if (const YamlNode* act = row.find("do")) {
    step.act = actOf(reader, *act);
  }
  step.card = reader.optionalInteger<CardId>(row, "card");
  step.attack = reader.optionalInteger<std::uint8_t>(row, "attack").value_or(0);
  const bool needsCard = step.act != LessonAct::Read && step.act != LessonAct::Attack;
  if (reader.ok() && needsCard != step.card.has_value()) {
    reader.fail(row, needsCard ? "this move needs its card" : "only a move with a card has one");
  }
  if (reader.ok() && step.attack >= AttackCount) {
    reader.fail(row, "attack must be 0, 1 or 2");
  }
  return step;
}

} // namespace

core::Result<CardLesson> parseCardLesson(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  CardLesson lesson;
  if (!reader.expectKeys(
          root, LessonText,
          {"seed", "skill", "teacher", "player_deck", "teacher_deck", "steps", "ending"})) {
    return std::unexpected{reader.error(section.file)};
  }
  lesson.seed = reader.integer<std::uint64_t>(reader.field(root, "seed"));
  lesson.skill = reader.integer<std::uint8_t>(reader.field(root, "skill"));
  lesson.teacher = reader.integer<std::uint16_t>(reader.field(root, "teacher"));
  lesson.playerDeck = lessonDeck(reader, root, "player_deck");
  lesson.teacherDeck = lessonDeck(reader, root, "teacher_deck");
  lesson.ending = reader.text(reader.field(root, "ending"));
  for (const YamlNode& row : reader.sequence(reader.field(root, "steps"), "steps")) {
    lesson.steps.push_back(stepOf(reader, row));
    const auto count = lesson.steps.size();
    if (count > 1 && lesson.steps[count - 1].turn < lesson.steps[count - 2].turn) {
      reader.fail(row, "the steps must follow the turns");
    }
  }
  return reader.finish(lesson, section.file);
}

core::Result<MatchSetup> lessonMatch(const CardLesson& lesson, const CardDuelData& data) {
  const DeckDef* teacher = data.deck(lesson.teacher);
  if (teacher == nullptr) {
    return core::fail(std::format("the pack lacks the teacher's deck {}", lesson.teacher));
  }
  MatchSetup setup;
  setup.duel.seed = lesson.seed;
  setup.duel.firstPlayer = 0;
  setup.duel.rules.openingShufflePasses = 0;
  setup.duel.sides.at(1) = sideOf(*teacher);
  std::ranges::copy_n(lesson.playerDeck.begin(), DeckSize, setup.duel.sides.at(0).deck.begin());
  std::ranges::copy_n(lesson.teacherDeck.begin(), DeckSize, setup.duel.sides.at(1).deck.begin());
  setup.human = 0;
  setup.skill = skillTier(lesson.skill);
  return setup;
}

} // namespace dwe::game::card_duel
