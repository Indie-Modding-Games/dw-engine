#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <vector>

#include "net/CoopNames.hpp"

using namespace dwe::app;
namespace save = dwe::game::save;

namespace {

save::SlotInfo saved(int index, std::string tamer, std::int64_t updated) {
  save::SlotInfo info;
  info.slot = save::SlotId{.kind = save::SlotKind::Manual, .index = index};
  info.state = save::SlotInfo::State::Saved;
  info.header.emplace();
  info.header->summary.tamer = std::move(tamer);
  info.header->updated = std::chrono::sys_seconds{std::chrono::seconds{updated}};
  return info;
}

} // namespace

TEST_CASE("a room names the player by its profile, then the chosen save, then the last played") {
  CoopNameSources sources{
      .profile = "Jugador", .profileNamed = false, .chosen = "Ana", .recent = "Leo"};
  CHECK(coopPlayerName(sources) == "Ana");
  sources.chosen.clear();
  CHECK(coopPlayerName(sources) == "Leo");
  sources.recent.clear();
  CHECK(coopPlayerName(sources) == "Jugador");
  sources.profile = "Mika";
  sources.profileNamed = true;
  sources.chosen = "Ana";
  CHECK(coopPlayerName(sources) == "Mika");
}

TEST_CASE("the last played save is the newest one a game can play and that has a tamer") {
  std::vector<save::SlotInfo> slots{saved(1, "Old", 10), saved(2, "New", 30), saved(3, "", 50)};
  slots.push_back(save::SlotInfo{});
  CHECK(newestTamer(slots) == "New");
  CHECK(newestTamer({}).empty());
}
