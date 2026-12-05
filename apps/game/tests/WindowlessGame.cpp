#include "WindowlessGame.hpp"

#include <CoreYaml.hpp>
#include <SaveFile.hpp>
#include <SessionSystem.hpp>

#include <doctest/doctest.h>

#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "packages/game/evolution/tests/fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"

namespace dwe::app::test {

namespace items = game::inventory::testing;
using session::testing::errorOf;

WindowlessGame::WindowlessGame(const session::testing::TestPacks& packs,
                               game::save::SaveStorage* storage, std::uint64_t seed) {
  const game::evolution::testing::TableFixture forms;
  auto evolution = session::testing::evolutionAdapter(packs, forms);
  auto inventory = std::make_unique<session::InventoryAdapter>(
      session::InventoryAdapterDesc{.files = &packs.files(),
                                    .items = items::fixtureItems(),
                                    .effects = items::fixtureEffects(),
                                    .evolution = evolution.get()});
  inventory_ = inventory.get();
  std::vector<std::unique_ptr<session::SessionSystem>> systems;
  systems.push_back(std::move(evolution));
  systems.push_back(std::move(inventory));
  session_ = session::testing::newGameWith(packs, std::move(systems), storage, seed);
}

std::unique_ptr<WindowlessGame> WindowlessGame::started(const session::testing::TestPacks& packs,
                                                        game::save::SaveStorage* storage,
                                                        std::uint64_t seed) {
  return std::unique_ptr<WindowlessGame>{new WindowlessGame{packs, storage, seed}};
}

std::unique_ptr<WindowlessGame> WindowlessGame::loaded(const session::testing::TestPacks& packs,
                                                       std::string_view saveText) {
  auto game = started(packs, nullptr, 1);
  const auto file = game::save::parseSaveFile(saveText);
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const auto loaded = game->session().saves().loadFile(*file);
  REQUIRE_MESSAGE(loaded.has_value(), errorOf(loaded));
  return game;
}

std::string WindowlessGame::saveText() const {
  const auto file = session_->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const auto text = game::save::writeSaveFile(*file);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  return *text;
}

void WindowlessGame::standOn(std::string_view map) {
  auto file = session_->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  core::YamlNode origin = core::YamlNode::sequence();
  for (int axis = 0; axis < 3; ++axis) {
    origin.append(core::YamlNode::scalar("0"));
  }
  core::YamlNode place = core::YamlNode::mapping();
  place.set("map", core::YamlNode::scalar(std::string{map}));
  place.set("position", std::move(origin));
  place.set("yaw", core::YamlNode::scalar("0"));
  file->sections["field"].state = std::move(place);
  const auto loaded = session_->saves().loadFile(*file);
  REQUIRE_MESSAGE(loaded.has_value(), errorOf(loaded));
}

} // namespace dwe::app::test
