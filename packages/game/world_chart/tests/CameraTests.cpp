#include <WorldChartCamera.hpp>
#include <WorldChartTiles.hpp>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;
using doctest::Approx;

namespace {

constexpr float Tick = 0.016F;
const Box Isle{.min = {0, 0}, .max = {160, 100}};
const Box Sea{.min = {-22, -184}, .max = {498, 152}};

Camera cameraOver(const Box& world, Screen screen = {}) {
  return Camera{Frame{world, Isle, screen}};
}

void settle(Camera& camera) {
  for (int frame = 0; frame < 600 && camera.moving(); ++frame) {
    camera.update(Tick);
  }
}

} // namespace

TEST_CASE("the map opens with the island filling the screen, and a wider world adds a level") {
  Camera island = cameraOver(Isle);
  CHECK(island.view().level() == Level::Island);
  CHECK(island.view().frame.levelAt(island.view().frame.leastScale()) == Level::Island);
  Camera world = cameraOver(Sea);
  CHECK(world.view().scale == island.view().scale);
  CHECK(world.view().frame.levelAt(world.view().frame.leastScale()) == Level::World);
  CHECK(world.view().frame.levelAt(world.view().frame.homeScale() * 2.5F) == Level::Zone);
}

TEST_CASE("zooming keeps the point under the cursor still and stops at the limits") {
  Camera camera = cameraOver(Isle);
  camera.flyTo({80, 50}, camera.view().frame.homeScale() * 2.0F, 0.0F);
  const glm::vec2 cursor{1200, 500};
  const glm::vec2 under = camera.view().toChart(cursor);
  camera.zoomAt(2.0F, cursor);
  for (int frame = 0; frame < 5; ++frame) {
    camera.update(Tick);
    CHECK(camera.view().toChart(cursor).x == Approx(under.x).epsilon(0.001));
    CHECK(camera.view().toChart(cursor).y == Approx(under.y).epsilon(0.001));
  }
  camera.zoomAt(1000.0F, cursor);
  settle(camera);
  CHECK(camera.view().scale == Approx(camera.view().frame.mostScale()).epsilon(0.01));
}

TEST_CASE("a drag follows the pointer, goes on when thrown and comes back from the edge") {
  Camera camera = cameraOver(Isle);
  camera.flyTo({80, 50}, camera.view().frame.homeScale() * 3.0F, 0.0F);
  const glm::vec2 grabbed = camera.view().toChart({900, 500});
  camera.grab();
  camera.drag({-60, 0}, Tick);
  CHECK(camera.view().toChart({840, 500}).x == Approx(grabbed.x));
  camera.release(true);
  const float before = camera.view().centre.x;
  settle(camera);
  CHECK(camera.view().centre.x > before + 1.0F);
  camera.grab();
  for (int move = 0; move < 80; ++move) {
    camera.drag({200, 0}, Tick);
  }
  camera.release(false);
  settle(camera);
  for (int frame = 0; frame < 120; ++frame) {
    camera.update(Tick);
  }
  CHECK(camera.view().visible().min.x == Approx(-4.0F).epsilon(0.05));
}

TEST_CASE("two fingers move and zoom the map together") {
  Camera camera = cameraOver(Isle);
  const glm::vec2 under = camera.view().toChart({600, 400});
  camera.pinch({600, 400}, {700, 450}, 1.5F);
  CHECK(camera.view().toChart({700, 450}).x == Approx(under.x));
  CHECK(camera.view().toChart({700, 450}).y == Approx(under.y));
}

TEST_CASE("the view moves while the stick pushes it, and is still one frame after") {
  Camera camera = cameraOver(Isle);
  camera.pan({12, 0});
  camera.update(1.0F / 60.0F);
  CHECK(camera.moving());
  camera.update(1.0F / 60.0F);
  CHECK_FALSE(camera.moving());
}

TEST_CASE("a flight ends on its box, to the left of the open card") {
  Camera camera = cameraOver(Isle);
  const Box box{.min = {40, 40}, .max = {60, 50}};
  camera.fit(box, camera.view().frame.homeScale() * 2.3F, camera.view().frame.mostScale(), true);
  CHECK(camera.moving());
  settle(camera);
  CHECK(camera.view().level() == Level::Zone);
  const glm::vec2 middle = camera.view().toScreen(box.centre());
  CHECK(middle.x == Approx(960 - 250));
  CHECK(middle.y == Approx(540));
}

TEST_CASE("a resized window keeps the zoom relative to the island") {
  Camera camera = cameraOver(Isle);
  camera.flyTo({80, 50}, camera.view().frame.homeScale() * 2.5F, 0.0F);
  camera.resize({.size = {1280, 720}, .unit = 0.67F, .compact = false});
  CHECK(camera.view().scale / camera.view().frame.homeScale() == Approx(2.5F));
}

TEST_CASE("an upright phone opens close, and its island still shows whole from further") {
  const Camera camera = cameraOver(Isle, {.size = {1080, 2340}, .compact = true});
  const View& view = camera.view();
  CHECK(Isle.size().y * view.scale > view.frame.screen().size.y * 0.7F);
  CHECK(Isle.size().x * view.frame.leastScale() <= view.frame.screen().size.x);
  CHECK(view.frame.levelAt(view.frame.leastScale()) == Level::Island);
}

TEST_CASE("only the tiles on screen load, from the picture's detail scale on") {
  const WorldChart chart = chartOf(SmallChart);
  const Picture& picture = chart.pictures.front();
  const Screen screen{.size = {960, 540}, .unit = 0.5F};
  Camera camera{Frame{chart.bounds(), chart.lands.front().box, screen}};
  camera.flyTo({50, 25}, 19.0F, 0.0F);
  CHECK(tilesOnScreen(picture, camera.view()).empty());
  camera.flyTo({12, 12}, 90.0F, 0.0F);
  const auto tiles = tilesOnScreen(picture, camera.view());
  REQUIRE(tiles.size() == 1);
  CHECK(tiles.front().image == "map/isle_0_0");
  CHECK(tilesOnScreen(picture, camera.view(), 1.0F).size() == 4);
}
