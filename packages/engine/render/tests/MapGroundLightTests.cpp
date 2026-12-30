#include <MapGroundLight.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredPush.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

using namespace dwe;

namespace {

constexpr glm::vec2 Map{160.0F, 80.0F};

assets::Image picture(std::uint8_t left, std::uint8_t right) {
  assets::Image image{.width = 160, .height = 80, .pixels = {}};
  for (std::uint32_t pixel = 0; pixel < image.width * image.height; ++pixel) {
    const std::uint8_t value = pixel % image.width < image.width / 2 ? left : right;
    for (const std::uint8_t channel : {value, value, value, std::uint8_t{255}}) {
      image.pixels.push_back(static_cast<std::byte>(channel));
    }
  }
  return image;
}

assets::Image wood(std::uint8_t level) {
  assets::Image image = picture(level, level);
  for (std::size_t pixel = 0; pixel < image.pixels.size(); pixel += 4) {
    image.pixels[pixel + 1] = static_cast<std::byte>(level * 3 / 4);
    image.pixels[pixel + 2] = static_cast<std::byte>(level / 2);
  }
  return image;
}

// A lamp of the evening on the right, over the pictures of the day and the night.
render::MapGroundLight withLamp(assets::Image day, assets::Image night) {
  assets::MapLayerImages layers{.layers = {}, .mapSize = Map};
  layers.pictures = {
      {"day", std::move(day)}, {"night", std::move(night)}, {"lamp", picture(0, 180)}};
  layers.layers.hours[assets::DayHour] = {.picture = "day"};
  layers.layers.hours[assets::NightHour] = {.picture = "night"};
  layers.layers.lights = {{.id = "lamp", .picture = "lamp"}};
  return render::MapGroundLight::of({}, layers, Map);
}

render::LayeredPush hours(float day, float night) {
  render::LayeredPush shown;
  shown.weight = {day, 0.0F, night};
  return shown;
}

} // namespace

TEST_CASE("the ground of a renewed map is as lit as its picture of the hour") {
  const render::MapGroundLight light = withLamp(picture(200, 200), picture(60, 60));
  REQUIRE_FALSE(light.empty());
  CHECK(light.at({20.0F, 40.0F}, hours(1.0F, 0.0F)).x == doctest::Approx(1.0F));
  const float night = light.at({20.0F, 40.0F}, hours(0.0F, 1.0F)).x;
  CHECK(night > 0.05F);
  CHECK(night < 0.15F);

  SUBCASE("and a lamp lights what is near it") {
    render::LayeredPush shown = hours(0.0F, 1.0F);
    shown.lampEvening[0] = 1.0F;
    shown.evening = 1.0F;
    CHECK(light.at({20.0F, 40.0F}, shown).x == doctest::Approx(night));
    CHECK(light.at({140.0F, 40.0F}, shown).x > 5.0F * night);
  }

  SUBCASE("but a fire that flickers by day does not") {
    render::LayeredPush shown = hours(1.0F, 0.0F);
    shown.lampChange[0] = 0.3F;
    CHECK(light.at({140.0F, 40.0F}, shown).x == doctest::Approx(1.0F));
  }
}

TEST_CASE("a character that walks past a lamp is lit little by little") {
  const render::MapGroundLight light = withLamp(picture(200, 200), picture(60, 60));
  render::LayeredPush shown = hours(0.0F, 1.0F);
  shown.lampChange[0] = 1.0F;
  float before = render::modelLight(light.at({0.0F, 40.0F}, shown)).x;
  float furthest = 0.0F;
  for (float x = 1.0F; x < Map.x; x += 1.0F) {
    const float now = render::modelLight(light.at({x, 40.0F}, shown)).x;
    furthest = std::max(furthest, std::abs(now - before));
    before = now;
  }
  CHECK(furthest < 0.04F);
}

