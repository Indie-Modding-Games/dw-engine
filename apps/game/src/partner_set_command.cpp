#include "partner_set_command.hpp"

#include <CoreNumberText.hpp>
#include <CoreWords.hpp>
#include <Partner.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

using WriteKind = PartnerWrite::Kind;

constexpr std::int32_t ValueLimit = 99999;

constexpr std::array<std::pair<std::string_view, WriteKind>, 16> PartnerSetNames{
    {{"hp", WriteKind::Hp},
     {"mp", WriteKind::Mp},
     {"offense", WriteKind::Offense},
     {"defense", WriteKind::Defense},
     {"speed", WriteKind::Speed},
     {"brains", WriteKind::Brains},
     {"weight", WriteKind::Weight},
     {"care", WriteKind::CareMistakes},
     {"battles", WriteKind::Battles},
     {"hours", WriteKind::Hours},
     {"discipline", WriteKind::Discipline},
     {"poop", WriteKind::Poop},
     {"happiness", WriteKind::Happiness},
     {"tiredness", WriteKind::Tiredness},
     {"lives", WriteKind::Lives},
     {"lifetime", WriteKind::Lifetime}}};

game::partner::Stat statOf(WriteKind kind) {
  switch (kind) {
  case WriteKind::Mp:
    return game::partner::Stat::Mp;
  case WriteKind::Offense:
    return game::partner::Stat::Offense;
  case WriteKind::Defense:
    return game::partner::Stat::Defense;
  case WriteKind::Speed:
    return game::partner::Stat::Speed;
  case WriteKind::Brains:
    return game::partner::Stat::Brain;
  default:
    return game::partner::Stat::Hp;
  }
}

} // namespace

core::Result<PartnerWrite> partnerWriteFromText(std::string_view text) {
  const std::vector<std::string_view> words = core::wordsOf(text);
  const auto usage = [&] {
    return core::fail(std::format(
        "'{}': expected '<hp|mp|offense|defense|speed|brains|weight|"
        "care|battles|hours|discipline|poop|happiness|tiredness|lives|lifetime> <0-{}>'",
        text, ValueLimit));
  };
  if (words.size() != 2) {
    return usage();
  }
  const auto value = core::wholeNumber<std::int32_t>(words[1]);
  const auto name =
      std::ranges::find(PartnerSetNames, words[0], &std::pair<std::string_view, WriteKind>::first);
  if (!value || *value < 0 || *value > ValueLimit || name == PartnerSetNames.end()) {
    return usage();
  }
  return PartnerWrite{.kind = name->second, .value = *value};
}

void applyPartnerWrite(game::partner::Partner& partner, const PartnerWrite& write) {
  const game::partner::PartnerState& state = partner.state();
  game::partner::EvolutionCounters counters = state.evolution;
  switch (write.kind) {
  case WriteKind::Weight:
    partner.growth().setWeight(write.value);
    return;
  case WriteKind::CareMistakes:
    counters.careMistakes = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case WriteKind::Battles:
    counters.battles = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case WriteKind::Hours:
    counters.hours = write.value;
    partner.growth().setEvolutionCounters(counters);
    return;
  case WriteKind::Discipline: {
    // Set in place, as a story order would, between 0 and 100.
    game::partner::PartnerState changed = state;
    changed.mood.discipline = std::clamp(write.value, 0, 100);
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case WriteKind::Happiness:
  case WriteKind::Tiredness: {
    // Set in place like discipline, between 0 and 100.
    game::partner::PartnerState changed = state;
    (write.kind == WriteKind::Happiness ? changed.mood.happiness : changed.mood.tiredness) =
        std::clamp(write.value, 0, 100);
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case WriteKind::Lives:
  case WriteKind::Lifetime: {
    game::partner::PartnerState changed = state;
    (write.kind == WriteKind::Lives ? changed.life.lives : changed.life.remainingLifetime) =
        write.value;
    partner.growth().takeStoryChange(std::move(changed));
    return;
  }
  case WriteKind::Poop: {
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
