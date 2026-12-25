#include <Field.hpp>
#include <Figures.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <SceneWorld.hpp>
#include <SessionStoryMapEdits.hpp>
#include <StoryFigures.hpp>
#include <StoryGameOrders.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "PackStoryRig.hpp"
#include "fixture.hpp"

using dwe::assets::figureKeyOf;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;
using dwe::session::StoryFigureMove;
using dwe::session::StoryFigureRide;
using dwe::session::StoryFigures;
using dwe::session::StoryFiguresHome;
using dwe::session::StoryMapEdit;
using dwe::session::StoryWholeView;

using namespace dwe::session::testing;

namespace {

// A pack story's game on a room, for as long as it lives.
class RoomGame {
public:
  explicit RoomGame(const TestPacks& packs)
      : rig(packStoryRig(packs)), field_(world_, originalRules()) {
    field_.enterMapAt(roomMap("room"), {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
    rig.session->field().attachField(field_);
  }
  RoomGame(const RoomGame&) = delete;
  RoomGame& operator=(const RoomGame&) = delete;
  RoomGame(RoomGame&&) = delete;
  RoomGame& operator=(RoomGame&&) = delete;
  ~RoomGame() { rig.session->field().detachField(); }

  PackStoryRig rig;

private:
  dwe::scene::World world_;
  dwe::game::field::Field field_;
};

const std::int32_t Crate = figureKeyOf("crate");
constexpr glm::ivec2 CrateHome{0, 1000};

// The hall by day and by night, with the one crate they share.
dwe::assets::MapDocument hall(const std::string& time) {
  dwe::assets::MapDocument map = roomMap("my_mod:" + time);
  map.figuresOf = time == "day" ? "" : "my_mod:day";
  dwe::assets::MapFigure crate;
  crate.id = "crate";
  crate.model = "figure/crate";
  crate.position = {CrateHome.x, 0, CrateHome.y};
  crate.radius = 150;
  crate.stays = true;
  map.figures.push_back(crate);
  return map;
}

// Where the crate stands on entering the hall, moved to `push` before leaving it.
glm::ivec2 crateIn(const PackStoryRig& game, const std::string& time,
                   std::optional<glm::ivec2> push = std::nullopt) {
  dwe::scene::World world;
  dwe::game::field::Field field{world, originalRules()};
  dwe::game::field::Figures& figures = field.stage().figures();
  figures.setStore(&game.figures->store());
  field.enterMapAt(hall(time), {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F});
  if (push) {
    REQUIRE(figures.slideTo(Crate, *push));
  }
  return figures.find(Crate)->point();
}

} // namespace

TEST_CASE("a figure pushed by day is there by night, across saves and without its pack") {
  constexpr glm::ivec2 Pushed{0, 1625};
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  REQUIRE(crateIn(game, "day", Pushed) == Pushed);
  const auto saved = savedFile(game);
  CHECK(crateIn(loadedRig(packs, saved), "night") == Pushed);

  // Loaded and saved while nothing has that map: it is there once the pack is back.
  const auto without = savedFile(loadedRig(packs, saved));
  const PackStoryRig back = loadedRig(packs, without);
  CHECK(crateIn(back, "night") == Pushed);

  constexpr glm::ivec2 Again{625, 1625};
  CHECK(crateIn(back, "night", Again) == Again);
  CHECK(crateIn(loadedRig(packs, savedFile(back)), "day") == Again);
}

TEST_CASE("a save from before two maps shared their figures loads") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  // The night had its own then: nobody reads them any more, and the day's hold.
  game.figures->store().put("my_mod:night", Crate, {1000, 1000});
  auto file = savedFile(game);
  CHECK(crateIn(loadedRig(packs, file), "night") == CrateHome);

  file.sections.erase(std::string{StoryFigures::SaveName});
  CHECK(crateIn(loadedRig(packs, file), "night") == CrateHome);
}

TEST_CASE("the places of the moved figures are saved, whatever maps the packs have") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  game.figures->store().put("gone_pack:hall", figureKeyOf("crate"), {300, -450});
  game.figures->store().put("room", figureKeyOf("barrel"), {-10, 20});

  auto file = savedFile(game);
  const PackStoryRig loaded = loadedRig(packs, file);
  CHECK(loaded.figures->store().maps() == game.figures->store().maps());
  // Nothing knows that map, and the next save still keeps it.
  CHECK(savedFile(loaded).sections.at(std::string{StoryFigures::SaveName}).state ==
        file.sections.at(std::string{StoryFigures::SaveName}).state);

  file.sections.erase(std::string{StoryFigures::SaveName});
  REQUIRE(loaded.session->saves().loadFile(file));
  CHECK(loaded.figures->store().maps().empty());
}

TEST_CASE("the figure orders wait for the field, in order") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const RoomGame game{packs};
  runPackStory(game.rig, "assert(not story.figures_moving())\n"
                         "story.figure_move_to('crate', 300, -450)\n"
                         "assert(story.figures_moving())\n"
                         "story.figure_place('barrel', 1, 2)\n"
                         "story.reset_figures()");
  const std::vector<StoryMapEdit> edits = game.rig.orders->takeMapEdits();
  REQUIRE(edits.size() == 3);
  const auto* slide = std::get_if<StoryFigureMove>(&edits[0]);
  REQUIRE(slide != nullptr);
  CHECK(slide->figure == figureKeyOf("crate"));
  CHECK(slide->x == 300);
  CHECK(slide->z == -450);
  CHECK(slide->slide);
  const auto* place = std::get_if<StoryFigureMove>(&edits[1]);
  REQUIRE(place != nullptr);
  CHECK_FALSE(place->slide);
  CHECK(std::holds_alternative<StoryFiguresHome>(edits[2]));
  runPackStory(game.rig, "assert(not story.figures_moving())");
}

TEST_CASE("the whole view is asked for and left") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const RoomGame game{packs};
  runPackStory(game.rig, "story.whole_view(true)\n"
                         "story.whole_view(false)\n"
                         "assert(not pcall(story.whole_view))");
  const std::vector<StoryMapEdit> edits = game.rig.orders->takeMapEdits();
  REQUIRE(edits.size() == 2);
  CHECK(std::get<StoryWholeView>(edits[0]).on);
  CHECK_FALSE(std::get<StoryWholeView>(edits[1]).on);
}

TEST_CASE("the ride orders seat the player and take him off") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const RoomGame game{packs};
  runPackStory(game.rig, "assert(not story.riding_figure())\n"
                         "story.ride_figure('crate')\n"
                         "story.leave_figure()\n"
                         "assert(not pcall(story.ride_figure))");
  const std::vector<StoryMapEdit> edits = game.rig.orders->takeMapEdits();
  REQUIRE(edits.size() == 2);
  const auto* ride = std::get_if<StoryFigureRide>(&edits[0]);
  REQUIRE(ride != nullptr);
  CHECK(ride->figure == figureKeyOf("crate"));
  const auto* leave = std::get_if<StoryFigureRide>(&edits[1]);
  REQUIRE(leave != nullptr);
  CHECK_FALSE(leave->figure.has_value());
}

TEST_CASE("a figure order names a figure and a point a map can have") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const RoomGame game{packs};
  runPackStory(game.rig, "assert(not pcall(story.figure_move_to, 'crate', 40000, 0))\n"
                         "assert(not pcall(story.figure_move_to, 'crate', 5))\n"
                         "assert(not pcall(story.figure_place))");
  CHECK(game.rig.orders->takeMapEdits().empty());
}
