#pragma once

#include <BirdTransportFeature.hpp>
#include <dwe/game/inventory/inventory.hpp>
#include <dwe/game/story/story_state.hpp>
#include <dwe/session/bird_transport.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/story_adapter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "game_pack_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"

namespace dwe::features::bird_transport::testing {

// The trigger that lists the dino region, the third of the six places: 1500 bits to map 0x4f.
inline constexpr std::int32_t DinoTrigger = 0xbc;

// A session on the original ruleset whose systems hold a bag, the story and the transport.
class TransportSession {
public:
  TransportSession() {
    std::vector<std::unique_ptr<session::SessionSystem>> systems;
    auto evolution = session::testing::evolutionAdapter(packs_, forms_);
    auto bag = std::make_unique<session::InventoryAdapter>(
        session::InventoryAdapterDesc{.files = &packs_.files(),
                                      .items = game::inventory::testing::fixtureItems(),
                                      .effects = game::inventory::testing::fixtureEffects(),
                                      .evolution = evolution.get()});
    auto story = std::make_unique<session::StoryAdapter>(
        session::StoryAdapterDesc{.files = &packs_.files()});
    auto transport = std::make_unique<session::BirdTransport>(session::BirdTransportDesc{
        .files = &packs_.files(), .inventory = bag.get(), .story = story.get()});
    inventory_ = bag.get();
    story_ = story.get();
    transport_ = transport.get();
    systems.push_back(std::move(evolution));
    systems.push_back(std::move(bag));
    systems.push_back(std::move(story));
    systems.push_back(std::move(transport));
    session_ = session::testing::newGameWith(packs_, std::move(systems));
  }

  // The dino region listed and `money` in the bag.
  void listDinoRegion(std::int32_t money) const {
    REQUIRE(story_->state().setTrigger(DinoTrigger, true));
    auto& bag = inventory_->inventory();
    bag.spendMoney(bag.money());
    bag.addMoney(money);
  }

  [[nodiscard]] session::BirdTransport& transport() const { return *transport_; }
  [[nodiscard]] const session::GameSession& session() const { return *session_; }
  [[nodiscard]] std::int32_t money() const { return inventory_->inventory().money(); }
  [[nodiscard]] std::int64_t variable(std::int32_t index) const {
    return story_->state().variable(index).value_or(0);
  }

private:
  session::testing::TestPacks packs_;
  game::evolution::testing::TableFixture forms_;
  session::BirdTransport* transport_ = nullptr;
  session::InventoryAdapter* inventory_ = nullptr;
  session::StoryAdapter* story_ = nullptr;
  std::unique_ptr<session::GameSession> session_;
};

// The feature on that session, drawn by the game pack's bird_transport document.
struct FeatureFixture {
  TransportSession bird;
  ui::fixture::Screen screen{"bird_transport"};
  std::unique_ptr<BirdTransportFeature> feature = BirdTransportFeature::create(
      {.transport = bird.transport(), .ui = *screen.ui, .session = bird.session()});
};

} // namespace dwe::features::bird_transport::testing