TEST_CASE("a light wood keeps its hue when the lamp over it goes out") {
  const auto light = withLamp(picture(255, 255), wood(200));
  render::LayeredPush shown = hours(0.0F, 1.0F);
  const glm::vec3 lit = light.at({140.0F, 40.0F}, shown);

  shown.lampChange[0] = -0.05F;
  const glm::vec3 lower = light.at({140.0F, 40.0F}, shown);
  const float taken = lit.x - lower.x;
  CHECK(taken == doctest::Approx(0.0225F).epsilon(0.1));
  CHECK(lit.y - lower.y == doctest::Approx(taken).epsilon(0.1));

  shown.lampChange[0] = -0.4F;
  const glm::vec3 out = light.at({140.0F, 40.0F}, shown);
  CHECK(out.x < 0.75F * lit.x);
  CHECK(out.y > 0.37F * out.x);
  CHECK(out.z > 0.03F);
}

TEST_CASE("the shade of the day is no lighter than the rest at night") {
  assets::MapLayerImages layers{.layers = {}, .mapSize = Map};
  layers.pictures = {{"day", picture(200, 150)}, {"night", picture(60, 60)}};
  layers.layers.hours[assets::DayHour] = {.picture = "day"};
  layers.layers.hours[assets::NightHour] = {.picture = "night"};
  const auto light = render::MapGroundLight::of({}, layers, Map);
  CHECK(light.at({140.0F, 40.0F}, hours(1.0F, 0.0F)).x == doctest::Approx(1.0F));
  CHECK(light.at({140.0F, 40.0F}, hours(0.0F, 1.0F)).x ==
        doctest::Approx(light.at({20.0F, 40.0F}, hours(0.0F, 1.0F)).x).epsilon(0.05));
}

TEST_CASE("whoever stands behind a dark rock has the light of the ground beside it") {
  assets::MapLayerImages layers{.layers = {}, .mapSize = Map};
  layers.pictures = {{"day", picture(200, 20)}, {"night", picture(60, 5)}};
  layers.layers.hours[assets::DayHour] = {.picture = "day"};
  layers.layers.hours[assets::NightHour] = {.picture = "night"};
  const auto night = [&layers](float x) {
    return render::MapGroundLight::of({}, layers, Map).at({x, 40.0F}, hours(0.0F, 1.0F)).x;
  };
  const float open = night(20.0F);
  CHECK(night(140.0F) > 2.0F * open);

  assets::Image rock = picture(0, 0);
  for (std::size_t pixel = 0; pixel < rock.pixels.size() / 4; ++pixel) {
    const bool hides = pixel % rock.width >= rock.width / 2;
    rock.pixels[(pixel * 4) + 3] = static_cast<std::byte>(hides ? 255 : 0);
  }
  layers.pictures.emplace_back("cover", std::move(rock));
  layers.layers.cover = assets::MapCover{.picture = "cover"};
  CHECK(night(140.0F) == doctest::Approx(open).epsilon(0.05));
}

TEST_CASE("a character is never lost in the dark, nor much brighter than by day") {
  CHECK(render::modelLight(glm::vec3{1.0F}).x == doctest::Approx(1.0F));
  CHECK(render::modelLight(glm::vec3{0.0F}).x > 0.4F);
  const glm::vec3 moonlight = render::modelLight({0.1F, 0.15F, 0.3F});
  CHECK(moonlight.b > moonlight.r);
  // Enough to settle in the dark, never so much that a colour is lost.
  CHECK(render::modelPaleness(moonlight) > 0.2F);
  CHECK(render::modelPaleness(glm::vec3{0.0F}) < 0.3F);
  CHECK(render::modelPaleness(glm::vec3{1.0F}) == 0.0F);
  CHECK(render::modelPaleness(render::modelLight({3.0F, 2.0F, 1.0F})) == doctest::Approx(0.0F));
  const glm::vec3 fighter = render::modelLight({0.1F, 0.15F, 0.3F}, 1.0F);
  CHECK(fighter.g > 1.1F * moonlight.g);
  CHECK(fighter.g < 0.7F);
  CHECK(render::modelLight(glm::vec3{1.0F}, 1.0F).x == doctest::Approx(1.0F));
  const glm::vec3 lamplight = render::modelLight({3.0F, 2.0F, 1.0F});
  CHECK(lamplight.r > 1.0F);
  CHECK(lamplight.r < 1.1F);
  CHECK(lamplight.b < lamplight.r);
}

