#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_contract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {

namespace {

void setFieldNeeds(Ui& ui, bool hunger, bool sleep, bool toilet, bool tired = false,
                   bool injured = false, bool sick = false) {
  ui.setSetting("hud.need.0.active", hunger);
  ui.setSetting("hud.need.1.active", sleep);
  ui.setSetting("hud.need.2.active", toilet);
  ui.setSetting("hud.need.3.active", tired);
  ui.setSetting("hud.need.4.active", injured);
  ui.setSetting("hud.need.5.active", sick);
  bumpFieldRevision(ui);
}

// The urgency the game ranks the needs with (hud.need.<i>.urgency), in the hud.need list's order:
// hunger, sleep, toilet, tiredness, injury, sickness. Published with the next revision.
void setFieldUrgency(Ui& ui, const std::array<int, 6>& ranks) {
  for (std::size_t index = 0; index < ranks.size(); ++index) {
    ui.setSetting(std::format("hud.need.{}.urgency", index), static_cast<double>(ranks.at(index)));
  }
}

void placePartner(Ui& ui, bool visible) {
  ui.setSetting("hud.partner.visible", visible);
  ui.setSetting("hud.partner.x", visible ? 40.0 : 0.0);
  ui.setSetting("hud.partner.y", visible ? 30.0 : 0.0);
  const UiValue current = ui.setting("hud.partner.revision");
  const double* count = std::get_if<double>(&current);
  ui.setSetting("hud.partner.revision", (count == nullptr ? 0.0 : *count) + 1.0);
  ui.update();
}

// The need class the bubble has, or an empty string.
std::string bubbleNeed(const Ui& ui) {
  for (const std::string_view need : {"hunger", "sleep", "toilet", "tired", "injured", "sick"}) {
    if (ui.elementHasClass("hud", "field-partner-bubble", need)) {
      return std::string{need};
    }
  }
  return {};
}

} // namespace

TEST_CASE("the need bubble shows the need the original's bubble would, over the partner's head") {
  Content content;
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  // The original's bubble: the stacked one (need_bubble_stack) off.
  ui->setSetting("need_bubble_stack", false);
  placePartner(*ui, true);
  setFieldNeeds(*ui, false, false, false);
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-2"));
  CHECK(ui->styleProperty("hud", "field-partner-bubble", "left") == "40%");
  CHECK(ui->styleProperty("hud", "field-partner-bubble", "top") == "30%");

  // Each need alone.
  setFieldNeeds(*ui, true, false, false);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  CHECK(bubbleNeed(*ui) == "hunger");
  setFieldNeeds(*ui, false, true, false);
  CHECK(bubbleNeed(*ui) == "sleep");
  setFieldNeeds(*ui, false, false, true);
  CHECK(bubbleNeed(*ui) == "toilet");

  // Several: the highest first (partner_impl.c: handleConditionBubble: sleep, then hunger, then the
  // toilet)...
  setFieldNeeds(*ui, false, false, false);
  setFieldNeeds(*ui, true, true, true);
  CHECK(bubbleNeed(*ui) == "sleep");
  // ...and after 50 frames at 20 a second the highest other one, so the two highest take turns.
  ui->tick(input, 2.0);
  CHECK(bubbleNeed(*ui) == "sleep");
  ui->tick(input, 0.6);
  CHECK(bubbleNeed(*ui) == "hunger");
  ui->tick(input, 2.6);
  CHECK(bubbleNeed(*ui) == "sleep");
  setFieldNeeds(*ui, true, false, true);
  CHECK(bubbleNeed(*ui) == "hunger");
  ui->tick(input, 2.6);
  CHECK(bubbleNeed(*ui) == "toilet");

  // Tiredness goes between sleep and hunger (partner_impl.c: handleConditionBubble: condition bit
  // 0x02, bubble 4).
  setFieldNeeds(*ui, false, false, false);
  setFieldNeeds(*ui, false, false, false, true);
  CHECK(bubbleNeed(*ui) == "tired");
  setFieldNeeds(*ui, false, false, false);
  setFieldNeeds(*ui, true, false, true, true);
  CHECK(bubbleNeed(*ui) == "tired");
  ui->tick(input, 2.6);
  CHECK(bubbleNeed(*ui) == "hunger");
  setFieldNeeds(*ui, false, false, false);
  setFieldNeeds(*ui, true, true, false, true);
  CHECK(bubbleNeed(*ui) == "sleep");
  ui->tick(input, 2.6);
  CHECK(bubbleNeed(*ui) == "tired");

  // Hidden while the partner is not on the screen.
  placePartner(*ui, false);
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
}

