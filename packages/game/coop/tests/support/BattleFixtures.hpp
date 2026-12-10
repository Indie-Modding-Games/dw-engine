#pragma once

#include <CoopBattle.hpp>
#include <CoopLink.hpp>
#include <CoopProtocol.hpp>
#include <NetLoopback.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "MessageRoundTrip.hpp"
#include "coop_pair.hpp"

namespace dwe::game::coop::test {

inline BattleFighterProfile fighter() {
  return {.species = "agumon",
          .stats = {1200, 800, 150, 120, 100, 90},
          .hp = 1100,
          .mp = 600,
          .chargeMode = 1,
          .equipped = {0, 3, -1, 15},
          .discipline = 50,
          .tiredness = 10,
          .sick = false,
          .injured = true,
          .knownMoves = {"spit_fire", "sticky_net"},
          .startStance = 1};
}

inline BattleSpoils spoils() {
  return {.hp = 900,
          .mp = 500,
          .statGains = {10, 0, 2, 1, 0, 3},
          .learnedMoves = {"heat_laser"},
          .injured = false,
          .care = {2, -1, 5, 1},
          .food = -3,
          .livesLost = 0,
          .elapsedMinutes = 3,
          .hourCrossed = true,
          .lifetimeHoursLost = 0,
          .departure = 0,
          .commandsLearned = {3, 8},
          .mpDiscountLearned = 10,
          .counters = {4, 1, 2, 0},
          .anyoneHit = true,
          .partnerHit = true,
          .frames = 600};
}

// The spoils of guest `guest`'s partner, as the host hands them to the referee's end.
inline std::vector<std::pair<PlayerId, BattleSpoils>> spoilsOf(PlayerId guest) {
  return {{guest, spoils()}};
}

inline BattleFrame frame(std::uint32_t battle, std::uint32_t number) {
  return {.battle = battle,
          .frame = number,
          .phase = BattlePhase::Fight,
          .command = 3,
          .menu = {11, 1, 7, 6, 5, 4, 2, 10, 9, 8, 3},
          .bagAvailable = true,
          .finisherCharging = false,
          .fighters = {{.hp = 1000, .mp = 500, .maxHp = 1200, .maxMp = 800},
                       {.hp = 0, .mp = 10, .maxHp = 300, .maxMp = 100, .down = true}},
          .figures = {{.slot = PartnerFigureSlot,
                       .x = -1200,
                       .z = 3400,
                       .yaw = 0x4000,
                       .clip = 0x2E,
                       .starts = 7,
                       .frozen = false,
                       .pace = 16},
                      {.slot = 5, .x = 200, .z = -40, .yaw = 3, .clip = 1, .starts = 2}},
          .throws = {}};
}

inline BattleFolderPlate fullPlate() {
  return {.active = BattleOrderShown{.slot = 3, .target = 2},
          .phase = LastOrderPhase,
          .phasePercent = 100,
          .committed = true,
          .queue = {{.slot = 0, .target = 1}, {.slot = 2, .target = std::nullopt}},
          .target = 6,
          .stance = static_cast<std::uint8_t>(LastStance),
          .bar = 0xFFFF,
          .barMax = 0xFFFF,
          .brokenSeconds = 255,
          .stanceDelaySeconds = 200,
          .notice = BattleOrderNotice{
              .slot = 1, .end = LastOrderEnd, .problem = LastOrderProblem, .by = 3}};
}

inline BattleAction act(std::uint32_t battle, BattleActionKind kind, std::int32_t value = 0,
                        std::string item = {}) {
  return {.battle = battle, .kind = kind, .value = value, .item = std::move(item)};
}

inline BattleEnd ending(std::uint32_t battle, BattleOutcome outcome = BattleOutcome::Victory,
                        std::vector<std::int16_t> leftMap = {}, std::int32_t bits = 0,
                        std::optional<BattleSpoils> spoils = std::nullopt) {
  return {.battle = battle,
          .outcome = outcome,
          .leftMap = std::move(leftMap),
          .bits = bits,
          .spoils = std::move(spoils)};
}

// A host and a guest linked over a simulated network, both ready.
// The host's battle on the forest against one enemy, the guest fighting along.
inline BattleBegin forestBattle(std::uint32_t battle) {
  return {.battle = battle,
          .starter = HostPlayerId,
          .ask = 0,
          .mapId = "forest",
          .enemyNpcs = {2},
          .species = {"gabumon", "kunemon", "agumon"},
          .fixedFight = false,
          .allies = {GuestPlayerId}};
}

// A battle frame with every fighter, figure and folder slot filled.
inline BattleFrame fullFrame() {
  BattleFrame full = frame(1, 1);
  full.fighters.assign(MaxBattleFighters, {.hp = 1, .mp = 1, .maxHp = 1, .maxMp = 1});
  full.figures.assign(MaxBattleFigures, {.slot = 300, .x = -999'999, .z = 999'999});
  full.folder = fullPlate();
  return full;
}

struct Linked {
  test::CoopPair pair;
  CoopLink& host = pair.host();
  CoopLink& guest = pair.guest();
  net::LoopbackNetwork& network = pair.network();

  Linked() { pump(); }
  void pump() { pair.pump(); }
};

} // namespace dwe::game::coop::test