TEST_CASE("the night turns a character darker and bluer, and the day and a lamp leave them") {
  constexpr glm::vec3 Brightness{0.2126F, 0.7152F, 0.0722F};
  const glm::vec3 dark = render::modelLight(glm::vec3{0.1F});
  const glm::vec3 night = render::nightLight(dark, 1.0F) / dark;
  CHECK(night.r == doctest::Approx(0.50F));
  CHECK(night.g == doctest::Approx(0.62F));
  CHECK(night.b == doctest::Approx(0.86F));
  CHECK((render::nightLight(dark, 0.5F) / dark).r == doctest::Approx(0.75F));
  CHECK(render::nightLight(dark, 0.0F) == dark);
  const glm::vec3 lamplight = render::modelLight({3.0F, 2.0F, 1.0F});
  CHECK(render::nightLight(lamplight, 1.0F) == lamplight);
  // A ground that is blue already makes them no bluer.
  const glm::vec3 moonlit = render::nightLight(render::modelLight({0.1F, 0.15F, 0.3F}), 1.0F);
  CHECK(moonlit.b / moonlit.r == doctest::Approx(0.86F / 0.50F));
  // Who fights turns as blue, but no darker.
  const glm::vec3 fighter = render::nightLight(dark, 1.0F, 1.0F);
  CHECK(fighter.b / fighter.r == doctest::Approx(0.86F / 0.50F));
  CHECK(glm::dot(fighter, Brightness) == doctest::Approx(glm::dot(dark, Brightness)));
}

TEST_CASE("the moon lights the edge up and to the right, or a lamp the one towards it") {
  const glm::vec2 moon = render::rimSide(glm::vec2{0.0F});
  CHECK(moon.x > 0.5F);
  CHECK(moon.y > 0.5F);
  CHECK(glm::length(moon) == doctest::Approx(1.0F));

  const render::MapGroundLight light = withLamp(picture(200, 200), picture(60, 60));
  render::LayeredPush shown = hours(0.0F, 1.0F);
  CHECK(glm::length(light.lampSide({20.0F, 40.0F}, shown)) == doctest::Approx(0.0F));
  shown.lampChange[0] = 1.0F;
  float brightest = 0.0F;
  for (float x = 0.0F; x < Map.x; x += 4.0F) {
    brightest = std::max(brightest, light.lampSide({x, 40.0F}, shown).x);
  }
  CHECK(brightest > 0.5F);
  const glm::vec2 left = render::rimSide({-1.0F, 0.0F});
  CHECK(left.x < -0.8F);
  CHECK(glm::length(left) <= 1.0F);
}

TEST_CASE("a finished picture without layers lights them by its palettes") {
  assets::MapImages images;
  images.background = {.width = 160,
                       .height = 80,
                       .indices = std::vector<std::uint8_t>(std::size_t{160} * 80, 0),
                       .palette = {}};
  images.backgroundPalettes = {{{200, 200, 200, 255}}};
  CHECK(render::MapGroundLight::of(images, std::nullopt, Map).empty());

  images.backgroundPalettes.push_back({{200, 200, 200, 255}});
  images.backgroundPalettes.push_back({{60, 60, 120, 255}});
  const auto light = render::MapGroundLight::of(images, std::nullopt, Map);
  const glm::vec3 night = light.at({80.0F, 40.0F}, hours(0.0F, 1.0F));
  CHECK(night.b > night.r);
  CHECK(night.r < 0.15F);
}
