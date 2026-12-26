#include <CoopSpecies.hpp>

#include <algorithm>
#include <cstddef>
#include <variant>

namespace dwe::game::coop {

namespace {

constexpr std::size_t MaxKnownSpecies = 64;
constexpr std::size_t MaxWildSpecies = 8;

std::string clipped(std::string_view text) {
  return std::string{text.substr(0, MaxRosterText)};
}

std::string nameIn(const SpeciesDeskState& s, std::string_view species) {
  const auto told = s.known.find(species);
  const std::string name =
      told != s.known.end() ? told->second.name : net::printOf(s.own, species).name;
  return name.empty() ? std::string{species} : name;
}

SpeciesBrought broughtOf(const SpeciesDeskState& s, std::string_view species, bool wild) {
  const net::ContentPrint print = net::printOf(s.own, species);
  return {.player = s.self,
          .species = clipped(species),
          .name = clipped(print.name),
          .print = print.print,
          .level = std::clamp(print.level, 0, MaxSpeciesLevel),
          .wild = wild};
}

void tellGuests(SpeciesDeskState& s, const Message& message, std::optional<PlayerId> except) {
  for (const PlayerId guest : s.guests) {
    if (guest != except) {
      s.mail.push_back({.to = guest, .message = message});
    }
  }
}

void addGaps(const SpeciesDeskState& s, std::vector<SpeciesGap>& gaps,
             const SpeciesBrought& brought) {
  const auto add = [&](PlayerId lacking, bool differs) {
    if (lacking != brought.player && gaps.size() < MaxSpeciesGaps) {
      gaps.push_back({.owner = brought.player,
                      .lacking = lacking,
                      .species = brought.species,
                      .differs = differs,
                      .wild = brought.wild});
    }
  };
  if (brought.print.empty()) {
    return;
  }
  if (const auto check = net::checkPrint(s.own, brought.species, brought.print);
      check != net::PrintCheck::Same) {
    add(HostPlayerId, check == net::PrintCheck::Differs);
  }
  for (const auto& [guest, lacked] : s.answers) {
    if (const auto found = lacked.find(SpeciesDeskState::Lacked{brought.species, brought.print});
        found != lacked.end()) {
      add(guest, found->second);
    }
  }
}

void setGaps(SpeciesDeskState& s, std::vector<SpeciesGap> gaps) {
  s.gaps = std::move(gaps);
  for (const SpeciesGap& gap : s.gaps) {
    if (s.noticed.insert(gap.species).second) {
      s.notices.push_back({.species = gap.species,
                           .name = nameIn(s, gap.species),
                           .differs = gap.differs,
                           .wild = gap.wild});
    }
  }
}

void refreshGaps(SpeciesDeskState& s) {
  std::vector<SpeciesGap> gaps;
  for (const auto& [player, brought] : s.partners) {
    addGaps(s, gaps, brought);
  }
  for (const SpeciesBrought& brought : s.wild) {
    addGaps(s, gaps, brought);
  }
  if (gaps != s.gaps) {
    tellGuests(s, SpeciesGaps{.gaps = gaps}, {});
    setGaps(s, std::move(gaps));
  }
}

} // namespace

void SpeciesDesk::open(PlayerId self) {
  *this = SpeciesDesk{std::move(s_.own)};
  s_.self = self;
}

void SpeciesDesk::join(PlayerId guest) {
  leave(guest);
  s_.guests.insert(guest);
  for (const auto& [player, brought] : s_.partners) {
    s_.mail.push_back({.to = guest, .message = brought});
  }
  for (const SpeciesBrought& brought : s_.wild) {
    s_.mail.push_back({.to = guest, .message = brought});
  }
  s_.mail.push_back({.to = guest, .message = SpeciesGaps{.gaps = s_.gaps}});
}

void SpeciesDesk::leave(PlayerId guest) {
  if (s_.guests.erase(guest) == 0) {
    return;
  }
  std::erase_if(s_.mail, [guest](const SpeciesMail& mail) { return mail.to == guest; });
  s_.partners.erase(guest);
  s_.answers.erase(guest);
  refreshGaps(s_);
}

void SpeciesDesk::bring(std::string_view species, bool again) {
  if (species.empty() || (species == s_.told && !again)) {
    return;
  }
  s_.told = species;
  const SpeciesBrought brought = broughtOf(s_, species, false);
  if (s_.self == HostPlayerId) {
    take(brought);
  } else {
    s_.mail.push_back({.to = HostPlayerId, .message = brought});
  }
}

void SpeciesDesk::meetWild(std::string_view species) {
  if (s_.self != HostPlayerId || !s_.own.contains(species) || s_.wild.size() >= MaxWildSpecies ||
      std::ranges::contains(s_.wild, species, &SpeciesBrought::species)) {
    return;
  }
  take(broughtOf(s_, species, true));
}

void SpeciesDesk::receive(PlayerId from, const Message& message) {
  if (const auto* gaps = std::get_if<SpeciesGaps>(&message); gaps != nullptr) {
    if (s_.self != HostPlayerId) {
      setGaps(s_, gaps->gaps);
    }
  } else if (const auto* answer = std::get_if<SpeciesAnswer>(&message); answer != nullptr) {
    if (s_.guests.contains(from) && s_.answers[from].size() < MaxKnownSpecies) {
      s_.answers[from].insert_or_assign({answer->species, answer->print}, answer->differs);
      refreshGaps(s_);
    }
  } else if (const auto* brought = std::get_if<SpeciesBrought>(&message); brought != nullptr) {
    if (s_.self != HostPlayerId) {
      take(*brought);
    } else if (s_.guests.contains(from)) {
      // The link's player's own partner, whatever the message says.
      SpeciesBrought partner = *brought;
      partner.player = from;
      partner.wild = false;
      take(partner);
    }
  }
}

void SpeciesDesk::take(const SpeciesBrought& brought) {
  if (!brought.print.empty() &&
      (s_.known.size() < MaxKnownSpecies || s_.known.contains(brought.species))) {
    s_.known.insert_or_assign(brought.species, brought);
  }
  if (s_.self != HostPlayerId) {
    if (const auto check = net::checkPrint(s_.own, brought.species, brought.print);
        !brought.print.empty() && check != net::PrintCheck::Same) {
      s_.mail.push_back({.to = HostPlayerId,
                         .message = SpeciesAnswer{.species = brought.species,
                                                  .print = brought.print,
                                                  .differs = check == net::PrintCheck::Differs}});
    }
    return;
  }
  if (brought.wild) {
    s_.wild.push_back(brought);
  } else {
    s_.partners.insert_or_assign(brought.player, brought);
  }
  tellGuests(s_, brought, brought.player);
  refreshGaps(s_);
}

bool SpeciesDesk::apart(PlayerId player) const {
  return std::ranges::any_of(
      s_.gaps, [player](const SpeciesGap& gap) { return !gap.wild && gap.owner == player; });
}

std::optional<std::int32_t> SpeciesDesk::missingLevel(std::string_view species) const {
  const auto found = s_.known.find(species);
  return found != s_.known.end() && !s_.own.contains(species) ? std::optional{found->second.level}
                                                              : std::nullopt;
}

std::string SpeciesDesk::nameOf(std::string_view species) const {
  return nameIn(s_, species);
}

} // namespace dwe::game::coop
