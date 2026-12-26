#include <GamepadFamilies.hpp>
#include <GamepadFamilyTable.hpp>
#include <GamepadSymbols.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string_view>

using namespace dwe::input::gamepad;
using dwe::platform::GamepadButton;
using dwe::platform::GamepadFamily;

TEST_CASE("every family has its own id and label") {
  std::set<std::string_view> ids;
  std::set<std::string_view> labels;
  for (const FamilyInfo& info : FamilyTable) {
    CHECK(&familyInfo(info.family) == &info);
    ids.insert(info.id);
    labels.insert(info.label);
  }
  CHECK(ids.size() == FamilyTable.size());
  CHECK(labels.size() == FamilyTable.size());
}

TEST_CASE("a family outside the table reads as the generic one") {
  CHECK(familyInfo(static_cast<GamepadFamily>(200)).family == GamepadFamily::Generic);
}

TEST_CASE("the touch controls print their own confirm and back on the face buttons") {
  CHECK(familyInfo(GamepadFamily::Touch).id == "touch");
  CHECK(familyInfo(GamepadFamily::Touch).faceStyle == FaceStyle::Positions);
  CHECK(buttonSymbol(GamepadFamily::Touch, GamepadButton::South) == symbols::Accept);
  CHECK(buttonSymbol(GamepadFamily::Touch, GamepadButton::East) == symbols::Back);
  CHECK_FALSE(buttonSymbol(GamepadFamily::Touch, GamepadButton::Start));
  CHECK(familyInfo(GamepadFamily::Touch).usedOnConnect);
}

TEST_CASE("the stick clicks read L3 only on the family that prints them so") {
  CHECK(std::ranges::count(FamilyTable, StickClickNumber, &FamilyInfo::stickClickMark) == 1);
}

TEST_CASE("each family names both of its triggers") {
  for (const FamilyInfo& family : FamilyTable) {
    CAPTURE(family.id);
    CHECK_FALSE(family.leftTrigger.empty());
    CHECK_FALSE(family.rightTrigger.empty());
  }
  CHECK(familyInfo(GamepadFamily::PlayStation).leftTrigger == "L2");
  CHECK(familyInfo(GamepadFamily::Nintendo).rightTrigger == "ZR");
}
