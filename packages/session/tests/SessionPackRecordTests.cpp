#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <SessionPackRecord.hpp>

#include <doctest/doctest.h>

#include <string>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::save::SaveFile;
using dwe::session::testing::newGame;
using dwe::session::testing::TestPacks;
using dwe::session::testing::session_rig::placedOn;
using dwe::session::testing::session_rig::throughText;

TEST_CASE("a save keeps its packs and a place on an unmounted pack's map goes to the field start") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  const SaveFile saved = throughText(session->saves().saveFile().value());
  REQUIRE(saved.sections.contains(dwe::session::PacksSectionName));

  const auto recorded = dwe::session::savedPacksOf(saved);
  REQUIRE_FALSE(recorded.empty());
  CHECK(recorded.front().id == "base");

  const auto loaded = newGame(packs, nullptr, 7);
  REQUIRE(loaded->saves().loadFile(throughText(placedOn(saved, "tend"))));
  CHECK(loaded->field().savedPlace().has_value());
  CHECK_FALSE(loaded->field().takeMovedToFieldStart());

  REQUIRE(loaded->saves().loadFile(throughText(placedOn(saved, "gone:cave"))));
  CHECK_FALSE(loaded->field().savedPlace().has_value());
  CHECK(loaded->field().takeMovedToFieldStart());
  CHECK_FALSE(loaded->field().takeMovedToFieldStart());

  SaveFile older = placedOn(saved, "fila");
  older.sections.erase(std::string{dwe::session::PacksSectionName});
  REQUIRE(loaded->saves().loadFile(throughText(older)));
  CHECK(dwe::session::savedPacksOf(older).empty());
  REQUIRE(loaded->field().savedPlace().has_value());
  CHECK(loaded->field().savedPlace()->map == "fila");
}
