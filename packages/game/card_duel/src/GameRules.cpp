#include <CardDuelRules.hpp>
#include <Ruleset.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <string_view>

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionText = "the card_duel section";
constexpr std::string_view StoryKey = "story";
constexpr std::string_view ResultVariableKey = "result_variable";
constexpr std::string_view StarterDeckKey = "starter_deck";
constexpr std::string_view PracticeKey = "practice";
constexpr std::string_view DeckKey = "deck";
constexpr std::string_view SkillKey = "skill";
constexpr std::string_view TrainingKey = "training";
constexpr std::string_view FirstDeckKey = "first_deck";
constexpr std::string_view LastDeckKey = "last_deck";
constexpr std::string_view BitsKey = "bits";
constexpr std::string_view GuideKey = "guide";

template <class Value>
Value read(YamlReader& reader, const YamlNode& parent, std::string_view key) {
  return reader.integer<Value>(reader.field(parent, key));
}

} // namespace

core::Result<CardDuelRules> parseCardDuelRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  CardDuelRules rules;
  if (!reader.expectKeys(root, SectionText, {StoryKey, StarterDeckKey, PracticeKey, TrainingKey},
                         {GuideKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const YamlNode& story = reader.field(root, StoryKey);
  if (reader.expectKeys(story, StoryKey, {ResultVariableKey})) {
    rules.resultVariable = read<std::int64_t>(reader, story, ResultVariableKey);
  }
  rules.starterDeck = read<std::uint16_t>(reader, root, StarterDeckKey);
  const YamlNode& practice = reader.field(root, PracticeKey);
  if (reader.expectKeys(practice, PracticeKey, {DeckKey, SkillKey})) {
    rules.practiceDeck = read<std::uint16_t>(reader, practice, DeckKey);
    rules.practiceSkill = read<std::uint8_t>(reader, practice, SkillKey);
  }
  const auto levels = reader.sequence(reader.field(root, TrainingKey), TrainingKey, TrainingLevels);
  for (std::size_t i = 0; i < levels.size() && i < TrainingLevels; ++i) {
    const YamlNode& level = levels[i];
    if (!reader.expectKeys(level, TrainingKey, {FirstDeckKey, LastDeckKey, SkillKey, BitsKey})) {
      continue;
    }
    TrainingLevel& out = rules.training.at(i);
    out.firstDeck = read<std::uint16_t>(reader, level, FirstDeckKey);
    out.lastDeck = read<std::uint16_t>(reader, level, LastDeckKey);
    out.skill = read<std::uint8_t>(reader, level, SkillKey);
    out.bits = read<std::int32_t>(reader, level, BitsKey);
    if (out.lastDeck < out.firstDeck) {
      reader.fail(level, "last_deck comes before first_deck");
    }
  }
  if (const YamlNode* guide = root.find(GuideKey)) {
    rules.guide = assets::integers<CardId>(reader, root, GuideKey);
    if (reader.ok() && rules.guide.size() != GuideCards) {
      reader.fail(*guide, "guide must have four cards");
    }
  }
  return reader.finish(rules, section.file);
}

AiSkill skillTier(std::uint8_t tier) {
  return AiSkillTiers.at(std::min<std::size_t>(tier, AiSkillTiers.size() - 1));
}

} // namespace dwe::game::card_duel