namespace {

// The needs on the stacked bubble's icons, left to right; empty icons left out.
std::vector<std::string> stackedNeeds(const Ui& ui) {
  std::vector<std::string> needs;
  for (const std::string_view icon :
       {"field-partner-bubble-icon-0", "field-partner-bubble-icon-1", "field-partner-bubble-icon-2",
        "field-partner-bubble-icon-3", "field-partner-bubble-icon-4"}) {
    for (const std::string_view need : {"hunger", "sleep", "toilet", "tired", "injured", "sick"}) {
      if (ui.elementHasClass("hud", icon, need)) {
        needs.emplace_back(need);
      }
    }
  }
  return needs;
}

} // namespace

TEST_CASE(
    "the need bubble shows several needs side by side, most urgent first, unless turned off") {
  // An engine improvement (need_bubble_stack, on unless turned off): the original shows one need at
  // a time, the two most urgent taking turns (partner_impl.c: handleConditionBubble).
  Content content;
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  placePartner(*ui, true);

  // One need is the original's bubble, its need on the first icon.
  setFieldNeeds(*ui, true, false, false);
  CHECK(bubbleNeed(*ui) == "hunger");
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-2"));
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"hunger"});

  // Two: one balloon with both, in the original's priority (tiredness before hunger).
  setFieldNeeds(*ui, true, false, false, true);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "stack-2"));
  CHECK(bubbleNeed(*ui).empty());
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"tired", "hunger"});
  // They stay together: no turns.
  ui->tick(input, 2.6);
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"tired", "hunger"});
  setFieldNeeds(*ui, true, false, true);
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"hunger", "toilet"});

  // Four, all of them; with no urgency published, in the original's priority.
  setFieldNeeds(*ui, true, true, true, true);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "stack-4"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-3"));
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"sleep", "tired", "hunger", "toilet"});

  // Six: the five most urgent in one balloon, by the urgency the game ranks them with
  // (hud.need.<i>.urgency, 1 the soonest to do harm); the sixth waits.
  setFieldUrgency(*ui, {3, 5, 1, 6, 4, 2});
  setFieldNeeds(*ui, true, true, true, true, true, true);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "stack-5"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-4"));
  CHECK(bubbleNeed(*ui).empty());
  CHECK(stackedNeeds(*ui) ==
        std::vector<std::string>{"toilet", "sick", "hunger", "injured", "sleep"});
  // A new order redraws it, with no turns in between.
  setFieldUrgency(*ui, {1, 2, 3, 4, 5, 6});
  bumpFieldRevision(*ui);
  CHECK(stackedNeeds(*ui) ==
        std::vector<std::string>{"hunger", "sleep", "toilet", "tired", "injured"});
  ui->tick(input, 2.6);
  CHECK(stackedNeeds(*ui) ==
        std::vector<std::string>{"hunger", "sleep", "toilet", "tired", "injured"});
  // Needs without a rank go after the ranked ones, in the original's priority among them.
  setFieldUrgency(*ui, {0, 0, 1, 0, 0, 0});
  setFieldNeeds(*ui, true, true, true, true);
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{"toilet", "sleep", "tired", "hunger"});

  // Turned off: only the original's one, whichever of its turns it is on, by its own priority.
  setFieldUrgency(*ui, {1, 2, 3, 4, 5, 6});
  setFieldNeeds(*ui, true, true, true, true, true, true);
  ui->setSetting("need_bubble_stack", false);
  ui->update();
  for (const std::string_view stack : {"stack-2", "stack-3", "stack-4", "stack-5"}) {
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", stack));
  }
  CHECK_FALSE(bubbleNeed(*ui).empty());
  CHECK(stackedNeeds(*ui) == std::vector<std::string>{bubbleNeed(*ui)});
  setFieldNeeds(*ui, false, false, false);
  setFieldNeeds(*ui, true, true, true, true, true, true);
  CHECK(bubbleNeed(*ui) == "sleep");
  ui->tick(input, 2.6);
  CHECK(bubbleNeed(*ui) == "tired");
}

