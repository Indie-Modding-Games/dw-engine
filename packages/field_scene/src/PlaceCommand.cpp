#include <CoreNumberText.hpp>
#include <CoreWords.hpp>
#include <MapDocument.hpp>
#include <PlaceCommand.hpp>

#include <array>
#include <format>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

namespace {

constexpr std::string_view NpcPrefix = "npc:";

} // namespace

core::Result<Placement> placementFromText(std::string_view text) {
  const std::vector<std::string_view> words = core::wordsOf(text);
  const auto usage = [&] {
    return core::fail(
        std::format("'{}': expected '<player|partner|npc:<id>> <x> <z> <rotation>' (the partner "
                    "may add '<clip> <frame> <fx> <fz>')",
                    text));
  };
  if (words.size() != 4 && !(words.size() == 8 && words[0] == "partner")) {
    return usage();
  }
  Placement placement;
  if (words[0] == "player") {
    placement.who = Placement::Who::Player;
  } else if (words[0] == "partner") {
    placement.who = Placement::Who::Partner;
  } else if (words[0].starts_with(NpcPrefix)) {
    const auto npc = core::wholeNumber<std::int32_t>(words[0].substr(NpcPrefix.size()));
    if (!npc) {
      return usage();
    }
    placement.who = Placement::Who::Npc;
    placement.npc = *npc;
  } else {
    return usage();
  }
  std::array<std::int32_t, 3> numbers{};
  for (std::size_t index = 0; index < numbers.size(); ++index) {
    const auto number = core::wholeNumber<std::int32_t>(words[index + 1]);
    if (!number) {
      return usage();
    }
    numbers[index] = *number;
  }
  // The original's Z points into the screen, the world's out of it (core::fromOriginalAxes).
  placement.ground = {static_cast<float>(numbers[0]), -static_cast<float>(numbers[1])};
  placement.yaw = assets::yawFromOriginal(numbers[2]);
  if (words.size() == 8) {
    std::array<std::int32_t, 4> clip{};
    for (std::size_t index = 0; index < clip.size(); ++index) {
      const auto number = core::wholeNumber<std::int32_t>(words[index + 4]);
      if (!number || (index < 2 && *number < 0)) {
        return usage();
      }
      clip[index] = *number;
    }
    placement.clip = Placement::ClipUnderWay{
        .id = clip[0], .frame = clip[1], .fractionX = clip[2], .fractionZ = clip[3]};
  }
  return placement;
}

} // namespace dwe::app
