#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "TestUi.hpp"
#include "save/machine/SaveMachine.hpp"
#include "shown_document.hpp"

namespace dwe::app {
namespace {

// The game pack from the source tree over an empty stand-in base pack, in memory, and its UI.
struct GameUi : test_ui::GamePackUi {
  GameUi() { load(SaveMachineDocument, "ui/save_machine/document"); }
};

} // namespace

TEST_CASE("a screen's document goes with the screen, so a game ended over it leaves no box") {
  GameUi game;
  {
    ShownDocument document{*game.ui, SaveMachineDocument};
    document.show(true);
    REQUIRE(game.ui->isVisible(SaveMachineDocument));
    CHECK(document.shown());
  }
  CHECK_FALSE(game.ui->isVisible(SaveMachineDocument));
}

TEST_CASE("a document hidden by its screen stays hidden when the screen goes") {
  GameUi game;
  ShownDocument other{*game.ui, SaveMachineDocument};
  {
    ShownDocument document{*game.ui, SaveMachineDocument};
    document.show(true);
    document.hide();
    CHECK_FALSE(document.shown());
    // Another owner shows it after the first hid it: the first one going must not hide it.
    other.show(true);
  }
  CHECK(game.ui->isVisible(SaveMachineDocument));
}

} // namespace dwe::app
