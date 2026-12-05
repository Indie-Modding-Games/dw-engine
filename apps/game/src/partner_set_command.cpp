#include "partner_set_command.hpp"

#include <Partner.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

using Kind = PartnerWrite::Kind;

constexpr std::int32_t ValueLimit = 99999;

constexpr std::array<std::pair<std::string_view, Kind>, 16> Names{{{"hp", Kind::Hp},
                                                                   {"mp", Kind::Mp},
                                                                   {"offense", Kind::Offense},
                                                                   {"defense", Kind::Defense},
                                                                   {"speed", Kind::Speed},
                                                                   {"brains", Kind::Brains},
                                                                   {"weight", Kind::Weight},
                                                                   {"care", Kind::CareMistakes},
                                                                   {"battles", Kind::Battles},
                                                                   {"hours", Kind::Hours},
                                                                   {"discipline", Kind::Discipline},
                                                                   {"poop", Kind::Poop},
                                                                   {"happiness", Kind::Happiness},
                                                                   {"tiredness", Kind::Tiredness},
                                                                   {"lives", Kind::Lives},
                                                                   {"lifetime", Kind::Lifetime}}};

std::optional<std::int32_t> integerOf(std::string_view text) {
  std::int32_t value = 0;
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

game::partner::Stat statOf(Kind kind) {
  switch (kind) {
  case Kind::Mp:
    return game::partner::Stat::Mp;
  case Kind::Offense:
    return game::partner::Stat::Offense;
  case Kind::Defense:
    return game::partner::Stat::Defense;
  case Kind::Speed:
    return game::partner::Stat::Speed;
  case Kind::Brains:
    return game::partner::Stat::Brain;
  default:
    return game::partner::Stat::Hp;
  }
}

} // namespace

core::Result<PartnerWrite> partnerWriteFromText(std::string_view text) {
  std::vector<std::string_view> words;
  for (const auto word : std::views::split(text, ' ')) {
    if (!std::ranges::empty(word)) {
      words.emplace_back(std::ranges::begin(word), std::ranges::end(word));
    }
  }
  const auto usage = [&] {
    return core::fail(std::format(
        "'{}': expected '<hp|mp|offense|defense|speed|brains|weight|"
        "care|battles|hours|discipline|poop|happiness|tiredness|lives|lifetime> <0-{}>'",
        text, ValueLimit));
  };
  if (words.size() != 2) {
    return usage();
  }
  const auto value = integerOf(words[1]);
  const auto name = std::ranges::find(Names, words[0], &std::pair<std::string_view, Kind>::first);
  if (!value || *value < 0 || *value > ValueLimit || name == Names.end()) {
    return usage();
  }
  return PartnerWrite{.kind = name->second, .value = *value};
}

void applyPartnerWrite(game::partner::Partner& partner, const PartnerWrite& write) {
  const game::partner::PartnerState& state = partner.state();
  game::partner::EvolutionCounters counters = state.evolution;
  switch (write.kind) {
  case Kind::Weight:
    partner.growth().setWeight(write.value);
    return;
  case Kind::CareMistakes:
    counters.careMistakes = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case Kind::Battles:
    counters.battles = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case Kind::Hours:
    counters.hours = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case Kind::Discipline: {
    // Set in place, as a story order would, between 0 and 100.
    game::partner::PartnerState changed = state;
    changed.mood.discipline = std::clamp(write.value, 0, 100);
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case Kind::Happiness:
  case Kind::Tiredness: {
    // Set in place like discipline, between 0 and 100.
    game::partner::PartnerState changed = state;
    (write.kind == Kind::Happiness ? changed.mood.happiness : changed.mood.tiredness) =
        std::clamp(write.value, 0, 100);
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case Kind::Lives:
  case Kind::Lifetime: {
    game::partner::PartnerState changed = state;
    (write.kind == Kind::Lives ? changed.life.lives : changed.life.remainingLifetime) = write.value;
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case Kind::Poop: {
    // The need of the toilet with the frames it holds on (partner_impl.c: tickPoopingMechanic,
    // poopingTimer); at 0 it goes on the ground at the next tick it may.
    game::partner::PartnerState changed = state;
    changed.conditions.set(game::partner::Condition::NeedsToilet);
    changed.toilet.urgeFrames = write.value;
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  default:
    break;
  }
  game::partner::PartnerStats stats = state.stats;
  stats.base[statOf(write.kind)] = write.value;
  partner.growth().setStats(stats);
}

} // namespace dwe::app
