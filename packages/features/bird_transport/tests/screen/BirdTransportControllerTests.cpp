#include <BirdTransportFeature.hpp>
#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <variant>

#include "BirdTransportFixture.hpp"
#include "screen/BirdTransportController.hpp"
#include "screen/BirdTransportPresenter.hpp"
#include "talk/BirdTransportService.hpp"

namespace dwe::features::bird_transport {
namespace {

using Phase = BirdTransportPhase;

struct Routed : testing::FeatureFixture {
  routing::CommandRouter router{contract::CommandNames};

  Routed() {
    bird.listDinoRegion(1800);
    REQUIRE(feature->addRoutes(router).has_value());
  }

  bool send(std::string_view action) {
    return router.route(
        {.name = std::string{contract::commandName(contract::CommandId::BirdAction)},
         .value = std::string{action}});
  }

  [[nodiscard]] Phase phase() const { return feature->service().talk().phase; }

  // A frame of the game: the feature publishes, the document draws and its keys become commands.
  void frame() {
    feature->press(screen.input);
    if (feature->active()) {
      BirdTransportPresenter{{.service = feature->service(),
                              .ui = *screen.ui,
                              .session = bird.session(),
                              .species = assets::DigimonTable{}}}
          .publish();
    }
    screen.frames(1);
    for (const ui::UiCommand& command : screen.ui->takeCommands()) {
      router.route(command);
    }
  }
};

} // namespace

TEST_CASE("the transport's commands walk the talk to the trip and take its price") {
  Routed routed;
  CHECK_FALSE(routed.send("confirm"));
  routed.feature->open({.waits = true, .carrierSpecies = {}, .maps = nullptr});
  CHECK(routed.screen.ui->isVisible(BirdTransportDocument));
  CHECK(routed.send("confirm"));
  CHECK(routed.phase() == Phase::List);
  CHECK(routed.send("down"));
  CHECK(routed.feature->service().talk().cursor.row == 0);
  CHECK(routed.send("confirm"));
  CHECK(routed.phase() == Phase::Confirm);
  CHECK(routed.send("confirm"));
  CHECK(routed.phase() == Phase::Choice);
  CHECK(routed.send("confirm"));
  CHECK(routed.phase() == Phase::Closed);
  CHECK_FALSE(routed.screen.ui->isVisible(BirdTransportDocument));
  CHECK(routed.bird.money() == 300);
}

TEST_CASE("the transport keeps the game's menu shut and takes any bird action while it shows") {
  Routed routed;
  const ui::UiCommand openMenu{
      .name = std::string{contract::commandName(contract::CommandId::OpenMenu)}, .value = {}};
  CHECK_FALSE(routed.router.route(openMenu));
  routed.feature->open({.waits = false, .carrierSpecies = {}, .maps = nullptr});
  CHECK(routed.router.route(openMenu));
  CHECK(routed.send("sideways"));
  CHECK(routed.router.route({.name = "bird_action", .value = 1.0}));
  CHECK(routed.phase() == Phase::Greeting);
  CHECK(routed.send("cancel"));
  CHECK(routed.phase() == Phase::Greeting);
}

TEST_CASE("the document's confirm key reaches the controller through the commands table") {
  Routed routed;
  routed.feature->open({.waits = true, .carrierSpecies = {}, .maps = nullptr});
  routed.frame();
  routed.screen.press(input::keys::Return);
  routed.frame();
  CHECK(routed.phase() == Phase::List);
  CHECK(std::get<double>(routed.screen.ui->setting("bird.money")) == 1800.0);
}

} // namespace dwe::features::bird_transport
