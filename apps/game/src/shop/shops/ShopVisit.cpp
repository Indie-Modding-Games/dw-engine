#include "ShopVisit.hpp"

#include <dwe/core/log.hpp>

#include <array>
#include <cstddef>

namespace dwe::app {

std::string_view shopPhaseName(ShopPhase phase) {
  constexpr std::array<std::string_view, 6> Names{"closed", "talk",   "choice",
                                                  "list",   "amount", "description"};
  const auto index = static_cast<std::size_t>(phase);
  return index < Names.size() ? Names.at(index) : "?";
}

void ShopVisit::restart() {
  traded = false;
  saved = 0;
  bitsShown = false;
  picked.reset();
  cursor = -1;
}

void ShopVisit::talk(std::int32_t keeperLine, ShopAfter then) {
  line = keeperLine;
  after = then;
  setPhase(ShopPhase::Talk);
}

void ShopVisit::setPhase(ShopPhase next) {
  core::logDebug("[port:shop] openShop (script_common.c:1618): {} -> {}", shopPhaseName(phase),
                 shopPhaseName(next));
  // openShop state 3 (openRecycleShop's too): the money box opens with the choice and stays up
  // through the lists, the amount box and the keeper's lines until the farewell.
  if (next == ShopPhase::Choice) {
    bitsShown = true;
  }
  phase = next;
}

} // namespace dwe::app
