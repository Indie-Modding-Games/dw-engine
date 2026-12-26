#include <Field.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("a loaded game puts the partner back where it stood, or next to the player if taken") {
  // main.c: initializeLoadedMap restores the partner's saved position.
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F), at(600.0F, 400.0F, 1.0F));
  CHECK(field.actors().partner().state().position.x == doctest::Approx(600.0F));
  CHECK(field.actors().partner().state().position.z == doctest::Approx(400.0F));
  CHECK(field.actors().partner().state().yaw == doctest::Approx(1.0F));
  // Close to the player is no reason to move it: only an NPC is (entityCheckCollision).
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F), at(100.0F, 150.0F));
  CHECK(field.actors().partner().state().position.x == doctest::Approx(100.0F));
  CHECK(field.actors().partner().state().position.z == doctest::Approx(150.0F));

  // A spot off the room's free cells: next to the player, as a save without a partner place.
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F), at(5000.0F, 5000.0F));
  const float beside = partnerDistance(field);
  CHECK(beside > 0.0F);
  CHECK(beside < 400.0F);
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  CHECK(partnerDistance(field) == doctest::Approx(beside));
}

namespace {

// A town whose warp cells, with a wall right behind them, lead to exit 0 of a house, at its centre.
std::pair<MapDocument, MapDocument> townToHouse() {
  MapDocument town = townWithExit();
  fill(town, {.column = 50, .row = 38}, {.column = 52, .row = 39}, Blocked);
  return {std::move(town), roomMap("house")};
}

// Walks the player up the stick until a map change is pending, for up to two seconds, running a
// check before each tick.
void walkOntoWarp(Field& field, const std::function<void()>& beforeTick = {}) {
  field.actors().host().setInput({.stick = {0.0F, 1.0F}});
  for (int i = 0; i < 120 && !field.transition().mapChangePending(); ++i) {
    if (beforeTick) {
      beforeTick();
    }
    field.tick(Tick);
  }
  REQUIRE(field.transition().mapChangePending());
}

// A field that has just started play on exit 0 of the town.
struct PlayStart {
  PlayStart() {
    REQUIRE(field.enterMap(roomMap("town"), 0).has_value());
    field.transition().startPlay();
  }

  scene::World world;
  const FieldRules rules = originalRules();
  const TransitionRules& transition = rules.transition;
  Field field{world, rules};
};

} // namespace

TEST_CASE("a warp fades out while the player walks on, and fades in on the new map") {
  const auto [town, house] = townToHouse();
  scene::World world;
  const auto rules = originalRules();
  const TransitionRules& transition = rules.transition;
  const auto darkness = [&](std::int32_t shade) { return shadeDarkness(transition, shade); };
  Field field{world, rules};
  field.enterMapAt(town, at(0.0F, -600.0F, Pi)); // facing world -Z, toward the warp
  CHECK_FALSE(field.transition().mapComing().has_value());
  walkOntoWarp(field);
  CHECK(field.transition().mapComing() == std::optional<std::string_view>{"house"});
  // fade.c: renderFadeOut's first frame: the 20 the last fade in left plus 7.
  CHECK(field.transition().fadeLevel() == doctest::Approx(darkness(27)));
  CHECK_FALSE(field.transition().mapNameShown().has_value());
  const float onWarp = field.actors().host().state().position.z;

  // Frame 9 of the fade out: the player walks on at walk speed, through the wall, whatever the
  // input says.
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 0.4F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(darkness(83)));
  CHECK_FALSE(field.transition().mapNameShown().has_value());
  CHECK(field.actors().host().state().motion == Motion::Walk);
  CHECK(field.actors().host().state().position.z == doctest::Approx(onWarp - 160.0F).epsilon(0.05));
  // Frame 10: the new map's name appears.
  run(field, 0.05F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(darkness(90)));
  CHECK(field.transition().mapNameShown() == std::optional<std::string_view>{"house"});
  CHECK_FALSE(field.transition().takeMapChange().has_value());

  // The map loads when the fade out reaches frame 20: 19 frames after the warp.
  std::optional<MapChange> change;
  int ticks = 0;
  for (; ticks < 60 && !change; ++ticks) {
    field.tick(Tick);
    change = field.transition().takeMapChange();
  }
  if (!change) {
    FAIL("no map change");
    return;
  }
  CHECK(ticks == 30);
  CHECK_FALSE(field.transition().mapComing().has_value());
  CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
  CHECK(field.transition().mapNameShown() == std::optional<std::string_view>{"house"});

  // Game time stood still from the warp on.
  CHECK_FALSE(field.actors().timing().gameTimeRan());

  // The fade in: the player stands still, and game time with it, until its 20th frame.
  REQUIRE(field.enterMap(house, change->exit).has_value());
  CHECK_FALSE(field.transition().mapNameShown().has_value());
  CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
  field.actors().host().setInput({.stick = {0.0F, 1.0F}});
  run(field, 0.9F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(darkness(27)));
  CHECK(field.actors().host().state().position == glm::vec3{0.0F});
  CHECK_FALSE(field.actors().timing().gameTimeRan());
  // Frame 20: the player starts walking again, under the fade's last shade, which goes on the next
  // frame; the walk's first frame does not move (anim.c: startAnimation), the next one does.
  run(field, 0.05F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(darkness(20)));
  CHECK(field.actors().host().state().motion == Motion::Walk);
  CHECK(field.actors().timing().gameTimeRan());
  run(field, 0.05F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  CHECK(field.actors().host().state().position != glm::vec3{0.0F});
}

