#include <CollectionsCupEntry.hpp>
#include <CollectionsCupList.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::collections {

namespace {

constexpr std::array<std::string_view, 6> RefusalKeys{"",
                                                      "collections.refuse.base",
                                                      "collections.refuse.no_rink",
                                                      "collections.refuse.not_today",
                                                      "collections.refuse.no_partner",
                                                      "collections.refuse.not_admitted"};

} // namespace

CupRefusal entryRefusal(const CupDefinition& cup, const CupEntryFacts& facts) {
  if (!cup.added) {
    return CupRefusal::BaseCup;
  }
  if (cup.game == CupGame::Curling && !facts.rink) {
    return CupRefusal::NoRink;
  }
  if (!heldOn(cup, facts.schedule, facts.cycleDay)) {
    return CupRefusal::NotToday;
  }
  if (!facts.partner) {
    return CupRefusal::NoPartner;
  }
  if (cup.entry && !admits(*cup.entry, *facts.partner)) {
    return CupRefusal::NotAdmitted;
  }
  return CupRefusal::None;
}

std::string_view refusalKey(CupRefusal refusal) {
  return RefusalKeys.at(static_cast<std::size_t>(refusal));
}

std::int32_t strengthCupOf(std::span<const CupDefinition> cups, const CupDefinition& cup) {
  if (!cup.added) {
    return cup.index;
  }
  const auto base = [](const CupDefinition& each) { return !each.added; };
  const auto sameGrade = std::ranges::find_if(
      cups, [&](const CupDefinition& each) { return base(each) && each.grade == cup.grade; });
  if (sameGrade != cups.end()) {
    return sameGrade->index;
  }
  const auto first = std::ranges::find_if(cups, base);
  return first != cups.end() ? first->index : 0;
}

} // namespace dwe::game::collections
