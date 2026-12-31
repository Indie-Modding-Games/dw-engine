#pragma once

#include <string_view>

#include "CardDuelActors.hpp"
#include "CardDuelLook.hpp"

namespace dwe::app {

struct UserConfig;

// Sent by a UI that draws the live creatures of the table, and then with each thing it shows happen
// to a side: figure:<event>:<you|rival>:<milliseconds from now>.
inline constexpr std::string_view FiguresReadyAction = "figures_ready";
inline constexpr std::string_view FigureAction = "figure:";

// The live creatures of the duel on the screen: whoever draws them opens them with the duel and
// hears what the UI shows. Without anybody, or with the option off, they stay as painted.
class CardDuelActing {
public:
  explicit CardDuelActing(CardDuelActors* actors = nullptr) : actors_{actors} {}

  // Puts the pictures of the cast in the look (CardDuelLook::figures).
  void open(CardDuelLook& look, const UserConfig* config);
  void close(CardDuelLook& look);
  // Whether the action was for them.
  bool act(std::string_view action, const CardDuelLook& look);

private:
  CardDuelActors* actors_ = nullptr;
};

} // namespace dwe::app
