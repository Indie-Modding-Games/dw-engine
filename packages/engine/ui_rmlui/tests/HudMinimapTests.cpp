#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "ScreenChecks.hpp"
#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {
namespace {

using fixture::walkableGrid;

// The HUD in a skin with a 4 by 2 walkable map shown on the minimap.
std::unique_ptr<Ui> minimapHud(Content& content, std::string_view skin, std::string_view mapName) {
  auto ui = hudUi(content, skin);
  ui->setMinimap(walkableGrid(4, 2), mapName);
  return ui;
}

struct Disc {
  float centreX;
  float centreY;
  float radius;
};

// Where the HUD draws the minimap's disc.
Disc minimapDisc(const Ui& ui) {
  const auto frame = ui.elementRect("hud", "minimap-frame");
  REQUIRE(frame.has_value());
  const Ui::Rect box = frame.value_or(Ui::Rect{});
  return {.centreX = (box.left + box.right) / 2.0F,
          .centreY = (box.top + box.bottom) / 2.0F,
          .radius = (box.right - box.left) / 2.0F};
}

} // namespace

TEST_CASE("the HUD shows the minimap unless it is off or the game does not allow it now") {
  Content content;
  auto ui = hudUi(content);
  ui->update();
  // Unset, and the old auto, show it with either skin.
  CHECK_FALSE(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("minimap", std::string{"off"});
  CHECK(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("minimap", std::string{"on"});
  CHECK_FALSE(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("minimap", std::string{"auto"});
  CHECK_FALSE(ui->elementHasClass("hud", "minimap", "hidden"));
  // The old boolean setting's false is off too.
  ui->setSetting("minimap", false);
  CHECK(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("minimap", std::string{"on"});

  // A scene, a talk, a menu or a minigame (hud.minimap_allowed false) and a battle hide it, and
  // it comes back with the field.
  ui->setSetting("hud.minimap_allowed", false);
  CHECK(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("hud.minimap_allowed", true);
  CHECK_FALSE(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("battle.active", true);
  CHECK(ui->elementHasClass("hud", "minimap", "hidden"));
  ui->setSetting("battle.active", false);
  CHECK_FALSE(ui->elementHasClass("hud", "minimap", "hidden"));
}

TEST_CASE("the HUD shows a small map whole, with the player and the partner where they are") {
  Content content;
  auto ui = hudUi(content);

  // The disc shows 500 units round the middle of a map this small: (200, 100).
  MinimapGrid grid = walkableGrid(4, 2);
  ui->setMinimap(grid, "Ciudad <Archivo>");
  ui->setMinimapMarkers(MinimapMarker{.x = 200.0F, .z = 100.0F, .facingX = 1.0F, .facingZ = 0.0F},
                        std::nullopt);
  ui->update();
  CHECK(ui->elementText("hud", "minimap-name") == "Ciudad &lt;Archivo&gt;");
  const auto [centreX, centreY, discRadius] = minimapDisc(*ui);
  const auto player = ui->elementCenter("hud", "minimap-player");
  REQUIRE(player.has_value());
  CHECK(player->x == doctest::Approx(centreX).epsilon(0.02));
  CHECK(player->y == doctest::Approx(centreY).epsilon(0.02));

  // The map stays and the player walks on it; east is to the right and south down.
  ui->setMinimapMarkers(MinimapMarker{.x = 100.0F, .z = 150.0F, .facingX = 0.0F, .facingZ = 1.0F},
                        MinimapMarker{.x = 300.0F, .z = 50.0F, .facingX = 0.0F, .facingZ = -1.0F});
  ui->update();
  const auto moved = ui->elementCenter("hud", "minimap-player");
  const auto partner = ui->elementCenter("hud", "minimap-partner");
  REQUIRE(moved.has_value());
  REQUIRE(partner.has_value());
  CHECK(centreX - moved->x == doctest::Approx(discRadius * 0.2F).epsilon(0.05));
  CHECK(moved->y - centreY == doctest::Approx(discRadius * 0.1F).epsilon(0.05));
  CHECK(partner->x - centreX == doctest::Approx(discRadius * 0.2F).epsilon(0.05));
  CHECK(centreY - partner->y == doctest::Approx(discRadius * 0.1F).epsilon(0.05));
  CHECK_FALSE(ui->elementHasClass("hud", "minimap-partner", "pinned"));

  // A partner out of view waits on the rim, in its direction.
  ui->setMinimapMarkers(MinimapMarker{.x = 100.0F, .z = 150.0F, .facingX = 0.0F, .facingZ = 1.0F},
                        MinimapMarker{.x = 3100.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = 1.0F});
  ui->update();
  const auto pinned = ui->elementCenter("hud", "minimap-partner");
  REQUIRE(pinned.has_value());
  CHECK(ui->elementHasClass("hud", "minimap-partner", "pinned"));
  CHECK(pinned->x - centreX == doctest::Approx(discRadius * MinimapMarkRim).epsilon(0.05));
  CHECK(pinned->y == doctest::Approx(centreY).epsilon(0.02));

  // A new map replaces the image.
  grid.columns = 2;
  grid.rows = 4;
  ui->setMinimap(grid, "Casa");
  ui->update();
  CHECK(ui->elementText("hud", "minimap-name") == "Casa");
}

TEST_CASE("the HUD's disc goes with the player over a wide map") {
  Content content;
  auto ui = hudUi(content);
  ui->setMinimap(walkableGrid(80, 80), "Bosque");
  for (const float x : {3000.0F, 4000.0F}) {
    CAPTURE(x);
    ui->setMinimapMarkers(MinimapMarker{.x = x, .z = 4000.0F}, MinimapMarker{.x = x, .z = 4900.0F});
    ui->update();
    const auto [centreX, centreY, discRadius] = minimapDisc(*ui);
    const auto player = ui->elementCenter("hud", "minimap-player");
    const auto partner = ui->elementCenter("hud", "minimap-partner");
    REQUIRE(player.has_value());
    REQUIRE(partner.has_value());
    CHECK(player->x == doctest::Approx(centreX).epsilon(0.02));
    CHECK(player->y == doctest::Approx(centreY).epsilon(0.02));
    CHECK(partner->y - centreY == doctest::Approx(discRadius * 0.5F).epsilon(0.05));
  }
}

TEST_CASE("the minimap marks the ways out, who talks and who sells, each in its own layer") {
  Content content;
  auto ui = minimapHud(content, "original", "Bosque");
  const std::array<MinimapMark, 4> marks{
      MinimapMark{.x = 400.0F, .z = 100.0F, .kind = MinimapMarkKind::Door},
      MinimapMark{.x = 200.0F, .z = 4000.0F, .kind = MinimapMarkKind::Door, .pinned = true},
      MinimapMark{.x = 100.0F, .z = 100.0F, .kind = MinimapMarkKind::Talker},
      MinimapMark{.x = 4000.0F, .z = 100.0F, .kind = MinimapMarkKind::Shop}};
  ui->setMinimapMarks(marks);
  ui->setMinimapMarkers(MinimapMarker{.x = 200.0F, .z = 100.0F}, std::nullopt);
  ui->update();
  const auto [centreX, centreY, discRadius] = minimapDisc(*ui);
  const auto door = ui->elementCenter("hud", "minimap-door-1");
  const auto far = ui->elementCenter("hud", "minimap-door-2");
  const auto talker = ui->elementCenter("hud", "minimap-talker-1");
  REQUIRE(door.has_value());
  REQUIRE(far.has_value());
  REQUIRE(talker.has_value());
  CHECK(door->x - centreX == doctest::Approx(discRadius * 0.4F).epsilon(0.05));
  CHECK(centreX - talker->x == doctest::Approx(discRadius * 0.2F).epsilon(0.05));
  // A door that waits is on the rim; what does not wait is hidden out of view.
  CHECK(far->y - centreY == doctest::Approx(discRadius * MinimapMarkRim).epsilon(0.05));
  CHECK(ui->elementHasClass("hud", "minimap-door-2", "pinned"));
  CHECK(ui->styleProperty("hud", "minimap-shop-1", "display") == "none");

  ui->setMinimapMarks({});
  ui->setMinimapMarkers(MinimapMarker{.x = 200.0F, .z = 100.0F}, std::nullopt);
  ui->update();
  CHECK(ui->styleProperty("hud", "minimap-door-1", "display") == "none");
  CHECK(ui->styleProperty("hud", "minimap-talker-1", "display") == "none");
}

TEST_CASE("the minimap marks the enemies in view round the player, under the player's arrow") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Content content;
    auto ui = minimapHud(content, skin, "Bosque");
    // The disc shows 500 units round (200, 100): an enemy 250 east of there is half way to the rim,
    // one 250 north of it half way up, and one 2000 away is out of view.
    const MinimapMarker player{.x = 100.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F};
    const std::array<MinimapMarker, 3> enemies{
        MinimapMarker{.x = 450.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 200.0F, .z = -150.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 2100.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F}};
    ui->setMinimapMarkers(player, std::nullopt, enemies);
    ui->update();
    const auto [centreX, centreY, discRadius] = minimapDisc(*ui);
    const auto east = ui->elementCenter("hud", "minimap-enemy-1");
    const auto north = ui->elementCenter("hud", "minimap-enemy-2");
    REQUIRE(east.has_value());
    REQUIRE(north.has_value());
    CHECK(east->x - centreX == doctest::Approx(discRadius * 0.5F).epsilon(0.05));
    CHECK(east->y == doctest::Approx(centreY).epsilon(0.02));
    CHECK(north->x == doctest::Approx(centreX).epsilon(0.02));
    CHECK(centreY - north->y == doctest::Approx(discRadius * 0.5F).epsilon(0.05));
    CHECK(ui->styleProperty("hud", "minimap-enemy-1", "display") == "block");
    // Out of view it is hidden, not pinned to the rim as the partner is.
    CHECK(ui->styleProperty("hud", "minimap-enemy-3", "display") == "none");
    CHECK(ui->elementHasClass("hud", "minimap-enemy-1", "enemy"));
    // A dot, smaller than the player's arrow.
    const auto dot = ui->elementRect("hud", "minimap-enemy-1");
    const auto arrow = ui->elementRect("hud", "minimap-player");
    REQUIRE(dot.has_value());
    REQUIRE(arrow.has_value());
    CHECK(dot->right - dot->left > 0.0F);
    CHECK(dot->right - dot->left < arrow->right - arrow->left);

    // The enemies move with the frames: the east one walks closer, the far one comes into view.
    const std::array<MinimapMarker, 3> moved{
        MinimapMarker{.x = 325.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 200.0F, .z = -150.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 200.0F, .z = 350.0F, .facingX = 0.0F, .facingZ = -1.0F}};
    ui->setMinimapMarkers(player, std::nullopt, moved);
    ui->update();
    const auto closer = ui->elementCenter("hud", "minimap-enemy-1");
    const auto south = ui->elementCenter("hud", "minimap-enemy-3");
    REQUIRE(closer.has_value());
    REQUIRE(south.has_value());
    CHECK(closer->x - centreX == doctest::Approx(discRadius * 0.25F).epsilon(0.05));
    CHECK(ui->styleProperty("hud", "minimap-enemy-3", "display") == "block");
    CHECK(south->y - centreY == doctest::Approx(discRadius * 0.5F).epsilon(0.05));

    // One beaten or gone, then none (the option off): the dots left over hide.
    ui->setMinimapMarkers(player, std::nullopt, std::span{moved}.first(1));
    ui->update();
    CHECK(ui->styleProperty("hud", "minimap-enemy-1", "display") == "block");
    CHECK(ui->styleProperty("hud", "minimap-enemy-2", "display") == "none");
    CHECK(ui->styleProperty("hud", "minimap-enemy-3", "display") == "none");
    ui->setMinimapMarkers(player, std::nullopt);
    ui->update();
    CHECK(ui->styleProperty("hud", "minimap-enemy-1", "display") == "none");
  }
}

TEST_CASE("the minimap marks the items on the ground in view, under the enemies' dots") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Content content;
    auto ui = minimapHud(content, skin, "Playa");
    // The disc shows 500 units round (200, 100): an item 250 west of there is half way to the rim,
    // one far away is out of view; an enemy stands on the first item.
    const MinimapMarker player{.x = 200.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F};
    const std::array<MinimapMarker, 2> items{
        MinimapMarker{.x = -50.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 3000.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F}};
    const std::array<MinimapMarker, 1> enemies{items[0]};
    ui->setMinimapMarkers(player, std::nullopt, enemies, items);
    ui->update();
    const auto [centreX, centreY, discRadius] = minimapDisc(*ui);
    const auto west = ui->elementCenter("hud", "minimap-item-1");
    REQUIRE(west.has_value());
    CHECK(centreX - west->x == doctest::Approx(discRadius * 0.5F).epsilon(0.05));
    CHECK(west->y == doctest::Approx(centreY).epsilon(0.02));
    CHECK(ui->elementHasClass("hud", "minimap-item-1", "item"));
    CHECK_FALSE(ui->elementHasClass("hud", "minimap-item-1", "enemy"));
    CHECK(ui->styleProperty("hud", "minimap-item-1", "display") == "block");
    CHECK(ui->styleProperty("hud", "minimap-item-2", "display") == "none");
    // The enemy's dot is its own element, in its own layer, at the same place.
    const auto enemy = ui->elementCenter("hud", "minimap-enemy-1");
    REQUIRE(enemy.has_value());
    CHECK(enemy->x == doctest::Approx(west->x).epsilon(0.02));
    const auto mark = ui->elementRect("hud", "minimap-item-1");
    const auto arrow = ui->elementRect("hud", "minimap-player");
    REQUIRE(mark.has_value());
    REQUIRE(arrow.has_value());
    CHECK(mark->right - mark->left > 0.0F);
    CHECK(mark->right - mark->left < arrow->right - arrow->left);

    // Picked up (or the option off): the marks hide, and the enemies stay.
    ui->setMinimapMarkers(player, std::nullopt, enemies);
    ui->update();
    CHECK(ui->styleProperty("hud", "minimap-item-1", "display") == "none");
    CHECK(ui->styleProperty("hud", "minimap-enemy-1", "display") == "block");
  }
}

} // namespace dwe::ui::uitest
