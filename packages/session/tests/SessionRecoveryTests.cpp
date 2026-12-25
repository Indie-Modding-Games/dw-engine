#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <ostream>
#include <string>

#include "session_fixture.hpp"

using dwe::game::save::MemorySaveStorage;
using dwe::game::save::SaveFile;
using dwe::game::save::SlotId;
using dwe::game::save::SlotKind;
using dwe::session::GameSession;
using namespace dwe::session::testing;

namespace {

constexpr SlotId Home{.kind = SlotKind::Manual, .index = 2};
constexpr SlotId Point{.kind = SlotKind::Autosave, .index = 1};

void playFor(GameSession& session, double seconds) {
  session.progress().countPlayTime(seconds);
  session.tick(Tick);
}

std::optional<SlotId> goToBackground(GameSession& session) {
  auto now = session.saves().saveFile();
  REQUIRE_MESSAGE(now.has_value(), errorOf(now));
  const auto written = session.saves().writeRecovery(*now);
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  return *written;
}

} // namespace

TEST_CASE("a game closed in the background goes on from its recovery point, in its own slot") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto played = newGame(packs, &storage);
  REQUIRE(played->saves().save(Home).has_value());
  const std::string saved = storage.read("slot_02.yaml").value().value();
  CHECK_FALSE(goToBackground(*played));

  playFor(*played, 30.0);
  CHECK(goToBackground(*played) == Point);
  CHECK(played->saves().homeSlot() == Home);
  CHECK(storage.read("slot_02.yaml").value() == saved);

  const auto next = newGame(packs, &storage, 3);
  const auto read = next->saves().load(Point);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(next->progress().playSeconds() >= 30.0);
  CHECK(next->saves().homeSlot() == Home);

  // The next save has it all, so the point goes.
  playFor(*next, 5.0);
  REQUIRE(next->saves().save(Home).has_value());
  CHECK_FALSE(storage.read("autosave_01.yaml").value().has_value());
}

TEST_CASE("a game never saved has a recovery point too, and one played without saving has none") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto played = newGame(packs, &storage);
  CHECK(goToBackground(*played) == Point);
  CHECK_FALSE(played->saves().homeSlot().has_value());

  const auto unsaved = newGame(packs, nullptr);
  const auto now = unsaved->saves().saveFile();
  REQUIRE_MESSAGE(now.has_value(), errorOf(now));
  const auto written = unsaved->saves().writeRecovery(*now);
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  CHECK_FALSE(written->has_value());
}
