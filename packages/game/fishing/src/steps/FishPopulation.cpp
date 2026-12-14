#include "steps/FishPopulation.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "fishing_math.hpp"

// The water of the fishing: the fish that live there and how they swim (fish.c).
namespace dwe::game::fishing {

namespace {

// FISH_tickFish and FISH_tickSeadramon: how fast a fish fades in and out, and its fixed speeds.
constexpr float AppearSpeed = 30.0F;
constexpr std::int32_t MaxSwimSpeed = 50;
constexpr std::int32_t MinApproachSpeed = 3;
constexpr std::int32_t SlowestSwim = 8;
constexpr std::int32_t SpeedPerDistance = 8;
constexpr std::int32_t SpeedDecayShift = 3;
// The sea serpent: its speed step, its turn per frame and how close a point of its path counts.
constexpr std::int32_t SerpentSpeedStep = 10;
constexpr std::int32_t SerpentTurn = 0x80;
constexpr std::int32_t SerpentReach = 10;
constexpr std::int32_t SerpentSpeedPerDistance = 10;
// FISHING_MAP_DATA's sea serpent times are HHMM, 9999 for none.
constexpr std::int32_t NoSeaSerpent = 9999;
constexpr std::int32_t TimeHour = 100;
// FISH_tickFishPopulation: the share of a kind is counted in 10000ths of its weight.
constexpr std::int32_t ShareScale = 10000;
// FISH_randomPointInSpot draws again while the point misses the water; a spot with no water in
// sight would hang the original, so the engine gives up after this many draws.
constexpr int SpotTries = 64;
constexpr int SpotCorners = 3;

// The kind with the fewest fish for its spot's weight; the last of equals.
std::size_t scarcestKind(std::span<const Fish> pool, std::span<const FishingSpot> spots) {
  const std::size_t kinds = spots.size();
  std::vector<std::int32_t> counts(kinds, 0);
  std::int32_t total = 0;
  for (const Fish& fish : pool) {
    if (fish.kind >= 0 && std::cmp_less(fish.kind, kinds)) {
      ++counts[static_cast<std::size_t>(fish.kind)];
      ++total;
    }
  }
  std::size_t best = 0;
  std::int32_t fewest = ShareScale + 1;
  for (std::size_t i = 0; i < kinds; ++i) {
    // With no fish yet the original divides by zero; every share counts as equal.
    const std::int32_t weight = total * spots[i].weight;
    const std::int32_t share = weight == 0 ? 0 : counts[i] * ShareScale / weight;
    if (share <= fewest) {
      fewest = share;
      best = i;
    }
  }
  return best;
}

// The bite chance of a fish kind for the bait's row of the table; 0 when either is out of it.
std::int32_t baitChance(const FishingTables& tables, std::int32_t row, std::int32_t kind) {
  if (row < 0 || std::cmp_greater_equal(row, tables.biteChances.size())) {
    return 0;
  }
  const auto& chances = tables.biteChances[static_cast<std::size_t>(row)];
  return std::cmp_less(kind, chances.size()) ? chances[static_cast<std::size_t>(kind)] : 0;
}

void swimAway(Fish& fish, glm::vec3 from) {
  fish.yaw = yawTowards(from, fish.position);
  fish.state = FishState::Leaving;
  fish.framesOnState = -1;
}

} // namespace

std::optional<glm::vec3> FishPopulation::randomPointInSpot(std::int32_t kind) {
  const auto& spots = frame_.setup.place.spots;
  if (kind < 0 || std::cmp_greater_equal(kind, spots.size()) ||
      spots[static_cast<std::size_t>(kind)].points.size() < SpotCorners) {
    return std::nullopt;
  }
  const auto& points = spots[static_cast<std::size_t>(kind)].points;
  const glm::vec2 min = frame_.view.screenMin();
  const glm::vec2 max = frame_.view.screenMax();
  const auto last = static_cast<std::int32_t>(points.size()) - 1;
  for (int attempt = 0; attempt < SpotTries; ++attempt) {
    // Three different corners, clamped to the screen, and a point between them.
    std::array<std::int32_t, SpotCorners> picked{};
    for (std::size_t t = 0; t < SpotCorners; ++t) {
      do {
        picked[t] = frame_.roll(0, last);
      } while (std::find(picked.begin(), picked.begin() + static_cast<std::ptrdiff_t>(t),
                         picked[t]) != picked.begin() + static_cast<std::ptrdiff_t>(t));
    }
    std::array<glm::ivec2, SpotCorners> corners{};
    for (std::size_t t = 0; t < SpotCorners; ++t) {
      const glm::ivec2 p = points[static_cast<std::size_t>(picked[t])];
      corners[t] = {
          std::clamp(p.x, static_cast<std::int32_t>(min.x), static_cast<std::int32_t>(max.x)),
          std::clamp(p.y, static_cast<std::int32_t>(min.y), static_cast<std::int32_t>(max.y))};
    }
    std::int32_t t = frame_.roll(0, FixedOne);
    glm::ivec2 pos = ((corners[0] * t) + (corners[1] * (FixedOne - t))) >> FixedShift;
    t = frame_.roll(0, FixedOne);
    pos = ((corners[2] * t) + (pos * (FixedOne - t))) >> FixedShift;
    const glm::vec2 screen{pos};
    if (screen.x < min.x || screen.x > max.x || screen.y < min.y || screen.y > max.y ||
        !frame_.isWaterOnScreen(glm::vec2{pos})) {
      continue;
    }
    if (const std::optional<glm::vec3> ground = frame_.view.toGround(screen)) {
      return ground;
    }
  }
  core::logDebug("[port:fishing] FISH_randomPointInSpot (fish.c:1559): spot {} has no water in "
                 "sight",
                 kind);
  return std::nullopt;
}

void FishPopulation::spawnRipple(std::int32_t kind, glm::vec3 position, float scareRadius,
                                 std::int32_t spread, std::int32_t scale) {
  const std::optional<std::size_t> slot = pond_.ripples.spawn(kind, position, scareRadius, scale);
  if (!slot) {
    return;
  }
  Ripple& ripple = pond_.ripples.at(*slot);
  ripple.position.x += static_cast<float>(frame_.roll(-spread, spread));
  ripple.position.z += static_cast<float>(frame_.roll(-spread, spread));
  ripple.position.y = 0.0F;
  FishingEvent event{.kind = FishingEventKind::Ripple, .value = kind, .size = scale};
  event.position = ripple.position;
  frame_.out.events.push_back(event);
}

void FishPopulation::tick() {
  pond_.ripples.tick();
  pond_.markers.tick();
  tickPopulation();
}

void FishPopulation::tickPopulation() {
  if (pond_.scaredPause > 0) {
    --pond_.scaredPause;
  } else {
    if (std::cmp_less(pond_.fish.size(), frame_.setup.rules.population.spawnBelow)) {
      spawnFish(static_cast<std::int32_t>(scarcestKind(pond_.fish, frame_.setup.place.spots)));
    }
    if (scene_.frame %
                static_cast<std::uint32_t>(std::max(frame_.setup.rules.seaSerpent.checkEvery, 1)) ==
            0 &&
        std::ranges::any_of(frame_.setup.place.seaSerpentTimes,
                            [this](std::int32_t time) {
                              return time != NoSeaSerpent && time / TimeHour == frame_.input.hour;
                            }) &&
        // FISH_isSeadramonSpawned: one sea serpent at a time.
        std::ranges::none_of(pond_.fish, [](const Fish& f) { return f.kind == SeaSerpentKind; }) &&
        !scene_.fight.fish) {
      spawnSeaSerpent();
    }
  }
  for (std::size_t i = 0; i < pond_.fish.size();) {
    tickFish(pond_.fish[i]);
    if (pond_.fish[i].opacity <= 0 && pond_.fish[i].state == FishState::Leaving) {
      pond_.fish.erase(pond_.fish.begin() + static_cast<std::ptrdiff_t>(i));
    } else {
      ++i;
    }
  }
}

void FishPopulation::spawnFish(std::int32_t kind) {
  if (std::cmp_greater_equal(pond_.fish.size(), frame_.setup.rules.population.pool) ||
      std::cmp_greater_equal(kind, frame_.setup.tables.kinds.size())) {
    return;
  }
  const FishKind& info = frame_.setup.tables.kinds[static_cast<std::size_t>(kind)];
  Fish fish{.kind = kind,
            .size = frame_.roll(info.size.min, info.size.max),
            .lifetime = frame_.roll(frame_.setup.rules.population.lifetime.min,
                                    frame_.setup.rules.population.lifetime.max)};
  const std::optional<glm::vec3> from = randomPointInSpot(kind);
  const std::optional<glm::vec3> to = randomPointInSpot(kind);
  if (!from || !to) {
    return;
  }
  fish.position = *from;
  fish.yaw = yawTowards(*from, *to);
  pond_.fish.push_back(fish);
}

void FishPopulation::spawnSeaSerpent() {
  if (std::cmp_greater_equal(pond_.fish.size(), frame_.setup.rules.population.pool) ||
      frame_.setup.place.seaSerpentPath.size() < 2) {
    return;
  }
  const std::optional<glm::vec3> start =
      frame_.view.toGround(glm::vec2{frame_.setup.place.seaSerpentPath[0]});
  const std::optional<glm::vec3> next =
      frame_.view.toGround(glm::vec2{frame_.setup.place.seaSerpentPath[1]});
  if (!start || !next) {
    return;
  }
  Fish serpent{.kind = SeaSerpentKind,
               .size = frame_.roll(frame_.setup.tables.seaSerpent.size.min,
                                   frame_.setup.tables.seaSerpent.size.max),
               .position = *start,
               .yaw = yawTowards(*start, *next),
               .lifetime = frame_.roll(frame_.setup.rules.population.lifetime.min,
                                       frame_.setup.rules.population.lifetime.max),
               .pathStep = 1};
  // The original's turn history is one global that keeps the last serpent's turns (zero at
  // boot); a new serpent starts with its whole body along its first heading.
  serpent.turns.fill(serpent.yaw);
  core::logDebug("[port:fishing] FISH_spawnSeadramon (fish.c:2599): the sea serpent appears");
  pond_.fish.push_back(serpent);
}

void FishPopulation::tickSeaSerpent(Fish& fish) {
  if (fish.pathStep >= frame_.setup.place.seaSerpentPath.size()) {
    fish.speed = std::clamp(fish.speed + SerpentSpeedStep, 0, MaxSwimSpeed);
    fish.position += forward(fish.yaw) * static_cast<float>(fish.speed);
    fish.opacity = std::clamp(fish.opacity - FadeStep, 0, OpaqueFish);
    if (fish.opacity <= 0) {
      fish.state = FishState::Leaving;
    }
  } else if (const std::optional<glm::vec3> target = frame_.view.toGround(
                 glm::vec2{frame_.setup.place.seaSerpentPath[fish.pathStep]})) {
    fish.opacity = std::clamp(fish.opacity + FadeStep, 0, OpaqueFish);
    const std::int32_t turn =
        toOriginalAngle(wrapAngle(yawTowards(fish.position, *target) - fish.yaw));
    fish.speed = std::clamp(fish.speed + (turn != 0 ? -SerpentSpeedStep : SerpentSpeedStep), 0,
                            MaxSwimSpeed);
    fish.yaw += fromOriginalAngle(std::clamp(turn, -SerpentTurn, SerpentTurn));
    fish.position += forward(fish.yaw) * static_cast<float>(fish.speed);
    const auto distance = static_cast<std::int32_t>(groundDistance(fish.position, *target));
    if (distance <= std::max(fish.speed, SerpentReach)) {
      ++fish.pathStep;
    }
    fish.speed = std::max(distance / SerpentSpeedPerDistance, 1);
  } else {
    ++fish.pathStep;
  }
  ++fish.framesOnState;
  ++fish.animationPhase;
  pushSeaSerpentTurn(fish.turns, fish.yaw);
}

// checkAttractor in FISH_tickFish: the scaring ripple sends the fish away; the bait it likes
// draws it to the bobber.
void FishPopulation::watchForBait(Fish& fish, const FishKind& info) {
  if (const Ripple* scare = pond_.ripples.attractor();
      scare != nullptr &&
      groundDistance(scare->position, fish.position) <= pond_.ripples.attractRadius()) {
    pond_.scaredPause = frame_.setup.rules.population.scaredPause;
    swimAway(fish, scare->position);
    return;
  }
  if (!info.attractedBy || *info.attractedBy != scene_.rod.bait) {
    return;
  }
  const float distance = groundDistance(scene_.tackle.bobber.position, fish.position);
  if (distance <= static_cast<float>(frame_.setup.rules.bites.reach) ||
      distance >= static_cast<float>(frame_.setup.rules.bites.attractReach)) {
    return;
  }
  fish.yaw = yawTowards(fish.position, scene_.tackle.bobber.position);
  fish.speed = std::clamp(static_cast<std::int32_t>(distance) / SpeedPerDistance, MinApproachSpeed,
                          std::max(MinApproachSpeed, std::min(MaxSwimSpeed, fish.size)));
  fish.state = FishState::Swimming;
  fish.framesOnState = -1;
}

void FishPopulation::tickFish(Fish& fish) {
  if (fish.kind == SeaSerpentKind) {
    tickSeaSerpent(fish);
    return;
  }
  const FishKind& info = frame_.setup.tables.kinds[static_cast<std::size_t>(fish.kind)];
  const auto pickNextMove = [&] {
    fish.timeNextMove = frame_.roll(info.moveDelay.min, info.moveDelay.max);
    fish.state = FishState::Idle;
    fish.framesOnState = -1;
  };
  switch (fish.state) {
  case FishState::Appearing:
    fish.position += forward(fish.yaw) * AppearSpeed;
    fish.opacity = std::clamp(fish.opacity + FadeStep, 0, OpaqueFish);
    if (fish.opacity == OpaqueFish) {
      pickNextMove();
    }
    break;
  case FishState::Idle:
    if (--fish.lifetime == 0) {
      swimAway(fish, frame_.input.player);
      break;
    }
    if (--fish.timeNextMove == 0) {
      if (const std::optional<glm::vec3> target = randomPointInSpot(fish.kind)) {
        fish.yaw = yawTowards(fish.position, *target);
        const auto distance = static_cast<std::int32_t>(groundDistance(fish.position, *target));
        fish.speed = std::clamp(distance / SpeedPerDistance, 0, std::min(MaxSwimSpeed, fish.size));
      }
      fish.state = FishState::Swimming;
      fish.framesOnState = -1;
      break;
    }
    watchForBait(fish, info);
    break;
  case FishState::Swimming:
    fish.position += forward(fish.yaw) * static_cast<float>(fish.speed);
    fish.speed -= fish.speed >> SpeedDecayShift;
    if (fish.speed < SlowestSwim) {
      pickNextMove();
      break;
    }
    watchForBait(fish, info);
    break;
  case FishState::Leaving:
    fish.position += forward(fish.yaw) * LeaveSpeed;
    fish.opacity = std::clamp(fish.opacity - FadeStep, 0, OpaqueFish);
    break;
  default:
    break;
  }
  ++fish.framesOnState;
  ++fish.animationPhase;
}

std::int32_t boostedBiteChance(std::int32_t chance, std::int32_t percent) {
  if (chance <= 0 || percent == 0) {
    return chance;
  }
  return std::clamp(chance * (100 + percent) / 100, 1, 100);
}

std::optional<std::size_t> FishPopulation::findFishToBite() {
  if (scene_.fight.fish) {
    return std::nullopt;
  }
  const BiteRules& bites = frame_.setup.rules.bites;
  const std::int32_t row = scene_.rod.bait - frame_.setup.tables.firstBait;
  for (std::size_t i = 0; i < pond_.fish.size(); ++i) {
    const Fish& fish = pond_.fish[i];
    if (groundDistance(fish.position, scene_.tackle.bobber.position) >
        static_cast<float>(bites.reach)) {
      continue;
    }
    std::int32_t chance = 0;
    if (fish.kind == SeaSerpentKind) {
      if (scene_.frame %
              static_cast<std::uint32_t>(std::max(frame_.setup.rules.seaSerpent.biteEvery, 1)) !=
          0) {
        continue;
      }
      chance = frame_.setup.rules.seaSerpent.biteChance;
    } else {
      if (scene_.frame % static_cast<std::uint32_t>(std::max(bites.every, 1)) != 0 ||
          (fish.state != FishState::Idle && fish.state != FishState::Swimming)) {
        continue;
      }
      chance = boostedBiteChance(baitChance(frame_.setup.tables, row, fish.kind),
                                 frame_.setup.boosts.biteBonus);
    }
    pond_.markers.spawn(chance != 0, fish.position);
    frame_.emitAt(FishingEventKind::Marker, chance == 0 ? 0 : 1, fish.position);
    if (chance < frame_.roll(1, 100)) {
      continue;
    }
    return i;
  }
  return std::nullopt;
}

} // namespace dwe::game::fishing
