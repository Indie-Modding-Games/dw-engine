#include <DamageNumbers.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <variant>
#include <vector>

using dwe::screens::DamageNumbers;
using dwe::screens::NumberColour;
using dwe::screens::NumberIcon;
using dwe::screens::ShownNumber;
using dwe::screens::WindowFraction;

namespace {

constexpr WindowFraction Feet{.x = 0.5, .y = 0.45};

// The y of the first number shown on each frame until none is left.
std::vector<std::int32_t> heights(DamageNumbers& numbers) {
  std::vector<std::int32_t> ys;
  for (int frame = 0; frame < 100; ++frame) {
    numbers.step();
    if (numbers.shown().empty()) {
      break;
    }
    ys.push_back(numbers.shown().front().y);
  }
  return ys;
}

// Adds the values on screen that `seen` does not have yet.
void noteShown(const DamageNumbers& numbers, std::vector<std::int32_t>& seen) {
  for (const ShownNumber& shown : numbers.shown()) {
    if (std::ranges::find(seen, shown.value) == seen.end()) {
      seen.push_back(shown.value);
    }
  }
}

} // namespace

TEST_CASE("a damage number shows 8 pixels over the feet on its first frame, bounces, and goes "
          "after 31 frames") {
  DamageNumbers numbers;
  numbers.add(1, 91, NumberColour::Plain, Feet);
  numbers.step();
  REQUIRE(numbers.shown().size() == 1);
  CHECK(numbers.shown().front() == ShownNumber{.anchor = Feet,
                                               .x = 0,
                                               .y = -8,
                                               .value = 91,
                                               .colour = NumberColour::Plain,
                                               .fighter = 1});

  DamageNumbers again;
  again.add(0, 46, NumberColour::Plain, Feet);
  // entity_text.c: ENTITY_TEXT_Y_OFFSETS, measured in the original as -20, -27, -32, -37, -39
  // relative to the screen's centre for a hit 12 pixels over it.
  const std::vector<std::int32_t> expected{-8,  -15, -20, -25, -27, -28, -27, -25, -20, -15, -8,
                                           -12, -15, -17, -17, -18, -17, -17, -15, -12, -12, -12,
                                           -12, -12, -12, -12, -12, -12, -12, -12, -12};
  CHECK(heights(again) == expected);
  CHECK(again.empty());
}

TEST_CASE("the next number of a fighter shows once the one before has shown 11 frames, 4 pixels "
          "right and down") {
  DamageNumbers numbers;
  numbers.add(1, 10, NumberColour::Plain, Feet);
  numbers.add(1, 20, NumberColour::Plain, Feet);
  for (int frame = 0; frame < 10; ++frame) {
    numbers.step();
    REQUIRE(numbers.shown().size() == 1);
  }
  numbers.step();
  REQUIRE(numbers.shown().size() == 2);
  CHECK(numbers.shown()[1].value == 20);
  CHECK(numbers.shown()[1].x == 4);
  CHECK(numbers.shown()[1].y == -4);
  // Another fighter's queue does not wait.
  numbers.add(0, 5, NumberColour::Poison, Feet);
  numbers.step();
  CHECK(numbers.shown().size() == 3);
  CHECK(numbers.shown().front().colour == NumberColour::Poison);
}

TEST_CASE("a fighter takes no more than 8 numbers at once") {
  DamageNumbers numbers;
  for (int index = 0; index < 9; ++index) {
    numbers.add(2, index + 1, NumberColour::Plain, Feet);
  }
  std::vector<std::int32_t> seen;
  for (int frame = 0; frame < 400 && !numbers.empty(); ++frame) {
    numbers.step();
    noteShown(numbers, seen);
  }
  CHECK(seen == std::vector<std::int32_t>{1, 2, 3, 4, 5, 6, 7, 8});
  // Empty again, it takes new ones at the first place.
  numbers.add(2, 77, NumberColour::Plain, Feet);
  numbers.step();
  REQUIRE(numbers.shown().size() == 1);
  CHECK(numbers.shown().front().x == 0);
}

TEST_CASE("every hit of a long exchange shows its number, though the queue never empties (#604)") {
  constexpr int Hits = 20;
  constexpr int FramesBetween = 20;
  DamageNumbers numbers;
  std::vector<std::int32_t> seen;
  for (int hit = 1; hit <= Hits; ++hit) {
    numbers.add(1, hit, NumberColour::Plain, Feet);
    for (int frame = 0; frame < FramesBetween; ++frame) {
      numbers.step();
      noteShown(numbers, seen);
      CHECK(std::ranges::all_of(numbers.shown(), [](const auto& shown) { return shown.x < 32; }));
    }
    REQUIRE_FALSE(numbers.empty());
  }
  CHECK(seen.size() == Hits);
}

TEST_CASE("a number whose fighter was off the camera takes its place in the queue unseen") {
  DamageNumbers numbers;
  numbers.add(3, 12, NumberColour::Plain, std::nullopt);
  numbers.add(3, 34, NumberColour::Plain, Feet);
  numbers.step();
  CHECK(numbers.shown().empty());
  CHECK_FALSE(numbers.empty());
  numbers.clear();
  CHECK(numbers.empty());
}

