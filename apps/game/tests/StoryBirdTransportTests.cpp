#include <BirdTransportPort.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/session/story_scenes.hpp>

#include <doctest/doctest.h>
#include <testing/FakeFieldQueries.hpp>

#include <optional>
#include <utility>

#include "StoryBirdTransport.hpp"

namespace dwe::app {
namespace {

using features::bird_transport::BirdTransportOpening;
using features::field::FakeFieldQueries;

class SeenTransport final : public features::bird_transport::BirdTransportPort {
public:
  void open(const BirdTransportOpening& opening) override { opened = opening; }
  void update(session::StoryScenes& /*scenes*/) override {}
  void press(const input::InputState& /*input*/) override {}
  [[nodiscard]] bool active() const override { return opened.has_value(); }

  std::optional<BirdTransportOpening> opened;
};

assets::MapDocument mapWithCarrier() {
  assets::MapDocument map;
  for (const auto& [species, script] : {std::pair{"carrier", 4}, std::pair{"walker", 5}}) {
    assets::MapNpc npc;
    npc.digimon = species;
    npc.scriptId = script;
    map.npcs.push_back(npc);
  }
  return map;
}

} // namespace

TEST_CASE("story bird transport: the carrier is the map's NPC the operand names") {
  FakeFieldQueries field;
  field.enter(mapWithCarrier(), "map.beach");
  SeenTransport transport;
  const session::StoryScreenRequest request{
      .screen = session::StoryScreen::BirdTransport, .first = 4, .waits = true};
  REQUIRE(openBirdTransport(transport, request, field));
  REQUIRE(transport.opened.has_value());
  CHECK(transport.opened->carrierSpecies == "carrier");
  CHECK(transport.opened->waits);
  CHECK(transport.opened->maps == nullptr);
}

TEST_CASE("story bird transport: other screens are left alone") {
  FakeFieldQueries field;
  field.enter(mapWithCarrier(), "map.beach");
  SeenTransport transport;
  const session::StoryScreenRequest request{.screen = session::StoryScreen::ItemKeeper, .first = 4};
  CHECK_FALSE(openBirdTransport(transport, request, field));
  CHECK_FALSE(transport.opened.has_value());
}

} // namespace dwe::app
