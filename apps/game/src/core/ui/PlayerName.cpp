#include "PlayerName.hpp"

#include <LocalizationCatalog.hpp>

namespace dwe::app {

std::string playerDisplayName(const session::GameSession* session, const screens::NameKeys& names) {
  if (session != nullptr) {
    if (const std::string& name = session->progress().names().tamer; !name.empty()) {
      return name;
    }
  }
  return localization::tr(names.playerDefault());
}

} // namespace dwe::app
