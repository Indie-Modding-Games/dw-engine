#include <CityAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <ResidentChallenges.hpp>
#include <StoryPackState.hpp>

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "story_game_context.hpp"

namespace dwe::session {

namespace {

using script::ApiCall;
using script::ApiValue;

// Sets wide register `target` to what `make` reads from the pack state; nothing without one.
template <class Make>
core::Result<ApiValue> writeWide(const StoryGameContext& context, std::int64_t target, Make make) {
  StoryPackState* state = context.desc.packState;
  if (state == nullptr) {
    return ApiValue{};
  }
  const core::Result<std::int64_t> value = make(*state);
  if (!value) {
    return std::unexpected{value.error()};
  }
  return done(state->setWide(target, *value));
}

core::Result<ApiValue> wideRegister(const StoryGameContext& context, const ApiCall& call) {
  const auto index = call.integer(0);
  if (!index) {
    return std::unexpected{index.error()};
  }
  if (context.desc.packState == nullptr) {
    return ApiValue{std::int64_t{0}};
  }
  return context.desc.packState->wide(*index).transform(
      [](std::int64_t value) { return ApiValue{value}; });
}

// set_wreg, add_to_wreg / reduce_wreg (sign) and copy_wreg on their two operands.
core::Result<ApiValue> setWideRegister(const StoryGameContext& context, std::int64_t index,
                                       std::int64_t value) {
  return writeWide(context, index,
                   [value](const StoryPackState&) { return core::Result<std::int64_t>{value}; });
}

core::Result<ApiValue> changeWideRegister(const StoryGameContext& context, std::int64_t index,
                                          std::int64_t value, std::int64_t sign) {
  return writeWide(context, index, [&](const StoryPackState& state) {
    return state.wide(index).transform([&](std::int64_t now) { return now + (sign * value); });
  });
}

core::Result<ApiValue> copyWideRegister(const StoryGameContext& context, std::int64_t source,
                                        std::int64_t target) {
  return writeWide(context, target,
                   [source](const StoryPackState& state) { return state.wide(source); });
}

// A species with no number on the disc (a pack's) stores -1.
core::Result<ApiValue> storePartnerSpeciesWide(const StoryGameContext& context,
                                               std::int64_t index) {
  return writeWide(context, index, [&](const StoryPackState&) {
    const std::string& species = context.game().partner().state().species;
    const std::optional<std::int32_t> number = context.originals.numberOf(species);
    return core::Result<std::int64_t>{number.value_or(-1)};
  });
}

core::Result<ApiValue> partnerSpecies(const StoryGameContext& context) {
  return ApiValue{context.game().partner().state().species};
}

core::Result<ApiValue> recruited(const StoryGameContext& context, const ApiCall& call) {
  const auto species = call.text(0);
  if (!species) {
    return std::unexpected{species.error()};
  }
  if (context.desc.city != nullptr) {
    return ApiValue{context.desc.city->recruited(*species)};
  }
  return ApiValue{context.desc.packState != nullptr && context.desc.packState->recruited(*species)};
}

core::Result<ApiValue> setRecruited(const StoryGameContext& context, const ApiCall& call) {
  const auto species = call.text(0);
  if (!species) {
    return std::unexpected{species.error()};
  }
  bool joined = true;
  if (call.arguments().size() > 1) {
    const auto flag = call.boolean(1);
    if (!flag) {
      return std::unexpected{flag.error()};
    }
    joined = *flag;
  }
  if (context.desc.city != nullptr) {
    return done(context.desc.city->setRecruited(*species, joined));
  }
  if (context.desc.packState != nullptr) {
    context.desc.packState->setRecruited(*species, joined);
  }
  return ApiValue{};
}

core::Result<ApiValue> challenger(const StoryGameContext& context, const ApiCall& call) {
  const auto pool = call.text(0);
  if (!pool) {
    return std::unexpected{pool.error()};
  }
  const auto id = context.desc.challenges != nullptr ? context.desc.challenges->challenger(*pool)
                                                     : std::nullopt;
  return id ? ApiValue{*id} : ApiValue{};
}

core::Result<ApiValue> challengeRiddle(const StoryGameContext& context, const ApiCall& call) {
  const auto pool = call.text(0);
  if (!pool) {
    return std::unexpected{pool.error()};
  }
  const ChallengeRiddleEntry* riddle =
      context.desc.challenges != nullptr ? context.desc.challenges->riddle(*pool) : nullptr;
  return riddle != nullptr ? ApiValue{riddle->prompt} : ApiValue{};
}

// A riddle order's pool and answer number: (pool, answer).
struct RiddlePick {
  std::string_view pool;
  std::int64_t answer = 0;
};

core::Result<RiddlePick> riddlePick(const ApiCall& call) {
  const auto pool = call.text(0);
  if (!pool) {
    return std::unexpected{pool.error()};
  }
  const auto answer = call.integer(1);
  if (!answer) {
    return std::unexpected{answer.error()};
  }
  return RiddlePick{.pool = *pool, .answer = *answer};
}

core::Result<ApiValue> riddleAnswer(const StoryGameContext& context, const ApiCall& call) {
  const auto pick = riddlePick(call);
  if (!pick) {
    return std::unexpected{pick.error()};
  }
  const ChallengeRiddleEntry* riddle =
      context.desc.challenges != nullptr ? context.desc.challenges->riddle(pick->pool) : nullptr;
  if (riddle == nullptr || pick->answer < 1 ||
      std::cmp_greater(pick->answer, riddle->answers.size())) {
    return ApiValue{};
  }
  return ApiValue{riddle->answers[static_cast<std::size_t>(pick->answer - 1)]};
}

core::Result<ApiValue> solveRiddle(const StoryGameContext& context, const ApiCall& call) {
  const auto pick = riddlePick(call);
  if (!pick) {
    return std::unexpected{pick.error()};
  }
  if (context.desc.challenges == nullptr) {
    return core::fail(std::format("pool '{}' has no challenger out today", pick->pool));
  }
  return context.desc.challenges->solveRiddle(pick->pool, static_cast<std::int32_t>(pick->answer))
      .transform([](bool right) { return ApiValue{right}; });
}

template <class Order>
core::Result<ApiValue> challengeOrder(const StoryGameContext& context, const ApiCall& call,
                                      Order order) {
  const auto pool = call.text(0);
  if (!pool) {
    return std::unexpected{pool.error()};
  }
  if (context.desc.challenges == nullptr) {
    return core::fail(std::format("pool '{}' has no challenger out today", *pool));
  }
  return done(order(*context.desc.challenges, *pool));
}

} // namespace

core::Result<void> publishPackOrders(script::ApiRegistry& api, StoryGameContext& context) {
  namespace names = story_pack_api;
  namespace challenges = resident_challenge_api;
  const StoryGameContext* game = &context;
  return publishOrders(
      api,
      {{names::WideRegister, [game](const ApiCall& call) { return wideRegister(*game, call); }},
       {names::SetWideRegister, integerOrder<2>([game](const auto& operands) {
          return setWideRegister(*game, operands[0], operands[1]);
        })},
       {names::CopyWideRegister, integerOrder<2>([game](const auto& operands) {
          return copyWideRegister(*game, operands[0], operands[1]);
        })},
       {names::AddToWideRegister, integerOrder<2>([game](const auto& operands) {
          return changeWideRegister(*game, operands[0], operands[1], 1);
        })},
       {names::ReduceWideRegister, integerOrder<2>([game](const auto& operands) {
          return changeWideRegister(*game, operands[0], operands[1], -1);
        })},
       {names::StorePartnerSpeciesWide, integerOrder<1>([game](const auto& operands) {
          return storePartnerSpeciesWide(*game, operands[0]);
        })},
       {names::PartnerSpecies, [game](const ApiCall&) { return partnerSpecies(*game); }},
       {names::Recruited, [game](const ApiCall& call) { return recruited(*game, call); }},
       {names::SetRecruited, [game](const ApiCall& call) { return setRecruited(*game, call); }},
       {challenges::Challenger, [game](const ApiCall& call) { return challenger(*game, call); }},
       {challenges::ChallengeRiddle,
        [game](const ApiCall& call) { return challengeRiddle(*game, call); }},
       {challenges::RiddleAnswer,
        [game](const ApiCall& call) { return riddleAnswer(*game, call); }},
       {challenges::SolveRiddle, [game](const ApiCall& call) { return solveRiddle(*game, call); }},
       {challenges::ArmChallenge,
        [game](const ApiCall& call) {
          return challengeOrder(*game, call, [](ResidentChallenges& on, std::string_view pool) {
            return on.arm(pool);
          });
        }},
       {challenges::WinChallenge,
        [game](const ApiCall& call) {
          return challengeOrder(*game, call, [](ResidentChallenges& on, std::string_view pool) {
            return on.finish(pool, true);
          });
        }},
       {challenges::LoseChallenge, [game](const ApiCall& call) {
          return challengeOrder(*game, call, [](ResidentChallenges& on, std::string_view pool) {
            return on.finish(pool, false);
          });
        }}});
}

} // namespace dwe::session
