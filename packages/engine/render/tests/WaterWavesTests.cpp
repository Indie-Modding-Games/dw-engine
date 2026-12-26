#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <MapWater.hpp>
#include <MapWaterShore.hpp>
#include <WaveArrivals.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredWater.hpp>
#include <map/WaterNoise.hpp>
#include <map/WaterWaves.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using dwe::assets::Image;
using dwe::assets::MapWater;
using dwe::assets::MapWaterKind;
using namespace dwe::render;

namespace {

// A straight shore across a picture: water below row 64, a pixel is a sixteenth of a unit.
Image straightShore() {
  Image picture{.width = 128, .height = 128, .pixels = {}};
  for (int row = 0; row < 128; ++row) {
    const float out = static_cast<float>(row - 64) / 16.0F;
    const auto red = std::lround((out + 6.0F) / 14.0F * 255.0F);
    const auto green = std::lround(std::abs(out) / (out > 0.0F ? 3.0F : 6.0F) * 255.0F);
    for (int column = 0; column < 128; ++column) {
      picture.pixels.insert(picture.pixels.end(),
                            {static_cast<std::byte>(red),
                             static_cast<std::byte>(std::min(green, 255L)),
                             static_cast<std::byte>(column * 2), std::byte{255}});
    }
  }
  return picture;
}

float unitsUp(const MapWaterShore& shore, std::uint32_t column, std::uint32_t row) {
  const std::size_t at = ((std::size_t{row} * shore.width) + column) * 4;
  const int whole = (std::to_integer<int>(shore.distances[at]) * 256) +
                    std::to_integer<int>(shore.distances[at + 1]);
  return (static_cast<float>(whole) / 65535.0F * 14.0F) - 8.0F;
}

} // namespace

TEST_CASE("waves are the same whenever they are asked for") {
  const MapWater sea{.kind = MapWaterKind::Sea, .seed = 17};
  const auto now = frontsAt(sea, 100.0);
  const auto later = frontsAt(sea, 101.0);
  REQUIRE(now.size() > 3);
  int same = 0;
  for (const WaterFront& front : now) {
    same += static_cast<int>(std::ranges::contains(later, front.due, &WaterFront::due));
  }
  CHECK(same >= static_cast<int>(now.size()) - 1);
  CHECK(std::ranges::is_sorted(now, {}, &WaterFront::due));
  CHECK(frontsAt({.kind = MapWaterKind::River}, 100.0).empty());
}

TEST_CASE("a front comes in from the water, meets the shore line on time and stops at its reach") {
  for (const MapWaterKind kind : {MapWaterKind::Sea, MapWaterKind::Lake}) {
    const WaterFront front = frontOf({.kind = kind, .seed = 3}, 7);
    CHECK(frontPlace(kind, front, 0.0F) == doctest::Approx(0.0F));
    CHECK(frontPlace(kind, front, 30.0F) == doctest::Approx(front.reach));
    float before = frontPlace(kind, front, -6.0F);
    CHECK(before < -2.0F);
    for (float seconds = -5.9F; seconds < 4.0F; seconds += 0.1F) {
      const float place = frontPlace(kind, front, seconds);
      CHECK(place >= before);
      before = place;
    }
  }
}

TEST_CASE("a square gets the waves that are there") {
  const WaterFront front{.due = 0.0, .reach = 2.0F, .seed = 4.0F, .height = 1.0F};
  const float place = frontPlace(MapWaterKind::Sea, front, -3.0F);
  CHECK(frontDistance(MapWaterKind::Sea, front, -3.0F, place - 0.5F, place + 0.5F) == 0.0F);
  // Its line is uneven: before its time it is on the land somewhere along the shore.
  CHECK(frontDistance(MapWaterKind::Sea, front, -1.5F, 1.5F, 3.0F) < 1.0F);
  CHECK(frontDistance(MapWaterKind::Sea, front, -7.0F, 1.0F, 3.0F) > 1.0F);
  CHECK(frontDistance(MapWaterKind::Sea, front, 25.0F, 0.0F, 1.0F) > 1.0F);
}

TEST_CASE("the mark of a wave stays in every square it reached until it is dry") {
  for (const MapWaterKind kind : {MapWaterKind::Sea, MapWaterKind::Lake}) {
    const float dry = kind == MapWaterKind::Sea ? 19.0F : 11.0F;
    for (std::int64_t number = 0; number < 40; ++number) {
      const WaterFront front = frontOf({.kind = kind, .seed = 3}, number);
      // The shader's edge goes this far where its noises are at their highest.
      const float edge = front.reach * 1.8F;
      CHECK(frontDistance(kind, front, 4.0F, edge - 0.1F, edge + 1.0F) < 1.0F);
      CHECK(frontDistance(kind, front, dry, edge - 0.1F, edge + 1.0F) < 1.0F);
    }
  }
}

