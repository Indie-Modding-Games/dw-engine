#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>

#include "LabelFitFixture.hpp"

namespace dwe::ui::labelfit {

namespace {

constexpr std::string_view Document = "card_deck";

std::string longText() {
  std::string text;
  for (int sentence = 0; sentence < 3; ++sentence) {
    text += "Your attack grows by one hundred for each card. ";
  }
  return text;
}

void pickCrowdedCard(Ui& ui) {
  ui.setSetting("card_deck.picked", true);
  ui.setSetting("card_deck.picked.card", 1.0);
  ui.setSetting("card_deck.picked.id", 1.0);
  ui.setSetting("card_deck.picked.kind", std::string{"creature"});
  ui.setSetting("card_deck.picked.cross", 1.0);
  ui.setSetting("card_deck.pair.count", 3.0);
  ui.setSetting("card_deck.open", true);
  ui.setSetting("card_deck.revision", 1.0);
}

} // namespace

TEST_CASE("the text of the picked card stays inside the frame in every skin") {
  Screen screen{Document, "en", [](assets::MemoryFileSystem& memory) {
                  memory.addFile("packs/base/text/en/duel_cards.yaml",
                                 "card_text.0001: \"" + longText() + "\"\n");
                }};
  auto& ui = *screen.ui;
  pickCrowdedCard(ui);
  for (const int height : {720, 1080}) {
    ui.resize(height * 16 / 9, height);
    for (const std::string_view skin : Skins) {
      CAPTURE(height);
      CAPTURE(skin);
      screen.skin(skin);
      ui.show(Document, true);
      screen.frames(20);
      const auto words = ui.elementRect(Document, "chosen-words");
      const auto end = ui.elementRect(Document, "chosen-end");
      REQUIRE(words.has_value());
      REQUIRE(end.has_value());
      CHECK(ui.elementText(Document, "chosen-words").starts_with("Your attack"));
      CHECK(words->bottom - words->top > 20.0F);
      CHECK(words->bottom <= end->top + 1.0F);
      ui.hide(Document);
      screen.frames(1);
    }
  }
}

} // namespace dwe::ui::labelfit
