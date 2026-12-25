#include <CardDeck.hpp>
#include <Ruleset.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view DeckSectionText = "the card_deck section";
constexpr std::string_view DecksKey = "decks";
constexpr std::string_view NameLengthKey = "name_length";
constexpr std::string_view MaxCopiesKey = "max_copies";
constexpr std::string_view MinCreaturesKey = "min_creatures";
constexpr std::string_view AutoKey = "auto";
constexpr std::string_view LevelsKey = "levels";
constexpr std::string_view OptionsKey = "options";
constexpr std::string_view EvolvesKey = "evolves";
constexpr std::string_view TypesKey = "types";
constexpr std::string_view CopiesKey = "copies";
constexpr std::string_view EvolveEffectsKey = "evolve_effects";
constexpr std::array<std::string_view, LevelCount> LevelKeys{"first", "armor", "second", "third"};
constexpr std::string_view OneOrMore = "{} must be 1 or more";

std::int32_t countAt(YamlReader& reader, const YamlNode& row, std::string_view key) {
  const YamlNode& node = reader.field(row, key);
  const auto count = reader.integer<std::int32_t>(node);
  if (reader.ok() && (count < 0 || count > static_cast<std::int32_t>(DeckSize))) {
    reader.fail(node, "a deck has 30 cards");
  }
  return count;
}

std::vector<EvolveEffect> readEffects(YamlReader& reader, const YamlNode& row) {
  std::vector<EvolveEffect> effects;
  for (const auto effect : assets::integers<std::uint8_t>(reader, row, EvolveEffectsKey)) {
    if (reader.ok() && effect >= EvolveEffectCount) {
      reader.fail(row, "there is no such evolve effect");
    }
    effects.push_back(static_cast<EvolveEffect>(effect));
  }
  return effects;
}

AutoDeckRules readAuto(YamlReader& reader, const YamlNode& row) {
  AutoDeckRules fill;
  if (!reader.expectKeys(
          row, AutoKey,
          {LevelsKey, OptionsKey, EvolvesKey, TypesKey, CopiesKey, EvolveEffectsKey})) {
    return fill;
  }
  const YamlNode& levels = reader.field(row, LevelsKey);
  if (reader.expectKeys(levels, LevelsKey,
                        {LevelKeys[0], LevelKeys[1], LevelKeys[2], LevelKeys[3]})) {
    std::ranges::transform(LevelKeys, fill.levels.begin(),
                           [&](std::string_view key) { return countAt(reader, levels, key); });
  }
  fill.options = countAt(reader, row, OptionsKey);
  fill.evolves = countAt(reader, row, EvolvesKey);
  fill.types = assets::integers<std::int32_t>(reader, row, TypesKey);
  if (reader.ok() && (fill.types.empty() || std::ranges::min(fill.types) < 1)) {
    reader.fail(row, "types needs a share of 1 or more for each type");
  }
  fill.copies = assets::positiveInteger(reader, row, CopiesKey, OneOrMore);
  fill.evolveEffects = readEffects(reader, row);
  return fill;
}

} // namespace

core::Result<CardDeckRules> parseCardDeckRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  CardDeckRules rules;
  if (reader.expectKeys(root, DeckSectionText,
                        {DecksKey, NameLengthKey, MaxCopiesKey, MinCreaturesKey, AutoKey})) {
    rules.decks =
        static_cast<std::size_t>(assets::positiveInteger(reader, root, DecksKey, OneOrMore));
    rules.nameLength =
        static_cast<std::size_t>(assets::positiveInteger(reader, root, NameLengthKey, OneOrMore));
    rules.maxCopies = assets::positiveInteger(reader, root, MaxCopiesKey, OneOrMore);
    rules.minCreatures = countAt(reader, root, MinCreaturesKey);
    rules.fill = readAuto(reader, reader.field(root, AutoKey));
  }
  return reader.finish(std::move(rules), section.file);
}

} // namespace dwe::game::card_duel
