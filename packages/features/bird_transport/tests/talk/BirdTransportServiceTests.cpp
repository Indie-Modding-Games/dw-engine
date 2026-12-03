#include <dwe/session/bird_transport.hpp>
#include <dwe/session/story_lock.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "BirdTransportFixture.hpp"
#include "talk/BirdTransportService.hpp"

namespace dwe::features::bird_transport {
namespace {

using routing::MenuAction;
using Phase = BirdTransportPhase;

// The trip's MAPHEAD section and the variable of its map (the original ruleset).
constexpr std::uint16_t TravelSection = 0x4e3;
constexpr std::int32_t MapVariable = 247;

// The sounds the talk asks for, by slot and sound.
struct HeardSounds final : game::story::SoundPort {
  void playSound(std::int64_t slot, std::int64_t sound) override {
    heard.emplace_back(slot, sound);
  }

  std::vector<std::pair<std::int64_t, std::int64_t>> heard;
};

struct Talk {
  testing::TransportSession bird;
  HeardSounds sounds;
  session::StoryLock lock;
  BirdTransportService service{{.transport = bird.transport(), .sound = sounds, .lock = lock}};

  void walk(std::initializer_list<MenuAction> actions) {
    for (const MenuAction action : actions) {
      service.act(action);
    }
  }
};

} // namespace

TEST_CASE("the yes pays the trip and the story goes on at its section once the talk closed") {
  Talk talk;
  talk.bird.listDinoRegion(1800);
  REQUIRE(talk.service.open({.waits = true, .carrierSpecies = {}, .maps = nullptr}));
  CHECK_FALSE(talk.service.takeClosed().has_value());
  talk.walk({MenuAction::Confirm, MenuAction::Down, MenuAction::Confirm});
  CHECK(talk.service.talk().phase == Phase::Confirm);
  talk.walk({MenuAction::Confirm, MenuAction::Confirm});
  CHECK(talk.service.talk().phase == Phase::Closed);
  CHECK(talk.bird.money() == 300);
  CHECK(talk.bird.variable(MapVariable) == 0x4f);
  const auto closed = talk.service.takeClosed();
  REQUIRE(closed.has_value());
  REQUIRE(closed->has_value());
  CHECK((*closed)->section == TravelSection);
  CHECK_FALSE(talk.service.takeClosed().has_value());
}

TEST_CASE("a place the money does not pay for only sounds, and the no says goodbye") {
  Talk talk;
  talk.bird.listDinoRegion(100);
  REQUIRE(talk.service.open({.waits = true, .carrierSpecies = {}, .maps = nullptr}));
  talk.walk({MenuAction::Confirm, MenuAction::Confirm});
  CHECK(talk.service.talk().phase == Phase::List);
  REQUIRE(talk.sounds.heard.size() == 1);
  CHECK(talk.sounds.heard.front().second == 0xb);
  talk.walk({MenuAction::Cancel, MenuAction::Confirm});
  CHECK(talk.service.talk().phase == Phase::Closed);
  const auto closed = talk.service.takeClosed();
  REQUIRE(closed.has_value());
  CHECK_FALSE(closed->has_value());
  CHECK(talk.bird.money() == 100);
}

TEST_CASE("the yes-or-no wraps and its no leads to the farewell") {
  Talk talk;
  talk.bird.listDinoRegion(1800);
  REQUIRE(talk.service.open({.waits = false, .carrierSpecies = {}, .maps = nullptr}));
  talk.walk({MenuAction::Confirm, MenuAction::Confirm, MenuAction::Confirm});
  REQUIRE(talk.service.talk().phase == Phase::Choice);
  talk.walk({MenuAction::Up});
  CHECK(talk.service.talk().choice == 1);
  talk.walk({MenuAction::Down});
  CHECK(talk.service.talk().choice == 0);
  talk.walk({MenuAction::Down, MenuAction::Confirm});
  CHECK(talk.service.talk().phase == Phase::Farewell);
  talk.walk({MenuAction::Confirm});
  CHECK_FALSE(talk.service.active());
  CHECK_FALSE(talk.service.takeClosed().has_value());
}

TEST_CASE("a transport without rules stays closed and lets a waiting story go on") {
  session::BirdTransport bare{{}};
  HeardSounds sounds;
  const session::StoryLock lock;
  BirdTransportService service{{.transport = bare, .sound = sounds, .lock = lock}};
  CHECK_FALSE(service.open({.waits = true, .carrierSpecies = {}, .maps = nullptr}));
  CHECK_FALSE(service.active());
  const auto closed = service.takeClosed();
  REQUIRE(closed.has_value());
  CHECK_FALSE(closed->has_value());
}

} // namespace dwe::features::bird_transport
