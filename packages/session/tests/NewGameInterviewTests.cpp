#include <FileSystem.hpp>
#include <NewGameInterview.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "session_fixture.hpp"

using dwe::session::interviewPartner;
using dwe::session::interviewTraits;
using dwe::session::testing::errorOf;

namespace {

// Two axes and a grid of four cells, in the shape a pack writes.
constexpr std::string_view Interview = R"(axes:
  - [fire, ice]
  - [bold, calm]
questions:
  - id: element
    intro: my_mod.element_intro
    prompt: my_mod.element
    answers:
      - {text: my_mod.warm, points: {fire: 2}}
      - {text: my_mod.cold, points: {ice: 2}}
      - {text: my_mod.both, points: {fire: 1, ice: 1}}
  - id: temper
    prompt: my_mod.temper
    answers:
      - {text: my_mod.loud, points: {bold: 1}}
      - {text: my_mod.quiet, points: {calm: 1, ice: 1}}
results:
  - {id: fire_bold, traits: [fire, bold], partner: agum}
  - {id: fire_calm, traits: [fire, calm], partner: gabu}
  - {id: ice_bold, traits: [ice, bold], partner: species_b}
  - {id: ice_calm, traits: [ice, calm], partner: species_c}
)";

constexpr std::string_view ExtraQuestion = R"(axes:
  - [fire, ice]
  - [bold, calm]
questions:
  - id: more:final
    prompt: more.final
    answers:
      - {text: more.yes, points: {bold: 3}}
      - {text: more.no, points: {}}
results:
  - {id: fire_bold, traits: [fire, bold], partner: more:pebble}
)";

dwe::session::NewGameInterview parsed() {
  auto interview = dwe::session::parseNewGameInterview(Interview);
  REQUIRE_MESSAGE(interview.has_value(), errorOf(interview));
  return *interview;
}

} // namespace

TEST_CASE("the interview's answers add points and each axis picks its trait for the grid") {
  const dwe::session::NewGameInterview interview = parsed();
  CHECK(interview.questions.size() == 2);
  CHECK(interview.questions[0].intro == std::string{"my_mod.element_intro"});
  CHECK_FALSE(interview.questions[1].intro.has_value());

  CHECK(interviewPartner(interview, std::array<std::size_t, 2>{0, 0}) == "agum");
  CHECK(interviewPartner(interview, std::array<std::size_t, 2>{0, 1}) == "gabu");
  CHECK(interviewPartner(interview, std::array<std::size_t, 2>{1, 0}) == "species_b");
  // fire 1, ice 2: the quiet answer tips the element too.
  CHECK(interviewPartner(interview, std::array<std::size_t, 2>{2, 1}) == "species_c");
  // fire 1 and ice 1 from the same answer: the axis's first wins.
  CHECK(interviewTraits(interview, std::array<std::size_t, 2>{2, 0}) ==
        std::vector<std::string>{"fire", "bold"});
}

TEST_CASE("an interview's questions need two or three answers and the table a result") {
  CHECK_FALSE(dwe::session::parseNewGameInterview(
                  "axes: [[a]]\nquestions:\n  - {id: q, prompt: p, answers: [{text: t, points: "
                  "{a: 1}}]}\nresults: [{id: r, traits: [a], partner: agum}]\n")
                  .has_value());
  CHECK_FALSE(dwe::session::parseNewGameInterview(
                  "axes: [[a]]\nquestions:\n  - {id: q, prompt: p, answers: [{text: t, points: "
                  "{a: 1}}, {text: u, points: {}}]}\nresults: []\n")
                  .has_value());
}

TEST_CASE("a mod adds questions and replaces results of the interview of a pack below it") {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  memory.addFile("base/data/new_game_interview.yaml", Interview);
  memory.addFile("more/pack.yaml", "id: more\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n");
  memory.addFile("more/data/new_game_interview.yaml", ExtraQuestion);
  const std::vector<dwe::assets::PackLocation> packs{
      {.fileSystem = &memory, .root = "base", .origin = dwe::assets::PackOrigin::Engine},
      {.fileSystem = &memory, .root = "more"}};
  auto files = dwe::assets::VirtualFileSystem::mount(packs);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  auto interview = dwe::session::loadNewGameInterview(*files);
  REQUIRE_MESSAGE(interview.has_value(), errorOf(interview));
  REQUIRE(interview->has_value());
  REQUIRE((*interview)->questions.size() == 3);
  CHECK((*interview)->questions[2].id == "more:final");
  CHECK(interviewPartner(**interview, std::array<std::size_t, 3>{0, 1, 0}) == "more:pebble");

  dwe::assets::MemoryFileSystem bare;
  bare.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  const std::vector<dwe::assets::PackLocation> basePack{
      {.fileSystem = &bare, .root = "base", .origin = dwe::assets::PackOrigin::Engine}};
  auto baseFiles = dwe::assets::VirtualFileSystem::mount(basePack);
  REQUIRE(baseFiles.has_value());
  auto none = dwe::session::loadNewGameInterview(*baseFiles);
  REQUIRE(none.has_value());
  CHECK_FALSE(none->has_value());
}
