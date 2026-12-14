// The player's own touch layout: tweaks, their text and the editor
// (apps/docs/modules/engine/input_touch.md, «Layout editor»).

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>

#include "TouchControlsFixtures.hpp"

namespace dwe::input::touch {
namespace {

constexpr glm::vec2 Landscape{1280.0F, 720.0F};
constexpr glm::vec2 Portrait{720.0F, 1280.0F};

const ControlShape& shapeOf(const std::vector<ControlShape>& shapes, ControlKind kind) {
  return *std::ranges::find(shapes, kind, &ControlShape::kind);
}

std::vector<ControlShape> laidOut(const TouchLayoutTweaks& tweaks, glm::vec2 window) {
  TouchLayout layout;
  layout.setTweaks(tweaks);
  static_cast<void>(layout.fit(window.x, window.y));
  return layout.shapes();
}

} // namespace

TEST_CASE("no tweaks lay the controls out as the fixed table") {
  TouchLayout plain;
  static_cast<void>(plain.fit(Landscape.x, Landscape.y));
  const auto tweaked = laidOut({}, Landscape);
  REQUIRE(plain.shapes().size() == tweaked.size());
  for (std::size_t i = 0; i < tweaked.size(); ++i) {
    CHECK(plain.shapes()[i].fieldCenter == tweaked[i].fieldCenter);
    CHECK(plain.shapes()[i].size == tweaked[i].size);
  }
}

TEST_CASE("a moved group moves its buttons together and only in its orientation") {
  TouchLayoutTweaks tweaks;
  tweaks.landscape.group(TweakGroup::Hub).offset = {-2.0F, -1.0F};
  TouchLayout plain;
  static_cast<void>(plain.fit(Landscape.x, Landscape.y));
  const auto moved = laidOut(tweaks, Landscape);
  const float unit = plain.unit();
  for (const ControlKind kind : {ControlKind::Hub, ControlKind::Back}) {
    CHECK(shapeOf(moved, kind).fieldCenter ==
          shapeOf(plain.shapes(), kind).fieldCenter + glm::vec2{-2.0F, -1.0F} * unit);
    CHECK(shapeOf(moved, kind).menuCenter == shapeOf(plain.shapes(), kind).menuCenter);
  }
  CHECK(shapeOf(moved, ControlKind::StartPill).fieldCenter ==
        shapeOf(plain.shapes(), ControlKind::StartPill).fieldCenter);

  TouchLayout upright;
  static_cast<void>(upright.fit(Portrait.x, Portrait.y));
  const auto portrait = laidOut(tweaks, Portrait);
  CHECK(shapeOf(portrait, ControlKind::Hub).fieldCenter ==
        shapeOf(upright.shapes(), ControlKind::Hub).fieldCenter);
}

TEST_CASE("the editor drags the picked group, splits it and sizes one button alone") {
  TouchLayout layout;
  static_cast<void>(layout.fit(Landscape.x, Landscape.y));
  TouchLayoutEditor editor;
  editor.start({});
  const glm::vec2 hub = shapeOf(layout.shapes(), ControlKind::Hub).fieldCenter;
  REQUIRE(editor.press(hub, layout.shapes(), {0.0F, 0.0F}, layout.reach(), Landscape));
  CHECK(editor.picked() ==
        std::optional{TweakTarget{.group = TweakGroup::Hub, .own = std::nullopt}});
  editor.drag(glm::vec2{-layout.unit(), 0.0F}, layout.unit(), Landscape);
  editor.release();
  CHECK(editor.tweaks().landscape.group(TweakGroup::Hub).offset == glm::vec2{-1.0F, 0.0F});

  editor.toggleSplit(Landscape);
  layout.setTweaks(editor.tweaks());
  static_cast<void>(layout.fit(Landscape.x, Landscape.y));
  const glm::vec2 back = shapeOf(layout.shapes(), ControlKind::Back).fieldCenter;
  REQUIRE(editor.press(back, layout.shapes(), {0.0F, 0.0F}, layout.reach(), Landscape));
  CHECK(editor.picked() ==
        std::optional{TweakTarget{.group = TweakGroup::Hub, .own = ControlKind::Back}});
  editor.resize(3, Landscape);
  const OrientationTweaks& landscape = editor.tweaks().landscape;
  CHECK(landscape.ownOf(ControlKind::Back)->scale == doctest::Approx(1.3F));
  CHECK(landscape.ownOf(ControlKind::Hub)->scale == doctest::Approx(1.0F));
  editor.resize(20, Landscape);
  CHECK(landscape.ownOf(ControlKind::Back)->scale == doctest::Approx(MaxTweakScale));

  editor.toggleSplit(Landscape);
  CHECK_FALSE(editor.tweaks().landscape.isSplit(TweakGroup::Hub));
  CHECK(editor.tweaks().landscape.ownOf(ControlKind::Back)->scale == doctest::Approx(1.0F));
  editor.reset(Landscape);
  CHECK(editor.tweaks().landscape == OrientationTweaks{});
}

TEST_CASE("a layout reads back from its text and a broken line is no layout") {
  TouchLayoutTweaks tweaks;
  tweaks.landscape.group(TweakGroup::Pills).offset = {1.5F, 0.25F};
  tweaks.portrait.group(TweakGroup::Stick).offset = {0.0F, -3.0F};
  tweaks.portrait.split.at(0) = true;
  tweaks.portrait.ownOf(ControlKind::Back)->scale = 1.2F;
  const auto read = parseTweaks(tweaksText(tweaks));
  REQUIRE(read.has_value());
  CHECK(*read == tweaks);
  CHECK_FALSE(parseTweaks("").has_value());
  CHECK_FALSE(parseTweaks("touch1 L 1 2").has_value());
  CHECK_FALSE(parseTweaks(tweaksText(tweaks) + " 9").has_value());
}

} // namespace dwe::input::touch
