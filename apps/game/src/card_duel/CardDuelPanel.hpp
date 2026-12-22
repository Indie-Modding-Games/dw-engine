#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::app {

// The panel that shows one card up close and turns to the others in view.
class CardDuelPanel {
public:
  // Opens on one of these cards, by its place among them; on none it stays closed.
  void open(std::vector<std::int32_t> cards, std::size_t index);
  void close() { open_ = false; }
  // The arrows turn the cards; view, menu, confirm and cancel close it.
  void act(std::string_view action);

  [[nodiscard]] bool isOpen() const { return open_; }
  [[nodiscard]] std::size_t index() const { return index_; }
  [[nodiscard]] std::size_t count() const { return cards_.size(); }
  // The card shown: its id, or -1.
  [[nodiscard]] std::int32_t card() const;

private:
  std::vector<std::int32_t> cards_;
  std::size_t index_ = 0;
  bool open_ = false;
};

// The entries of the menu over the duel, top to bottom.
enum class CardDuelMenuEntry : std::uint8_t { Resume, Cards, Leave };
inline constexpr std::size_t CardDuelMenuEntries = 3;

struct CardDuelMenu {
  bool open = false;
  std::size_t cursor = 0;

  // The arrows move, confirm or entry:<n> choose and cancel goes back to the duel; the entry
  // chosen, if any, with the menu closed.
  std::optional<CardDuelMenuEntry> act(std::string_view action);
};

} // namespace dwe::app