TEST_CASE("no square ever has more waves than it can be given") {
  for (const MapWaterKind kind : {MapWaterKind::Sea, MapWaterKind::Lake}) {
    const MapWater water{.kind = kind, .seed = 3};
    std::ptrdiff_t most = 0;
    for (double seconds = 0.0; seconds < 900.0; seconds += 0.4) {
      const std::vector<WaterFront> fronts = frontsAt(water, seconds);
      for (const float low : {-4.0F, -1.0F, 0.0F, 2.0F}) {
        most = std::max(most, std::ranges::count_if(fronts, [&](const auto& front) {
                          const auto since = static_cast<float>(seconds - front.due);
                          return frontDistance(kind, front, since, low, low + 1.5F) < 1.0F;
                        }));
      }
    }
    CHECK(most > 4);
    CHECK(most <= std::ptrdiff_t{WaterVertex::Fronts});
  }
}

TEST_CASE("a wave goes to the shader in one whole number") {
  const float packed = packedFront({.reach = 2.0F, .seed = 20.0F, .height = 1.0F});
  const auto whole = static_cast<std::uint32_t>(packed);
  CHECK(static_cast<float>(whole >> 16U) * 4.0F / 255.0F == doctest::Approx(2.0F).epsilon(0.01));
  CHECK(static_cast<float>((whole >> 6U) & 1023U) * 40.0F / 1023.0F ==
        doctest::Approx(20.0F).epsilon(0.01));
  CHECK((whole & 63U) == 63U);
}

TEST_CASE("the shore's eight bits are read back without steps") {
  const MapWaterShore shore =
      MapWaterShore::from({.kind = MapWaterKind::Lake}, straightShore(), {128.0F, 128.0F});
  float before = unitsUp(shore, 60, 20);
  for (std::uint32_t row = 21; row < 108; ++row) {
    const float up = unitsUp(shore, 60, row);
    CHECK(up < before);
    CHECK(up ==
          doctest::Approx(static_cast<float>(64 - static_cast<int>(row)) / 16.0F).epsilon(0.02));
    before = up;
  }
  // Up the picture is up the land.
  CHECK(shore.landAt({64.0F, 64.0F}).y < 0.0F);
  CHECK(std::abs(shore.landAt({64.0F, 64.0F}).x) < 0.01F);
}

TEST_CASE("the water's own textures take the shore picture's place") {
  dwe::assets::MapLayerImages images{.layers = {}, .mapSize = {128.0F, 128.0F}, .scale = 1};
  images.layers.water = MapWater{.shore = "shore", .kind = MapWaterKind::Lake};
  images.pictures.emplace_back("day", straightShore());
  images.pictures.emplace_back("shore", straightShore());
  const MapWaterShore shore = MapWaterShore::takenFrom(images);
  MapWaterShore::addNoise(images);
  CHECK(shore.squares.size() == 12);
  CHECK(images.find("shore") == nullptr);
  CHECK(images.find("day") != nullptr);
  for (const std::string_view name : {MapWaterShore::Distances, MapWaterShore::Places,
                                      MapWaterShore::Noise, MapWaterShore::Lace}) {
    const Image* picture = images.find(name);
    REQUIRE(picture != nullptr);
    CHECK(picture->pixels.size() == std::size_t{picture->width} * picture->height * 4);
  }
}

TEST_CASE("only water that is seen and land it reaches are drawn") {
  const MapWater lake{.kind = MapWaterKind::Lake};
  Image picture = straightShore();
  // The lake's own reach is a unit, 16 pixels: the first row of squares is dry.
  CHECK(MapWaterShore::from(lake, picture, {128.0F, 128.0F}).squares.size() == 12);
  for (std::size_t alpha = 3; alpha < picture.pixels.size(); alpha += 4) {
    picture.pixels[alpha] = std::byte{0};
  }
  CHECK(MapWaterShore::from(lake, picture, {128.0F, 128.0F}).squares.empty());
}

TEST_CASE("a rock in the wash leaves no ring round it") {
  const MapWater sea{.kind = MapWaterKind::Sea};
  Image picture = straightShore();
  const MapWaterShore plain = MapWaterShore::from(sea, picture, {128.0F, 128.0F});
  for (std::uint32_t texel = 0; texel < 80; ++texel) {
    const std::size_t at = ((((40 + (texel / 10)) * std::size_t{128}) + 60 + (texel % 10)) * 4);
    std::ranges::fill_n(picture.pixels.begin() + static_cast<std::ptrdiff_t>(at), 4, std::byte{0});
  }
  const MapWaterShore rocky = MapWaterShore::from(sea, picture, {128.0F, 128.0F});
  for (std::uint32_t column = 40; column < 90; ++column) {
    for (const std::uint32_t row : {39U, 48U}) {
      CHECK(unitsUp(rocky, column, row) ==
            doctest::Approx(unitsUp(plain, column, row)).epsilon(0.05));
      CHECK(std::to_integer<int>(rocky.places[((row * 128) + column) * 4]) ==
            doctest::Approx(std::to_integer<int>(plain.places[((row * 128) + column) * 4]))
                .epsilon(0.05));
    }
  }
}

