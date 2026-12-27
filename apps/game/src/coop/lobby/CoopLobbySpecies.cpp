#include "coop/lobby/CoopLobbySpecies.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <utility>

namespace dwe::app {
namespace {

game::coop::CoopLink* linkTo(CoopLobbyState& s, game::coop::PlayerId id) {
  if (!s.isHost) {
    return s.connection.connected() ? s.connection.link() : nullptr;
  }
  const auto guests = s.connection.seating().guests();
  const auto found = std::ranges::find(guests, id, &CoopConnection::Guest::id);
  return found != guests.end() ? found->link : nullptr;
}

} // namespace

void CoopLobbySpecies::flush() {
  for (const game::coop::SpeciesMail& mail : s_->species.takeMail()) {
    game::coop::CoopLink* link = linkTo(*s_, mail.to);
    if (link == nullptr) {
      continue;
    }
    if (auto sent = link->send(mail.message); !sent) {
      core::logWarning("coop: could not tell player {} of a species: {}", mail.to,
                       sent.error().message);
    }
  }
}

bool CoopLobbySpecies::startMustWarn() const {
  return !s_->species.gaps().empty() && !startsAnyway();
}

bool CoopLobbySpecies::startsAnyway() const {
  return !s_->warnedOf.empty() && s_->warnedOf == s_->species.gaps();
}

std::string CoopLobbySpecies::gapNames() const {
  std::vector<std::string> names;
  for (const game::coop::SpeciesGap& gap : s_->species.gaps()) {
    if (std::string name = s_->species.nameOf(gap.species); !std::ranges::contains(names, name)) {
      names.push_back(std::move(name));
    }
  }
  std::string joined;
  for (const std::string& name : names) {
    joined += (joined.empty() ? "" : ", ") + name;
  }
  return joined;
}

} // namespace dwe::app
