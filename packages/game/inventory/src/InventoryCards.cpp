#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <InventoryCards.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::inventory {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionText = "the cards section";
constexpr std::string_view MaxCopiesKey = "max_copies";
constexpr std::string_view ListedKey = "listed";
constexpr std::string_view FirstKey = "first";
constexpr std::string_view LastKey = "last";
constexpr std::string_view PackKey = "pack";
constexpr std::string_view DrawsKey = "draws";
constexpr std::string_view RarityRollKey = "rarity_roll";
constexpr std::string_view RarityBelowKey = "rarity_below";
constexpr std::string_view LinesKey = "lines";
constexpr std::string_view NewByRarityKey = "new_by_rarity";
constexpr std::string_view FewCopiesKey = "few_copies";
constexpr std::string_view AgainKey = "again";
constexpr std::string_view ManyKey = "many";

std::int32_t cardInteger(YamlReader& reader, const YamlNode& parent, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(parent, key));
}

std::int32_t lineFor(const CardLines& lines, const assets::CardEntry& card, std::int32_t copies) {
  if (copies == 0) {
    if (lines.newByRarity.empty()) {
      return 0;
    }
    const auto last = static_cast<std::int32_t>(lines.newByRarity.size()) - 1;
    return lines.newByRarity[static_cast<std::size_t>(std::clamp(card.rarity, 0, last))];
  }
  return copies < lines.fewCopies ? lines.again : lines.many;
}

} // namespace