TEST_CASE("the need bubble plays the original's frames: growth, the need's animation, burst, gap") {
  // bubble.c: tickConditionBubble counts the bubble's frames at 20 a second, a new bubble every 60
  // (handleConditionBubble: CONDITION_BUBBLE_TIMER) or at 50 for the other need's; the skin draws
  // each frame by the class "frame-<n>".
  Content content;
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  ui->setSetting("need_bubble_stack", false);
  placePartner(*ui, true);
  const auto onFrame = [&ui](int frame) {
    return ui->elementHasClass("hud", "field-partner-bubble", "frame-" + std::to_string(frame));
  };
  setFieldNeeds(*ui, false, true, false);
  CHECK(onFrame(1));
  ui->tick(input, 0.56);
  CHECK(onFrame(12));
  CHECK_FALSE(onFrame(1));
  // One need alone: past the burst (51) to the gap, then a new bubble on frame 1 at 60.
  ui->tick(input, 2.0);
  CHECK(onFrame(52));
  ui->tick(input, 0.5);
  CHECK(onFrame(2));
  // With another need, its bubble takes over at 50 frames, from frame 1.
  setFieldNeeds(*ui, true, true, false);
  CHECK(bubbleNeed(*ui) == "sleep");
  ui->tick(input, 2.5);
  CHECK(bubbleNeed(*ui) == "hunger");
  CHECK(onFrame(1));
  // The frames stop while the bubble is not drawn.
  placePartner(*ui, false);
  ui->tick(input, 1.0);
  placePartner(*ui, true);
  CHECK(onFrame(1));
}

namespace {

// The evolving bubble's frame the game publishes (hud.partner.evolving), with a new revision.
void setEvolvingFrame(Ui& ui, int frame) {
  ui.setSetting("hud.partner.evolving", static_cast<double>(frame));
  placePartner(ui, true);
}

} // namespace

TEST_CASE("the evolving bubble shows over the partner on the game's frames, over any need") {
  // main/evl.c: tickEvoSequenceLoading makes bubble 7 (bubble.c: CONDITION_ICON_EVOLVING) as the
  // partner starts to evolve; the game steps it and publishes its frame.
  for (const bool stacked : {false, true}) {
    CAPTURE(stacked);
    Content content;
    auto ui = createUi(content.mount());
    input::InputState input{input::defaultActionMap()};
    REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
    ui->show("hud");
    ui->setSetting("need_bubble_stack", stacked);
    placePartner(*ui, true);
    // A need left from before the evolution: the evolving bubble takes the balloon.
    setFieldNeeds(*ui, true, true, false);
    setEvolvingFrame(*ui, 1);
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "evolving"));
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "frame-1"));
    CHECK(bubbleNeed(*ui).empty());
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-2"));
    CHECK(ui->elementHasClass("hud", "field-partner-bubble-icon-0", "evolving"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble-icon-0", "sleep"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble-icon-1", "hunger"));
    // The game's frames, not the script's count.
    ui->tick(input, 1.0);
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "frame-1"));
    setEvolvingFrame(*ui, 30);
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "frame-30"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "frame-1"));
    setEvolvingFrame(*ui, 51);
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "frame-51"));
    // Gone after the burst; the new form has no need.
    setFieldNeeds(*ui, false, false, false);
    setEvolvingFrame(*ui, 0);
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "evolving"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble-icon-0", "evolving"));
    // A need after it is the need bubble again.
    setFieldNeeds(*ui, true, false, false);
    CHECK(bubbleNeed(*ui) == "hunger");
  }
}

} // namespace dwe::ui::uitest
