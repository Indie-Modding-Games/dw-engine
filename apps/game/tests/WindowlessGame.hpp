#pragma once

#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <SaveStorage.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "session_fixture.hpp"

namespace dwe::app::test {

// One game without a window: a session over the test packs with the evolution and the bag.
class WindowlessGame {
public:
  static std::unique_ptr<WindowlessGame> started(const session::testing::TestPacks& packs,
                                                 game::save::SaveStorage* storage,
                                                 std::uint64_t seed);
  // A game on the save the lobby made (the host's world with the guest's own sections).
  static std::unique_ptr<WindowlessGame> loaded(const session::testing::TestPacks& packs,
                                                std::string_view saveText);

  [[nodiscard]] session::GameSession& session() { return *session_; }
  [[nodiscard]] session::InventoryAdapter& inventory() { return *inventory_; }
  [[nodiscard]] game::inventory::Inventory& bag() { return inventory_->inventory(); }
  [[nodiscard]] std::string saveText() const;
  // The player stands on `map`, as a game saved on the field left it.
  void standOn(std::string_view map);

private:
  WindowlessGame(const session::testing::TestPacks& packs, game::save::SaveStorage* storage,
                 std::uint64_t seed);

  std::unique_ptr<session::GameSession> session_;
  session::InventoryAdapter* inventory_ = nullptr;
};

} // namespace dwe::app::test