core::Result<CardRules> parseCardRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, SectionText, {MaxCopiesKey, ListedKey, PackKey, LinesKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const YamlNode& listed = reader.field(root, ListedKey);
  const YamlNode& pack = reader.field(root, PackKey);
  const YamlNode& lines = reader.field(root, LinesKey);
  if (!reader.expectKeys(listed, ListedKey, {FirstKey, LastKey}) ||
      !reader.expectKeys(pack, PackKey, {DrawsKey, RarityRollKey, RarityBelowKey}) ||
      !reader.expectKeys(lines, LinesKey, {NewByRarityKey, FewCopiesKey, AgainKey, ManyKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  CardRules rules{
      .maxCopies = cardInteger(reader, root, MaxCopiesKey),
      .firstListed = cardInteger(reader, listed, FirstKey),
      .lastListed = cardInteger(reader, listed, LastKey),
      .pack = {.draws = cardInteger(reader, pack, DrawsKey),
               .rarityRoll = cardInteger(reader, pack, RarityRollKey),
               .rarityBelow = assets::integers<std::int32_t>(reader, pack, RarityBelowKey)},
      .lines = {.newByRarity = assets::integers<std::int32_t>(reader, lines, NewByRarityKey),
                .fewCopies = cardInteger(reader, lines, FewCopiesKey),
                .again = cardInteger(reader, lines, AgainKey),
                .many = cardInteger(reader, lines, ManyKey)}};
  return reader.finish(std::move(rules), section.file);
}

CardCollection::CardCollection(CardRules rules, assets::CardTable table)
    : rules_{std::move(rules)}, table_{std::move(table)} {}

void CardCollection::restore(CardState state) {
  state_ = std::move(state);
  if (state_.copies.size() > table_.cards.size()) {
    state_.copies.resize(table_.cards.size());
  }
  std::erase_if(state_.obtained,
                [this](std::int32_t card) { return table_.find(card) == nullptr; });
  for (std::size_t card = 0; card < state_.copies.size(); ++card) {
    if (state_.copies[card] > 0) {
      state_.obtained.insert(static_cast<std::int32_t>(card));
    }
  }
}

std::int32_t CardCollection::copies(std::int32_t card) const {
  if (card < 0 || std::cmp_greater_equal(card, state_.copies.size())) {
    return 0;
  }
  return state_.copies[static_cast<std::size_t>(card)];
}

std::vector<HeldCard> CardCollection::heldCards() const {
  std::vector<HeldCard> held;
  for (std::int32_t card = rules_.firstListed; card <= rules_.lastListed; ++card) {
    if (const std::int32_t count = copies(card); count > 0) {
      held.push_back({.card = card, .copies = count});
    }
  }
  return held;
}

std::int32_t CardCollection::rollRarity(ruleset::Random& random) const {
  const std::int32_t roll = random.below(rules_.pack.rarityRoll);
  const auto bound = std::ranges::find_if(rules_.pack.rarityBelow,
                                          [roll](std::int32_t below) { return roll < below; });
  return static_cast<std::int32_t>(bound - rules_.pack.rarityBelow.begin());
}

std::int32_t rarityShare(const CardRules& rules, std::int32_t rarity) {
  const std::vector<std::int32_t>& bounds = rules.pack.rarityBelow;
  const auto bound = [&bounds, &rules](std::int32_t index) {
    return index < 0                             ? 0
           : std::cmp_less(index, bounds.size()) ? bounds[static_cast<std::size_t>(index)]
                                                 : rules.pack.rarityRoll;
  };
  return std::cmp_greater(rarity, bounds.size()) ? 0 : bound(rarity) - bound(rarity - 1);
}

const assets::CardEntry* CardCollection::rollCard(ruleset::Random& random) const {
  const std::int32_t rarity = rollRarity(random);
  std::vector<const assets::CardEntry*> candidates;
  for (const assets::CardEntry& card : table_.cards) {
    if (card.rarity == rarity) {
      candidates.push_back(&card);
    }
  }
  if (candidates.empty()) {
    core::logDebug("[port:cards] rollCard (script_menu.c:1414): no card of rarity {}", rarity);
    return nullptr;
  }
  return candidates[static_cast<std::size_t>(
      random.below(static_cast<std::int32_t>(candidates.size())))];
}

DrawnCard CardCollection::take(const assets::CardEntry& card) {
  const std::int32_t before = copies(card.index);
  const bool isNew = !state_.obtained.contains(card.index);
  if (before < rules_.maxCopies) {
    setCopies(card.index, before + 1);
  }
  const DrawnCard drawn{.card = card.index,
                        .copiesBefore = before,
                        .line = lineFor(rules_.lines, card, before),
                        .isNew = isNew};
  core::logDebug("[port:cards] rollCard / showCardTextbox (script_menu.c:1414, 1327): rarity {} "
                 "card {} ('{}'), {} copies before, line {}",
                 card.rarity, card.index, card.digimon, before, drawn.line);
  return drawn;
}

std::optional<DrawnCard> CardCollection::drawPackCard(ruleset::Random& random) {
  const assets::CardEntry* card = rollCard(random);
  if (card == nullptr) {
    return std::nullopt;
  }
  return take(*card);
}

std::optional<DrawnCard> CardCollection::drawMissingCard(ruleset::Random& random) {
  const auto missing = [this](const assets::CardEntry& card) {
    return !state_.obtained.contains(card.index);
  };
  if (std::ranges::none_of(table_.cards, [this, missing](const assets::CardEntry& card) {
        return missing(card) && rarityShare(rules_, card.rarity) > 0;
      })) {
    return drawPackCard(random);
  }
  const assets::CardEntry* card = rollCard(random);
  while (card == nullptr || !missing(*card)) {
    card = rollCard(random);
  }
  return take(*card);
}

void CardCollection::setCopies(std::int32_t card, std::int32_t copies) {
  if (std::cmp_greater_equal(card, state_.copies.size())) {
    state_.copies.resize(static_cast<std::size_t>(card) + 1, 0);
  }
  state_.copies[static_cast<std::size_t>(card)] = copies;
  if (copies > 0) {
    state_.obtained.insert(card);
  }
}

bool CardCollection::giveCopy(std::int32_t card) {
  if (table_.find(card) == nullptr) {
    return false;
  }
  const std::int32_t before = copies(card);
  if (before < rules_.maxCopies) {
    setCopies(card, before + 1);
  }
  core::logDebug("[port:cards] give_card (script_interp.c:1143): card {}, {} -> {} copies", card,
                 before, copies(card));
  return true;
}

bool CardCollection::takeCopy(std::int32_t card) {
  if (table_.find(card) == nullptr) {
    return false;
  }
  const std::int32_t before = copies(card);
  if (before > 0) {
    setCopies(card, before - 1);
  }
  core::logDebug("[port:cards] take_card (script_interp.c:1151): card {}, {} -> {} copies", card,
                 before, copies(card));
  return true;
}

bool CardCollection::sellCopies(std::int32_t card, std::int32_t count) {
  const std::int32_t before = copies(card);
  if (table_.find(card) == nullptr || count <= 0 || count > before) {
    return false;
  }
  setCopies(card, before - count);
  core::logDebug(
      "[port:cards] tickItemMenuAmountBox (script_common.c:1545): card {} sold, {} -> {} "
      "copies",
      card, before, copies(card));
  return true;
}

} // namespace dwe::game::inventory
