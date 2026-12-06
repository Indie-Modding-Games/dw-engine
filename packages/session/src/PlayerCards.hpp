#pragma once

#include <CardTable.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <InventoryCards.hpp>
#include <SaveSections.hpp>

#include <optional>

namespace dwe::session {

// The player's card collection and the `cards` save section it writes and reads; none without
// cards.
class PlayerCards final : public game::save::SectionSerializer {
public:
  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;

  // The collection, or nullptr without cards.
  template <class Self>
  [[nodiscard]] auto* collection(this Self& self) {
    return self.collection_ ? &*self.collection_ : nullptr;
  }
  // The `cards` rules for the collection there, or a new collection of `table`.
  void setRules(game::inventory::CardRules rules, const assets::CardTable& table);
  // No cards: the ruleset or the table has none.
  void drop() { collection_.reset(); }
  // A new game's collection: no copies.
  void clear();

private:
  std::optional<game::inventory::CardCollection> collection_;
};

} // namespace dwe::session
