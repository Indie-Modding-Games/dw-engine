#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <Notebook.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GamePackUi.hpp"
#include "adapter_fixture.hpp"
#include "notebook/NotebookPage.hpp"
#include "session_fixture.hpp"

namespace {

using dwe::app::NotebookPage;
using dwe::session::Notebook;
using dwe::session::testing::TestPacks;

constexpr std::string_view Goals = R"(notebook: {owned_trigger: 90, texts: notes, map: art/map}
goals:
  - id: tower
    done: [{trigger: 20}]
    tallies:
      - {id: homes, goal: 3, variable: 7}
      - {id: neighbour, goal: 1, points: [{points: 1, triggers: [15]}]}
    entries:
      - {done: [{trigger: 10}], id: guard, at: [0.5, 0.25], place: one, drawing: art/guard}
      - {done: [{trigger: 11}], id: smith, at: [0, 0], place: two, drawing: art/smith}
  - id: woods
    icon: art/leaf
    entries:
      - {id: glade, place: glade, at: [0, 0], drawing: art/glade, done: [{trigger: 12}]}
)";

void addEmptyNotebook(dwe::assets::MemoryFileSystem& memory) {
  memory.addFile("packs/tests/pack.yaml", "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
  memory.addFile("packs/tests/ui/notebook/document.rml", "<rml><head></head><body></body></rml>");
}

struct Published {
  dwe::app::test::GamePackUi pack{"en", &addEmptyNotebook, "packs/tests"};
  TestPacks packs{{"data/notebook.yaml", Goals}};
  std::unique_ptr<dwe::session::GameSession> session;
  dwe::session::StoryAdapter* story = nullptr;
  Notebook* notebook = nullptr;
  std::unique_ptr<NotebookPage> page;

  Published() {
    auto made = std::make_unique<dwe::session::StoryAdapter>(
        dwe::session::StoryAdapterDesc{.files = &packs.files()});
    auto kept = std::make_unique<Notebook>(
        dwe::session::NotebookDesc{.files = &packs.files(), .story = made.get()});
    story = made.get();
    notebook = kept.get();
    std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
    systems.push_back(std::move(made));
    systems.push_back(std::move(kept));
    session = dwe::session::testing::newGameWith(packs, std::move(systems));
    pack.load(dwe::app::NotebookDocument, "ui/notebook/document");
    page = std::make_unique<NotebookPage>(
        dwe::app::NotebookPageDesc{.notebook = notebook, .ui = pack.ui.get()});
    page->update();
  }
};

} // namespace

TEST_CASE("until it is handed over the notebook only says so") {
  Published made;
  CHECK(made.pack.ui->setting("notebook.owned") == dwe::ui::UiValue{false});
  CHECK(std::holds_alternative<std::monostate>(made.pack.ui->setting("notebook.goals")));
  made.page->act("next");
  CHECK(made.notebook->goal()->id == "tower");
}

TEST_CASE("the page tells of an entry only what the player knows") {
  Published made;
  REQUIRE(made.notebook->give());
  made.page->update();
  CHECK(made.pack.text("notebook.goal.title") == "notes.tower.title");
  CHECK(made.pack.text("notebook.tab.1.icon").empty());
  CHECK(made.pack.text("notebook.tab.2.icon") == "/art/leaf");
  CHECK(made.pack.number("notebook.entries") == 2);
  CHECK(made.pack.text("notebook.entry.1.name").empty());
  CHECK(made.pack.text("notebook.entry.1.note.1").empty());
  CHECK(made.pack.text("notebook.entry.1.drawing") == "/art/guard");

  made.notebook->tellHint();
  made.notebook->tellHint();
  made.page->update();
  CHECK(made.pack.text("notebook.entry.1.place") == "notes.tower.guard.place");
  CHECK(made.pack.text("notebook.entry.1.name").empty());
  CHECK(made.pack.text("notebook.entry.1.note.2") == "notes.tower.guard.hint_2");
  CHECK(made.pack.text("notebook.entry.1.note.3").empty());

  REQUIRE(made.story->state().setTrigger(11, true));
  made.notebook->tick(*made.session, {});
  made.page->update();
  CHECK(made.pack.number("notebook.done") == 1);
  CHECK(made.pack.text("notebook.entry.2.name") == "notes.tower.smith.name");
  CHECK(made.pack.number("notebook.entry.2.seen") == 0);
  made.page->act("seen");
  made.page->update();
  CHECK(made.pack.number("notebook.entry.2.seen") == 4);
}

TEST_CASE("with every entry and count met but one, the page says which is missing") {
  Published made;
  REQUIRE(made.notebook->give());
  auto& story = made.story->state();
  REQUIRE(story.setTrigger(10, true));
  REQUIRE(story.setTrigger(11, true));
  REQUIRE(story.setVariable(7, 3));
  made.notebook->tick(*made.session, {});
  made.page->update();
  CHECK(made.pack.number("notebook.done") == made.pack.number("notebook.entries"));
  CHECK(made.pack.number("notebook.tally.1.count") == made.pack.number("notebook.tally.1.goal"));
  CHECK(made.pack.text("notebook.tally.2.label") == "notes.tower.neighbour");
  CHECK(made.pack.number("notebook.tally.2.count") == 0);
  CHECK(made.pack.ui->setting("notebook.goal.finished") == dwe::ui::UiValue{false});

  REQUIRE(story.setTrigger(15, true));
  REQUIRE(story.setTrigger(20, true));
  made.page->update();
  CHECK(made.pack.number("notebook.tally.2.count") == 1);
  CHECK(made.pack.ui->setting("notebook.goal.finished") == dwe::ui::UiValue{true});
}

TEST_CASE("the page turns round the goals and opens one by its number") {
  Published made;
  REQUIRE(made.notebook->give());
  made.page->act("next");
  made.page->update();
  CHECK(made.pack.number("notebook.goal") == 2);
  made.page->act("next");
  made.page->act("previous");
  CHECK(made.notebook->goal()->id == "woods");
  made.page->act("goal:1");
  made.page->act("goal:7");
  CHECK(made.notebook->goal()->id == "tower");
}

TEST_CASE("the story waits for the notebook it opens until the player closes it") {
  Published made;
  const dwe::session::StoryScreenRequest request{.screen = dwe::session::StoryScreen::Notebook,
                                                 .waits = true};
  CHECK_FALSE(made.page->take(request));
  REQUIRE(made.notebook->give());
  REQUIRE(made.page->take(request));
  CHECK(made.page->active());
  CHECK(made.pack.ui->isVisible(dwe::app::NotebookDocument));
}
