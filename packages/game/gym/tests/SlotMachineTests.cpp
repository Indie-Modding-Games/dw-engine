#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "GymFakePorts.hpp"

using namespace dwe::game::gym;
using namespace dwe::game::gym::testing;

TEST_CASE("gym.md slots: the box grows before the reels start and the rate waits for it to "
          "shrink away, with the textbox closed") {
  using dwe::game::gym::SlotMachine;
  using dwe::game::gym::SlotRules;
  SlotRules rules;
  rules.reels = {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}};
  rules.assistByRoll = {0};
  rules.jackpotSymbol = 7;
  rules.spinSpeed = 1024;
  rules.cellPixels = 32;
  rules.resultFrames = 30;
  rules.payouts = {.jackpot = 100, .ownSymbol = 40, .triple = 20, .miss = 5};
  FakePorts ports;
  SlotMachine slots{rules, 1, ports};
  slots.startSpin();
  // Four frames of growing: the auto start waits for the box to stand.
  for (int frame = 0; frame < 4; ++frame) {
    CHECK_FALSE(slots.standing());
    slots.tick(ports, false);
  }
  CHECK(slots.standing());
  // Three presses stop the reels; the line then shows until confirm.
  int frames = 0;
  while (!slots.closing() && frames < 2000) {
    slots.tick(ports, frames % 20 == 0);
    ++frames;
  }
  REQUIRE(slots.closing());
  CHECK(ports.textboxesClosed == 1);
  CHECK_FALSE(slots.result().has_value());
  for (int frame = 0; frame < 4; ++frame) {
    slots.tick(ports, false);
    CHECK_FALSE(slots.result().has_value());
  }
  slots.tick(ports, false);
  CHECK(slots.result().has_value());
  CHECK(ports.textboxesClosed == 1);
}

TEST_CASE("gym.md slots: the third reel stops where the player pressed, so a round with no "
          "assist can still be won") {
  using dwe::game::gym::SlotMachine;
  using dwe::game::gym::SlotRules;
  SlotRules rules;
  rules.reels = {{1, 1, 1}, {1, 1, 1}, {1, 2, 3}};
  rules.assistByRoll = {0};
  rules.jackpotSymbol = 7;
  rules.spinSpeed = 8;
  rules.cellPixels = 32;
  rules.resultFrames = 30;
  rules.payouts = {.jackpot = 100, .ownSymbol = 40, .triple = 20, .miss = 5};
  int triples = 0;
  for (int pressFrame = 0; pressFrame < 24; ++pressFrame) {
    FakePorts ports;
    SlotMachine slots{rules, 5, ports};
    slots.startSpin();
    int frame = 0;
    while (!slots.closing() && frame < 2000) {
      const bool confirm = frame == 10 || frame == 20 || frame == 30 + pressFrame;
      slots.tick(ports, confirm);
      ++frame;
    }
    REQUIRE(slots.closing());
    REQUIRE(slots.payout().has_value());
    triples += *slots.payout() == rules.payouts.triple ? 1 : 0;
  }
  // The original slipped the third reel one or two cells past a triple, so this never paid.
  CHECK(triples > 0);
}
