#include "PlayerName.hpp"

#include <dwe/localization/catalog.hpp>

namespace dwe::app {

std::string playerDisplayName(const session::GameSession* session, const screens::NameKeys& names) {
  if (session != nullptr) {
    if (const std::string& name = session->names().tamer; !name.empty()) {
      return name;
    }
  }
  return localization::tr(names.playerDefault());
}

} // namespace dwe::app
