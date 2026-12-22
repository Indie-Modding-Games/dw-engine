#pragma once

#include <CardDuelAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "packages/session/src/story_routines/routines.hpp"
#include "packages/session/src/story_scenes_context.hpp"
#include "session_fixture.hpp"

namespace dwe::session::testing {

// The fixture card pack (or only its pack.yaml), mounted as the card disc's pack would be; `more`
// adds files under duel_base before the mount.
class CardPack {
public:
  explicit CardPack(bool present = true,
                    const std::function<void(assets::MemoryFileSystem&)>& more = {}) {
    if (present) {
      game::card_duel::test::addFixtureCardPack(memory_, "duel_base");
    } else {
      memory_.addFile("duel_base/pack.yaml", "id: duel_base\nversion: 0.1.0\nlayer: base\n");
    }
    if (more) {
      more(memory_);
    }
    const std::array<assets::PackLocation, 1> packs{
        assets::PackLocation{.fileSystem = &memory_,
                             .root = "duel_base",
                             .fillsGaps = false,
                             .origin = assets::PackOrigin::Engine}};
    auto mounted = assets::VirtualFileSystem::mount(packs);
    REQUIRE_MESSAGE(mounted.has_value(), errorOf(mounted));
    files_ = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
  }
  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *files_; }

private:
  assets::MemoryFileSystem memory_;
  std::unique_ptr<assets::VirtualFileSystem> files_;
};

template <class System>
System* adopt(std::vector<std::unique_ptr<SessionSystem>>& systems,
              std::unique_ptr<System> system) {
  System* raw = system.get();
  systems.push_back(std::move(system));
  return raw;
}

struct CardSystems {
  InventoryAdapter* inventory = nullptr;
  StoryAdapter* story = nullptr;
  CardDuelAdapter* duels = nullptr;
};

// The bag, the story and the card duels on the card pack, added to a new game's systems.
inline CardSystems addCardSystems(std::vector<std::unique_ptr<SessionSystem>>& systems,
                                  const TestPacks& packs, const CardPack& cards) {
  namespace items = game::inventory::testing;
  CardSystems made;
  made.inventory = adopt(systems, std::make_unique<InventoryAdapter>(
                                      InventoryAdapterDesc{.files = &packs.files(),
                                                           .items = items::fixtureItems(),
                                                           .effects = items::fixtureEffects(),
                                                           .evolution = nullptr}));
  made.story =
      adopt(systems, std::make_unique<StoryAdapter>(StoryAdapterDesc{.files = &packs.files()}));
  made.duels = adopt(
      systems, std::make_unique<CardDuelAdapter>(CardDuelAdapterDesc{
                   .files = &cards.files(), .story = made.story, .inventory = made.inventory}));
  return made;
}

// The story's scenes with routine 265 on the card duels, its mode and answer in `operand`.
inline std::unique_ptr<StoryScenesContext>
cardDuelScenes(GameSession& session, const CardSystems& systems, std::int32_t operand) {
  auto scenes = std::make_unique<StoryScenesContext>(StoryScenesDesc{.story = systems.story});
  scenes->session = &session;
  scenes->setup.cardDuel = systems.duels;
  scenes->rules.operandVariable = operand;
  REQUIRE(registerCardDuelRoutine(*scenes));
  return scenes;
}

} // namespace dwe::session::testing
