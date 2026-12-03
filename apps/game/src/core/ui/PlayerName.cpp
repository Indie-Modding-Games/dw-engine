#include "PlayerName.hpp"

#include <dwe/localization/catalog.hpp>
#include <dwe/screens/name_keys.hpp>

#include <cstddef>

namespace dwe::app {
namespace {

constexpr std::size_t PlayerNameSlot = 0;

} // namespace

std::string playerDisplayName(const session::GameSession* session) {
  if (session != nullptr) {
    if (const std::string& name = session->names().tamer; !name.empty()) {
      return name;
    }
  }
  return localization::tr(screens::mainLabelKey(screens::SpeciesNamesBlock, PlayerNameSlot));
}

} // namespace dwe::app
