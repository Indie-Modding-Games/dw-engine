#include "PlayerName.hpp"

namespace dwe::app {

std::string playerDisplayName(const session::GameSession* session) {
  if (session == nullptr) {
    return {};
  }
  return session->progress().names().tamer;
}

} // namespace dwe::app