TEST_CASE("a fighter's numbers go where its feet are now, the shown and the waiting ones") {
  constexpr WindowFraction Away{.x = 0.8, .y = 0.7};
  DamageNumbers numbers;
  numbers.add(0, 24, NumberColour::Poison, Feet);
  numbers.add(0, 60, NumberColour::Plain, Feet);
  numbers.add(1, 91, NumberColour::Plain, Feet);
  numbers.step();
  REQUIRE(numbers.shown().size() == 2);
  // Between two frames the one on the screen goes with it; the other fighter's stays.
  numbers.follow(0, Away);
  CHECK(numbers.shown()[0].anchor == Away);
  CHECK(numbers.shown()[0].y == -8);
  CHECK(numbers.shown()[1].anchor == Feet);
  for (int frame = 0; frame < 11; ++frame) {
    numbers.step();
  }
  REQUIRE(numbers.shown().size() == 3);
  CHECK(numbers.shown()[1].value == 60);
  CHECK(numbers.shown()[1].anchor == Away);
  CHECK(numbers.shown()[2].anchor == Feet);
  // Off the camera they stay where they last were.
  numbers.follow(0, std::nullopt);
  numbers.step();
  CHECK(numbers.shown()[0].anchor == Away);
}

TEST_CASE("a number added off the camera shows once its fighter is on it") {
  DamageNumbers numbers;
  numbers.add(1, 12, NumberColour::Poison, std::nullopt);
  numbers.step();
  CHECK(numbers.shown().empty());
  numbers.follow(1, Feet);
  numbers.step();
  REQUIRE(numbers.shown().size() == 1);
  CHECK(numbers.shown().front().anchor == Feet);
}

TEST_CASE("the shown numbers pack as anchor percent, offset, value, colour and icon") {
  const std::vector<ShownNumber> shown{
      {.anchor = Feet, .x = 4, .y = -12, .value = 123, .colour = NumberColour::Poison},
      {.anchor = Feet,
       .x = 0,
       .y = -8,
       .value = 500,
       .colour = NumberColour::Gain,
       .icon = NumberIcon::Mp}};
  const auto settings = dwe::screens::settingsOf(shown);
  REQUIRE(settings.size() == 1);
  CHECK(settings.front().name == "battle.damage.numbers");
  CHECK(std::get<std::string>(settings.front().value) ==
        "50.0 45.0 4 -12 123 12 0 50.0 45.0 0 -8 500 11 2 ");
}

TEST_CASE("the field's numbers pack the same under the field document's setting") {
  const std::vector<ShownNumber> shown{{.anchor = Feet, .x = 0, .y = -8, .value = 160}};
  const auto settings = dwe::screens::settingsOf(shown, dwe::screens::FieldNumbersSetting);
  REQUIRE(settings.size() == 1);
  CHECK(settings.front().name == "field.numbers");
  CHECK(std::get<std::string>(settings.front().value) == "50.0 45.0 0 -8 160 0 0 ");
}

TEST_CASE("a healing or raise number keeps its icon and green tint while it bounces in its queue") {
  DamageNumbers numbers;
  numbers.add(0, 1500, NumberColour::Gain, Feet, NumberIcon::Hp);
  numbers.add(0, 1500, NumberColour::Gain, Feet, NumberIcon::Mp);
  numbers.step();
  REQUIRE(numbers.shown().size() == 1);
  CHECK(numbers.shown().front().icon == NumberIcon::Hp);
  CHECK(numbers.shown().front().colour == NumberColour::Gain);
  for (int frame = 0; frame < 11; ++frame) {
    numbers.step();
  }
  REQUIRE(numbers.shown().size() == 2);
  // handleDoubleFloppy: the MP comes second, 4 pixels further right and down.
  CHECK(numbers.shown().back().icon == NumberIcon::Mp);
  CHECK(numbers.shown().back().x == 4);
}

TEST_CASE("smooth motion: a number is drawn between its last two frames' heights") {
  const auto textOf = [](const dwe::screens::ScreenSettings& settings) {
    REQUIRE(settings.size() == 1);
    return std::get<std::string>(settings.front().value);
  };
  DamageNumbers numbers;
  numbers.add(1, 91, NumberColour::Plain, Feet);
  numbers.step();
  // Its first frame: nothing to move from.
  REQUIRE(numbers.moved() == std::vector<std::int32_t>{0});
  CHECK_FALSE(numbers.moving());
  CHECK(textOf(dwe::screens::settingsOf(numbers, 0.0F)) ==
        textOf(dwe::screens::settingsOf(numbers.shown())));
  numbers.step();
  const std::int32_t y = numbers.shown().front().y;
  REQUIRE(numbers.moved() == std::vector<std::int32_t>{-7});
  CHECK(numbers.moving());
  CHECK(textOf(dwe::screens::settingsOf(numbers, 0.0F)) ==
        std::format("50.0 45.0 0 {:.2f} 91 0 0 ", y + 7.0));
  CHECK(textOf(dwe::screens::settingsOf(numbers, 0.5F)) ==
        std::format("50.0 45.0 0 {:.2f} 91 0 0 ", y + 3.5));
  CHECK(textOf(dwe::screens::settingsOf(numbers, 1.0F)) ==
        textOf(dwe::screens::settingsOf(numbers.shown())));
  numbers.clear();
  CHECK(numbers.moved().empty());
}

TEST_CASE("a hit's advantage rides with its number into a setting of its own") {
  DamageNumbers numbers;
  numbers.add(1, 40, NumberColour::Plain, Feet, NumberIcon::None, 2);
  numbers.add(2, 12, NumberColour::Plain, Feet);
  numbers.step();
  REQUIRE(numbers.shown().size() == 2);
  CHECK(numbers.shown()[0].advantage == 2);
  CHECK(numbers.shown()[1].advantage == 0);
  const dwe::screens::ScreenSetting setting = dwe::screens::advantagesOf(numbers.shown());
  CHECK(setting.name == "battle.damage.advantages");
  CHECK(std::get<std::string>(setting.value) == "2 0 ");
}
