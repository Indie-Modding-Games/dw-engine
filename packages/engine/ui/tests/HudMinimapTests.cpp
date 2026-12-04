#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_contract.hpp>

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

#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {

TEST_CASE("the HUD shows the minimap unless it is off or the game does not allow it now") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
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

TEST_CASE("the HUD shows the minimap of the current map round the player, north-up") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");

  MinimapGrid grid{
      .columns = 4, .rows = 2, .cells = {}, .cellSize = 100.0F, .originX = 0.0F, .originZ = 0.0F};
  grid.cells.assign(8, MinimapCell::Walkable);
  ui->setMinimap(grid, "Ciudad <Archivo>");
  ui->setMinimapMarkers(MinimapMarker{.x = 200.0F, .z = 100.0F, .facingX = 1.0F, .facingZ = 0.0F},
                        std::nullopt);
  ui->update();
  CHECK(ui->elementText("hud", "minimap-name") == "Ciudad &lt;Archivo&gt;");
  const auto frame = ui->elementCenter("hud", "minimap-frame");
  const auto player = ui->elementCenter("hud", "minimap-player");
  REQUIRE(frame.has_value());
  const Ui::Point frameAt = frame.value_or(Ui::Point{});
  REQUIRE(player.has_value());
  const Ui::Point playerAt = player.value_or(Ui::Point{});
  CHECK(playerAt.x == doctest::Approx(frameAt.x).epsilon(0.02));
  CHECK(playerAt.y == doctest::Approx(frameAt.y).epsilon(0.02));

  // The disc follows the player: its marker stays in the middle wherever it walks, and the partner
  // shows where it stands from the player, east to the right and south down. The view's radius is
  // the smallest (MinimapMinViewRadius: 800), so 200 units are a quarter of the disc's radius.
  const auto radius = ui->elementRect("hud", "minimap-frame");
  REQUIRE(radius.has_value());
  const float discRadius = (radius->right - radius->left) / 2.0F;
  ui->setMinimapMarkers(MinimapMarker{.x = 100.0F, .z = 150.0F, .facingX = 0.0F, .facingZ = 1.0F},
                        MinimapMarker{.x = 300.0F, .z = 50.0F, .facingX = 0.0F, .facingZ = -1.0F});
  ui->update();
  const auto movedPlayer = ui->elementCenter("hud", "minimap-player");
  const auto partner = ui->elementCenter("hud", "minimap-partner");
  REQUIRE(movedPlayer.has_value());
  REQUIRE(partner.has_value());
  const Ui::Point playerNow = movedPlayer.value_or(Ui::Point{});
  const Ui::Point partnerNow = partner.value_or(Ui::Point{});
  CHECK(playerNow.x == doctest::Approx(frameAt.x).epsilon(0.02));
  CHECK(playerNow.y == doctest::Approx(frameAt.y).epsilon(0.02));
  CHECK(partnerNow.x - frameAt.x == doctest::Approx(discRadius * 200.0F / 800.0F).epsilon(0.05));
  CHECK(frameAt.y - partnerNow.y == doctest::Approx(discRadius * 100.0F / 800.0F).epsilon(0.05));
  CHECK_FALSE(ui->elementHasClass("hud", "minimap-partner", "pinned"));

  // A partner out of view waits on the rim, in its direction.
  ui->setMinimapMarkers(MinimapMarker{.x = 100.0F, .z = 150.0F, .facingX = 0.0F, .facingZ = 1.0F},
                        MinimapMarker{.x = 3100.0F, .z = 150.0F, .facingX = 0.0F, .facingZ = 1.0F});
  ui->update();
  const auto pinned = ui->elementCenter("hud", "minimap-partner");
  REQUIRE(pinned.has_value());
  CHECK(ui->elementHasClass("hud", "minimap-partner", "pinned"));
  CHECK(pinned.value_or(Ui::Point{}).x - frameAt.x ==
        doctest::Approx(discRadius * 0.9F).epsilon(0.05));
  CHECK(pinned.value_or(Ui::Point{}).y == doctest::Approx(frameAt.y).epsilon(0.02));

  // A new map replaces the image.
  grid.columns = 2;
  grid.rows = 4;
  ui->setMinimap(grid, "Casa");
  ui->update();
  CHECK(ui->elementText("hud", "minimap-name") == "Casa");
}

TEST_CASE("the minimap marks the enemies in view round the player, under the player's arrow") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Content content;
    auto ui = createUi(content.mount());
    REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
    ui->setSetting("ui_skin", std::string{skin});
    ui->show("hud");
    MinimapGrid grid{
        .columns = 4, .rows = 2, .cells = {}, .cellSize = 100.0F, .originX = 0.0F, .originZ = 0.0F};
    grid.cells.assign(8, MinimapCell::Walkable);
    ui->setMinimap(grid, "Bosque");
    // The view's radius is the smallest (MinimapMinViewRadius: 800): an enemy 400 east of the
    // player is half way to the rim, one 400 north of it half way up, and one 2000 away is out of
    // view.
    const MinimapMarker player{.x = 100.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F};
    const std::array<MinimapMarker, 3> enemies{
        MinimapMarker{.x = 500.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 100.0F, .z = -300.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 2100.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F}};
    ui->setMinimapMarkers(player, std::nullopt, enemies);
    ui->update();
    const auto frame = ui->elementRect("hud", "minimap-frame");
    REQUIRE(frame.has_value());
    const float centreX = (frame->left + frame->right) / 2.0F;
    const float centreY = (frame->top + frame->bottom) / 2.0F;
    const float discRadius = (frame->right - frame->left) / 2.0F;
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
        MinimapMarker{.x = 300.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 100.0F, .z = -300.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 100.0F, .z = 500.0F, .facingX = 0.0F, .facingZ = -1.0F}};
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
    auto ui = createUi(content.mount());
    REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
    ui->setSetting("ui_skin", std::string{skin});
    ui->show("hud");
    MinimapGrid grid{
        .columns = 4, .rows = 2, .cells = {}, .cellSize = 100.0F, .originX = 0.0F, .originZ = 0.0F};
    grid.cells.assign(8, MinimapCell::Walkable);
    ui->setMinimap(grid, "Playa");
    // The smallest view (800): an item 400 west of the player is half way to the rim, one 2000
    // away is out of view; an enemy stands on the first item.
    const MinimapMarker player{.x = 1000.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F};
    const std::array<MinimapMarker, 2> items{
        MinimapMarker{.x = 600.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F},
        MinimapMarker{.x = 3000.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F}};
    const std::array<MinimapMarker, 1> enemies{items[0]};
    ui->setMinimapMarkers(player, std::nullopt, enemies, items);
    ui->update();
    const auto frame = ui->elementRect("hud", "minimap-frame");
    REQUIRE(frame.has_value());
    const float centreX = (frame->left + frame->right) / 2.0F;
    const float centreY = (frame->top + frame->bottom) / 2.0F;
    const float discRadius = (frame->right - frame->left) / 2.0F;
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