TEST_CASE("the way up the land goes on behind a wall") {
  const MapWater sea{.kind = MapWaterKind::Sea};
  Image picture = straightShore();
  const float plain =
      glm::length(MapWaterShore::from(sea, picture, {128.0F, 128.0F}).landAt({64.0F, 64.0F}));
  CHECK(plain > 0.97F);
  for (std::size_t at = 0; at < picture.pixels.size(); at += 4) {
    if ((at / 4) % 128 >= 70) {
      std::ranges::fill_n(picture.pixels.begin() + static_cast<std::ptrdiff_t>(at), 4,
                          std::byte{0});
    }
  }
  const MapWaterShore walled = MapWaterShore::from(sea, picture, {128.0F, 128.0F});
  for (const float x : {64.0F, 96.0F}) {
    CHECK(walled.landAt({x, 64.0F}).y < -0.95F);
    CHECK(std::abs(walled.landAt({x, 64.0F}).x) < 0.2F);
  }
}

TEST_CASE("the water's textures go on over their edges") {
  const auto noise = waterNoise();
  const auto lace = waterLace();
  REQUIRE(noise.size() == std::size_t{WaterNoiseSize} * WaterNoiseSize * 4);
  REQUIRE(lace.size() == noise.size());
  const auto value = [&](std::uint32_t x, std::uint32_t y) {
    return std::to_integer<int>(noise[((std::size_t{y} * WaterNoiseSize) + x) * 4]);
  };
  for (std::uint32_t row = 0; row < WaterNoiseSize; row += 16) {
    CHECK(std::abs(value(0, row) - value(WaterNoiseSize - 1, row)) < 12);
    CHECK(std::abs(value(row, 0) - value(row, WaterNoiseSize - 1)) < 12);
  }
}

TEST_CASE("each wave arrives once, by the shore nearest to the player") {
  MapWater sea;
  sea.kind = MapWaterKind::Sea;
  sea.seed = 17;
  WaveArrivals waves;
  waves.load(sea, {{10.0F, 10.0F}, {300.0F, 20.0F}});
  CHECK(waves.shown());
  std::size_t met = 0;
  for (int frame = 0; frame < 60 * 60; ++frame) {
    const double now = 50.0 + (frame / 60.0);
    waves.update(now, now + (1.0 / 60.0), {280.0F, 200.0F});
    met += waves.arrivals().size();
    for (const WaveArrival& wave : waves.arrivals()) {
      CHECK(wave.at == glm::vec2{300.0F, 20.0F});
      CHECK(wave.strength > 0.3F);
      CHECK(wave.strength <= 1.0F);
    }
  }
  CHECK(met >= 9);
  waves.update(110.0, 110.0, {0.0F, 0.0F});
  CHECK(waves.arrivals().empty());
}

TEST_CASE("the waves told ahead are those that arrive") {
  MapWater sea;
  sea.kind = MapWaterKind::Sea;
  sea.seed = 17;
  WaveArrivals waves;
  waves.load(sea, {{10.0F, 10.0F}});
  std::vector<float> told;
  std::vector<float> met;
  for (int frame = 0; frame < 60 * 60; ++frame) {
    const double now = 50.0 + (frame / 60.0);
    waves.update(now, now + (1.0 / 60.0), {0.0F, 0.0F});
    CHECK(waves.seconds() == now + (1.0 / 60.0));
    for (const WaveArrival& wave : waves.between(now + 3.0, now + 3.0 + (1.0 / 60.0))) {
      told.push_back(wave.strength);
    }
    for (const WaveArrival& wave : waves.arrivals()) {
      if (now > 53.0) {
        met.push_back(wave.strength);
      }
    }
  }
  REQUIRE(met.size() >= 9);
  REQUIRE(told.size() >= met.size());
  CHECK(std::equal(met.begin(), met.end(), told.begin()));
}

TEST_CASE("a river has no waves to hear") {
  MapWater river;
  river.kind = MapWaterKind::River;
  WaveArrivals waves;
  waves.load(river, {{1.0F, 1.0F}});
  CHECK_FALSE(waves.shown());
}
