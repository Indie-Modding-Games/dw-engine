#pragma once

#include <CardMarketPacks.hpp>
#include <CardMarketRules.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <SaveSections.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace dwe::session {

// What a save keeps of a set's packs: its luck and the best card of the last ones, oldest first.
struct SetRecord {
  game::card_market::PackCounters counters;
  std::vector<game::card_market::Rarity> last;

  bool operator==(const SetRecord&) const = default;
};

struct CardMarketState {
  // By the set's id.
  std::map<std::string, SetRecord> sets;
  // The shiny ones among the copies of the card_duel section.
  std::map<game::card_market::CardId, std::uint8_t> shiny;
  // Packs won and not opened yet, by the pack's id.
  std::map<std::string, std::int32_t> freePacks;
  // Packs already given for duels won, by the pack's id.
  std::map<std::string, std::int32_t> duelPacks;
  // The packs left on a shop's shelf, by the shop's number; one that is not here is full.
  std::map<std::int32_t, std::int32_t> shelves;
  // The days until a collector of the story takes more cards, by its number.
  std::map<std::int32_t, std::int32_t> collectors;
  std::int32_t points = 0;
  // The steps of the collection already given.
  std::set<std::string> steps;
  // Shiny cards still to choose, by rarity.
  std::vector<game::card_market::Rarity> shinyChoices;
  // The player's own card back; empty for the pack's.
  std::string back;

  bool operator==(const CardMarketState&) const = default;
};

// The card_market save section (docs/formats/save.md). It is kept while the packs are turned
// off, so nothing is lost by changing the option.
class CardMarketRecord final : public game::save::SectionSerializer {
public:
  static constexpr std::string_view SaveName = "card_market";

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& node) override;
  // A save from before the packs: none opened.
  core::Result<void> readMissing() override;

  template <class Self>
  [[nodiscard]] auto& state(this Self& self) {
    return self.state_;
  }

private:
  CardMarketState state_;
};

} // namespace dwe::session
