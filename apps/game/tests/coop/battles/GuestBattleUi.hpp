#pragma once

// The game pack's battle and partner menu documents in a windowless UI, as a guest's battle HUD
// shows them.

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "battle/screen/BattleScreenCommands.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app::test::guest_battle {

using dwe::screens::BattleView;

struct BattleUi {
  dwe::assets::MemoryFileSystem memory;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
  std::unique_ptr<dwe::localization::Catalog> texts;
  std::unique_ptr<dwe::ui::Ui> ui;
  dwe::input::InputState input{dwe::input::defaultActionMap()};

  BattleUi() {
    const std::filesystem::path pack{DWE_GAME_PACK};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{pack}) {
      if (entry.is_regular_file()) {
        std::ifstream stream{entry.path(), std::ios::binary};
        memory.addFile(
            std::filesystem::path{"packs/game"} / entry.path().lexically_relative(pack),
            std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}});
      }
    }
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    const auto location = [this](std::string_view root) {
      return dwe::assets::PackLocation{.fileSystem = &memory,
                                       .root = std::string{root},
                                       .origin = dwe::assets::PackOrigin::Engine};
    };
    const std::array locations{location("packs/base"), location("packs/game")};
    auto mounted = dwe::assets::VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*mounted));
    auto catalog = dwe::localization::Catalog::load(*files, "en");
    REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
    texts = std::make_unique<dwe::localization::Catalog>(std::move(*catalog));
    auto created = dwe::ui::Ui::create(dwe::ui::UiDesc{.files = files.get(),
                                                       .texts = texts.get(),
                                                       .width = 1280,
                                                       .height = 720,
                                                       .clock = {},
                                                       .scripts = {},
                                                       .cursor = {}});
    REQUIRE_MESSAGE(created.has_value(), created.error().message);
    ui = std::move(*created);
    for (const std::string_view name : {dwe::app::BattleDocument, dwe::app::PartnerMenuDocument}) {
      auto asset = dwe::assets::AssetId::parse("ui/" + std::string{name} + "/document");
      REQUIRE_MESSAGE(asset.has_value(), asset.error().message);
      auto loaded = ui->loadDocument(name, *asset);
      REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    }
  }

  void frames(int count) {
    for (int frame = 0; frame < count; ++frame) {
      ui->tick(input, 1.0 / 60.0);
      ui->update();
      input.endTick();
    }
  }

  // The guest's HUD as GuestBattleHud::publish shows it.
  void showHud(const BattleView& view) {
    dwe::screens::publish(*ui, dwe::screens::settingsOf(view), dwe::screens::BattleRevisionSetting);
    ui->setSetting(dwe::app::BattlePhaseSetting, std::string{dwe::app::FightPhase});
    if (!ui->isVisible(dwe::app::BattleDocument)) {
      ui->setSetting(dwe::app::BattleActiveSetting, true);
      ui->show(dwe::app::BattleDocument, true);
    }
  }
};

inline dwe::screens::ScreenSettings bagOfMeat(std::int32_t count) {
  dwe::screens::BagView bag;
  bag.slots.push_back({.empty = false,
                       .item = "meat",
                       .nameKey = "meat",
                       .descriptionKey = "meat",
                       .descriptionSpeciesKey = {},
                       .count = count,
                       .dimmed = false,
                       .usable = true,
                       .discardable = false,
                       .itemColor = 1,
                       .icon = {},
                       .iconRect = {},
                       .favorite = false});
  return dwe::screens::settingsOf(bag);
}

} // namespace dwe::app::test::guest_battle
