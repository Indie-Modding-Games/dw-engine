#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

namespace {

// The test screen shown under the skin `edited`, which the packs' files set up, with hot reload on.
struct EditedSkin {
  Content* content;
  FakeClock clock;
  localization::Catalog texts;
  std::unique_ptr<Ui> ui;

  explicit EditedSkin(Content& packs)
      : content{&packs}, texts{catalogIn(packs.mount(), "en")},
        ui{createUi(*packs.files, texts, &clock)} {
    REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
    ui->show("test");
    REQUIRE(ui->setSkin("edited"));
    ui->update();
  }

  [[nodiscard]] std::string colour() const { return ui->styleProperty("test", "", "color"); }

  // Writes a file of the tests' pack and lets hot reload pick it up, at `seconds`.
  void edit(std::string_view path, std::string_view text, double seconds) {
    content->add(path, text);
    clock.now = seconds;
    ui->reloadChanged();
    ui->update();
  }
};

void addTestScreen(Content& content) {
  content.add("ui/test/document.rml", TestDocument);
  content.add("ui/test/logic.lua", TestLogic);
}

} // namespace

TEST_CASE("hot reload picks up an edited style sheet of the current skin") {
  Content content;
  addTestScreen(content);
  content.add(
      "ui/skins/edited/skin.yaml",
      "id: edited\nname: ui_skin.modern\nextends: modern\ntheme: [ui/skins/edited/theme]\n");
  content.add("ui/skins/edited/theme.rcss", "body { color: #102030; }\n");
  EditedSkin edited{content};
  const std::string before = edited.colour();

  edited.edit("ui/skins/edited/theme.rcss", "body { color: #405060; }\n", 1.0);
  const std::string after = edited.colour();
  CHECK(after != before);
  CHECK(edited.ui->skin() == "edited");
  CHECK(edited.ui->isVisible("test"));
}

TEST_CASE("hot reload picks up an edited skin.yaml of the current skin") {
  Content content;
  addTestScreen(content);
  constexpr std::string_view Manifest =
      "id: edited\nname: ui_skin.modern\nextends: modern\ntheme: [ui/skins/edited/";
  content.add("ui/skins/edited/skin.yaml", std::format("{}first]\n", Manifest));
  content.add("ui/skins/edited/first.rcss", "body { color: #102030; }\n");
  content.add("ui/skins/edited/second.rcss", "body { color: #405060; }\n");
  EditedSkin edited{content};
  const std::string before = edited.colour();

  edited.edit("ui/skins/edited/skin.yaml", std::format("{}second]\n", Manifest), 1.0);
  const std::string after = edited.colour();
  CHECK(after != before);
  CHECK(edited.ui->skin() == "edited");
  CHECK(edited.ui->isVisible("test"));

  // An edit that breaks the skin in use is not taken: the look stays until the next edit.
  edited.edit("ui/skins/edited/skin.yaml", "id: edited\nname: ui_skin.modern\nextends: none\n",
              2.0);
  CHECK(edited.ui->skin() == "edited");
  CHECK(edited.colour() == after);
}

} // namespace dwe::ui::skintest
