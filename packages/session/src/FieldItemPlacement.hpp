#pragma once

#include <ItemTable.hpp>
#include <Randomizer.hpp>
#include <StoryItem.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class GameSession;
class InventoryAdapter;

// Which item a script's spot or chest gets: the item of the original's number or of an item's id,
// or the one a randomized run lays there instead.
class FieldItemPlacement {
public:
  // The inventory must outlive it.
  explicit FieldItemPlacement(const InventoryAdapter* inventory);

  // Takes the session's randomizer and the items it may place (a new game, a load).
  void bind(const GameSession& session);
  // The item of an original number or an id, or none (with a warning).
  [[nodiscard]] std::optional<assets::ItemHandle> itemOf(const StoryItem& item) const;
  // The item a randomized run lays on a spot instead of the script's.
  [[nodiscard]] std::optional<assets::ItemHandle>
  placed(std::string_view mapId, std::string_view spot, assets::ItemHandle original) const;

private:
  const InventoryAdapter* inventory_;
  const game::randomizer::Randomizer* randomizer_ = nullptr;
  std::vector<std::string> randomItems_;
};

} // namespace dwe::session
