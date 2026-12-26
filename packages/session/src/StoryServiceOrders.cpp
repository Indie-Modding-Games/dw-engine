#include <BattleAdapter.hpp>
#include <BattleMoves.hpp>
#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <GymAdapter.hpp>
#include <GymBrainLearning.hpp>
#include <PartnerMoves.hpp>
#include <PoopAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryServiceOrders.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "story_game_context.hpp"
#include "story_game_messages.hpp"

namespace dwe::session {

namespace {

namespace msg = story_game_messages;
using script::ApiCall;
using script::ApiValue;

constexpr std::int32_t HoursPerDay = 24;

core::Result<ApiValue> teachBrainsMove(const StoryGameContext& context) {
  BattleAdapter* battle = context.desc.battle;
  const GymAdapter* gym = context.desc.gym;
  if (battle == nullptr || gym == nullptr || !context.digimon) {
    return core::fail(std::string{msg::NoMoves});
  }
  const assets::DigimonRow* row = context.digimon->find(context.game().partner().state().species);
  if (row == nullptr) {
    return ApiValue{};
  }
  const game::battle::MoveCatalog& catalog = battle->tables().catalog();
  const auto learnable = [&](std::int32_t number) {
    return learnsNew(*row, catalog, battle->moveBook().moves(), number);
  };
  const auto move = brainLessonMove(gym->rules(), row->special, learnable);
  const auto id = move ? moveIdOf(catalog, *move) : std::nullopt;
  if (!id) {
    return ApiValue{};
  }
  battle->moveBook().learnMove(*id);
  core::logDebug("[story] teach_brains_move: {}", *id);
  return ApiValue{*id};
}

core::Result<ApiValue> clearIslandPoop(const StoryGameContext& context) {
  if (context.desc.poop == nullptr) {
    return ApiValue{};
  }
  context.desc.poop->store().clear();
  return ApiValue{};
}

core::Result<ApiValue> windEvolutionCheck(const StoryGameContext& context) {
  game::partner::PartnerState partner = context.game().partner().state();
  std::optional<std::int32_t> checkHours;
  bool held = false;
  if (EvolutionAdapter* evolution = context.desc.evolution; evolution != nullptr) {
    const game::evolution::Evolution* rules = evolution->parts().catalog.evolution();
    const auto species = rules != nullptr ? rules->tables().find(partner.species) : std::nullopt;
    checkHours = species ? rules->checkHoursFor(*species) : std::nullopt;
    held = evolution->parts().hold.heldTarget().has_value();
  }
  const EvolutionWind wind = windToEvolutionCheck(partner, checkHours, held);
  if (wind == EvolutionWind::Wound) {
    context.game().partner().growth().takeStoryChange(std::move(partner));
  }
  return ApiValue{std::string{windName(wind)}};
}

core::Result<ApiValue> evolvePartner(const StoryGameContext& context, const ApiCall& call) {
  const auto species = call.text(0);
  if (!species) {
    return std::unexpected{species.error()};
  }
  if (context.desc.evolution == nullptr) {
    return ApiValue{false};
  }
  return context.desc.evolution->parts()
      .actions.evolveByScript(context.game(), *species)
      .transform([](bool evolved) { return ApiValue{evolved}; });
}

core::Result<ApiValue> packMounted(const StoryGameContext& context, const ApiCall& call) {
  const auto id = call.text(0);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (context.desc.files == nullptr) {
    return ApiValue{false};
  }
  return ApiValue{
      std::ranges::any_of(context.desc.files->packs(), [&](const assets::MountedPack& pack) {
        return pack.manifest.id == *id;
      })};
}

core::Result<ApiValue> showsFacing(const StoryGameContext& context, const ApiCall& call) {
  const auto name = call.text(0);
  if (!name) {
    return std::unexpected{name.error()};
  }
  return ApiValue{context.desc.story != nullptr && context.desc.story->facings().shown(*name)};
}

} // namespace

std::string_view windName(EvolutionWind wind) {
  switch (wind) {
  case EvolutionWind::Wound:
    return "wound";
  case EvolutionWind::NoCheckAhead:
    return "no_check";
  case EvolutionWind::WouldEndLife:
    return "no_life";
  }
  return "no_check";
}

EvolutionWind windToEvolutionCheck(game::partner::PartnerState& partner,
                                   std::optional<std::int32_t> checkHours, bool held) {
  if (!checkHours || held || partner.evolution.hours >= *checkHours) {
    return EvolutionWind::NoCheckAhead;
  }
  const std::int32_t hours = *checkHours - partner.evolution.hours;
  if (partner.life.remainingLifetime <= hours) {
    return EvolutionWind::WouldEndLife;
  }
  partner.evolution.hours += hours;
  partner.life.remainingLifetime -= hours;
  partner.life.age += hours / HoursPerDay;
  return EvolutionWind::Wound;
}

std::optional<std::int32_t> brainLessonMove(const game::gym::GymRules& gym,
                                            const game::gym::Specials& specials,
                                            const std::function<bool(std::int32_t)>& learnable) {
  for (const game::gym::CourseRules& course : gym.courses) {
    if (const auto* brains = std::get_if<game::gym::BrainCourse>(&course.detail)) {
      return game::gym::trainingMove(brains->learning, specials, learnable, 0);
    }
  }
  return std::nullopt;
}

core::Result<void> publishServiceOrders(script::ApiRegistry& api, StoryGameContext& context) {
  namespace names = story_service_api;
  const StoryGameContext* game = &context;
  return publishOrders(
      api,
      {{names::TeachBrainsMove, [game](const ApiCall&) { return teachBrainsMove(*game); }},
       {names::ClearIslandPoop, [game](const ApiCall&) { return clearIslandPoop(*game); }},
       {names::WindEvolutionCheck, [game](const ApiCall&) { return windEvolutionCheck(*game); }},
       {names::EvolvePartner, [game](const ApiCall& call) { return evolvePartner(*game, call); }},
       {names::PackMounted, [game](const ApiCall& call) { return packMounted(*game, call); }},
       {names::ShowsFacing, [game](const ApiCall& call) { return showsFacing(*game, call); }}});
}

} // namespace dwe::session