TEST_CASE("a map change's fade protects the game from the warp until the fade in's end") {
  // fade.c: fadeToBlack sets FADE_PROTECTION on the fade out's first frame and renderFadeIn clears
  // it on the frame after the fade in's last shade, one frame after the player walks again.
  const MapDocument town = townWithExit();
  const MapDocument house = roomMap("house");

  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(town, at(0.0F, -600.0F, Pi));
  CHECK_FALSE(field.transition().fadeProtected());
  walkOntoWarp(field, [&field] { CHECK_FALSE(field.transition().fadeProtected()); });
  CHECK(field.transition().fadeProtected());
  std::optional<MapChange> change;
  for (int ticks = 0; ticks < 60 && !change; ++ticks) {
    field.tick(Tick);
    change = field.transition().takeMapChange();
    CHECK(field.transition().fadeProtected());
  }
  REQUIRE(change.has_value());
  REQUIRE(field.enterMap(house, change->exit).has_value());
  CHECK(field.transition().fadeProtected());
  // Up to the fade in's 20th frame, when the player walks again, the protection holds.
  run(field, 0.95F);
  CHECK(field.actors().timing().playerFree());
  CHECK(field.transition().fadeProtected());
  // The next frame draws no shade and ends it.
  run(field, 0.05F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  CHECK_FALSE(field.transition().fadeProtected());
}

TEST_CASE("a step cell is the one the original reads, the neighbour away from 0 on an edge") {
  // map_collision.c: getTileTrigger (getModelTile) truncates toward 0 and then takes one column
  // less for x < 0 and one row less for z > 0: frzl17's exit 1 puts the player on (-400, 1400), the
  // corner of four cells, and the curling's step cell (column 45, row 35) is the one it reads, so
  // the match starts on arrival.
  MapDocument rink = roomMap("rink");
  rink.warps.at(1).spawn = {-400, 0, 1400};
  const glm::vec3 spawn = assets::toWorldPosition({-400, 0, 1400});
  const CollisionCell start = assets::originalCellAt(spawn);
  CHECK(start == CollisionCell{.column = 45, .row = 35});
  CHECK_FALSE(start == assets::collisionCellAt(spawn));
  fill(rink, start, start, 51);

  scene::World world;
  Field field{world, originalRules()};
  REQUIRE(field.enterMap(rink, 1).has_value());
  field.transition().startPlay();
  const auto tickAsks = [&field] {
    field.tick(Tick);
    return std::ranges::contains(field.triggers().events().cellSections(), 51);
  };
  CHECK(tickAsks());
  // Standing on it, the cell asks again every frame (tamer.c: checkMapInteraction).
  CHECK(tickAsks());
}

TEST_CASE("play starts with a long fade in that holds no one, and a map change then stays dark") {
  // main.c: main: fadeFromBlack(0x28) after the first map: a new game's arrival cell runs on the
  // first frame, and its scripted map change fades out from the fade in's dark first shade
  // (fade.c: fadeToBlack keeps FADE_PROGRESS), so the first map never shows.
  MapDocument town = roomMap("town");
  const CollisionCell spawnCell = assets::collisionCellAt(glm::vec3{0.0F});
  fill(town, spawnCell, spawnCell, 54);

  scene::World world;
  const auto rules = originalRules();
  const TransitionRules& transition = rules.transition;
  CHECK(transition.startFadeInFrames == 40);
  Field field{world, rules};
  REQUIRE(field.enterMap(town, 0).has_value());
  field.transition().startPlay();
  // fade.c: renderFadeIn's first frame of 40: 160 - 160 / 41.
  CHECK(field.transition().fadeLevel() == doctest::Approx(shadeDarkness(transition, 157)));
  field.tick(Tick);
  CHECK(std::ranges::find(field.triggers().events().cellSections(), 54) !=
        field.triggers().events().cellSections().end());
  CHECK(field.actors().timing().gameTimeRan());

  field.transition().startScriptedMapChange({.map = "house", .exit = 0, .trigger = 54}, false);
  std::optional<MapChange> change;
  for (int i = 0; i < 120 && !change; ++i) {
    CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
    field.tick(Tick);
    change = field.transition().takeMapChange();
  }
  CHECK(change.has_value());

  // The map change's fade in on the next map is the usual one of 20 frames (fadeFromBlack(20)).
  REQUIRE(field.enterMap(roomMap("house"), 0).has_value());
  CHECK(field.transition().fadeLevel() == doctest::Approx(shadeDarkness(transition, 153)));
  run(field, 1.1F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
}

TEST_CASE("a map change's fade in runs on while a care scene holds the player") {
  scene::World world;
  Field field{world, originalRules()};
  REQUIRE(field.enterMap(roomMap("town"), 0).has_value());
  run(field, 1.1F);
  field.transition().startScriptedMapChange({.map = "house", .exit = 0, .trigger = 54}, false);
  std::optional<MapChange> change = tickToChange(field, 120);
  REQUIRE(change.has_value());
  REQUIRE(field.enterMap(roomMap("house"), 0).has_value());
  field.stage().holds().holdForCare(true, CareClock::Stops);
  CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
  run(field, 1.1F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
}

TEST_CASE("a loaded game starts with the same long fade in, at its saved place") {
  // main.c: main: fadeFromBlack(0x28) follows initializeLoadedMap as it follows a new game's
  // initializeMap: the saved map comes in from black over 40 frames, with the player free.
  scene::World world;
  const auto rules = originalRules();
  const TransitionRules& transition = rules.transition;
  Field field{world, rules};
  field.enterMapAt(roomMap("room"), at(200.0F, 0.0F), at(600.0F, 400.0F, 1.0F));
  // Entering at a place has no fade of its own: the screen shows at once without startPlay.
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  CHECK_FALSE(field.transition().fadeProtected());
  field.transition().startPlay();
  CHECK(field.transition().fadeLevel() == doctest::Approx(shadeDarkness(transition, 157)));
  CHECK(field.transition().fadeProtected());
  field.tick(Tick);
  CHECK(field.actors().timing().playerFree());
  run(field, 1.0F);
  CHECK(field.transition().fadeLevel() > 0.0F);
  run(field, 1.2F);
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  CHECK_FALSE(field.transition().fadeProtected());
}

TEST_CASE_FIXTURE(PlayStart, "the fade in runs on while a battle holds the field") {
  // fade.c: renderFadeIn is a drawn object: it steps on every drawn frame, a battle's too, so a
  // battle started under the start of play's fade in does not stay dark.
  CHECK(field.transition().fadeLevel() == doctest::Approx(shadeDarkness(transition, 157)));
  // The battle ticks only the fade in: 40 frames of 20 a second and the one that ends it.
  for (int i = 0; i < 60; ++i) {
    field.transition().fade().tick(Tick);
  }
  CHECK(field.transition().fadeLevel() > 0.0F);
  for (int i = 0; i < 90; ++i) {
    field.transition().fade().tick(Tick);
  }
  CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  CHECK(field.transition().fade().shadeNow() == std::optional<std::int32_t>{40});
  // Nothing else moved: no cell ran, no game time passed.
  CHECK_FALSE(field.actors().timing().gameTimeRan());
}

TEST_CASE_FIXTURE(
    PlayStart,
    "a shade held by a battle stays, a map change fades on from it and a release fades in") {
  // battle_tick.c: handleCommands: a partner called back fades the screen to black (fadeToBlack)
  // while the battle still runs; the field keeps that shade until a map change or a fade in.
  field.transition().fade().hold(transition.shadeMax);
  CHECK(field.transition().fade().held());
  CHECK(field.transition().fade().shadeNow() == std::optional<std::int32_t>{transition.shadeMax});
  for (int i = 0; i < 30; ++i) {
    field.transition().fade().tick(Tick);
  }
  CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));

  SUBCASE("a scripted map change stays black") {
    field.transition().startScriptedMapChange({.map = "house", .exit = 0, .trigger = 0}, false);
    CHECK_FALSE(field.transition().fade().held());
    CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
    field.transition().releaseShade();
    CHECK(field.transition().fadeLevel() == doctest::Approx(1.0F));
  }
  SUBCASE("a release with no map change fades back in") {
    field.transition().releaseShade();
    CHECK_FALSE(field.transition().fade().held());
    CHECK(field.transition().fadeLevel() > 0.0F);
    for (int i = 0; i < 60; ++i) {
      field.transition().fade().tick(Tick);
    }
    CHECK(field.transition().fadeLevel() == doctest::Approx(0.0F));
  }
}

TEST_CASE("a fade out started during a fade in goes on from the shade the fade in drew") {
  // fade.c: fadeToBlack adds its step to FADE_PROGRESS; a whole warp fade in leaves 20 there.
  const auto rules = originalRules();
  const TransitionRules& transition = rules.transition;
  CHECK(fadeInShade(transition, 1, 40) == 157);
  CHECK(fadeInShade(transition, 40, 40) == 40);
  CHECK(fadeOutShade(transition, 1, 157) == 160);
  CHECK(fadeOutShade(transition, 1, 40) == 47);
  CHECK(fadeOutShade(transition, 1) == 27);
}

} // namespace dwe::game::field::testing
