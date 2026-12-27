#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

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

// The HUD with each skin's own bubble (need_bubble_style "classic"), the one these tests check.
std::unique_ptr<Ui> classicHudUi(Content& content) {
  auto ui = hudUi(content);
  ui->setSetting("need_bubble_style", std::string{"classic"});
  return ui;
}

} // namespace

TEST_CASE("the need bubble shows the need the original's bubble would, over the partner's head") {
  Content content;
  auto ui = classicHudUi(content);
  input::InputState input{input::defaultActionMap()};
  // The original's bubble: the stacked one (need_bubble_stack) off.
  ui->setSetting("need_bubble_stack", false);
  placePartner(*ui, true);
  setFieldNeeds(*ui, false, false, false);
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "stack-2"));

  // Each need alone, the bubble's corner on a whole pixel.
  setFieldNeeds(*ui, true, false, false);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  for (const std::string_view side : {"left", "top"}) {
    const std::string place = ui->styleProperty("hud", "field-partner-bubble", side);
    CAPTURE(place);
    CHECK(place.ends_with("px"));
    CHECK(place.find('.') == std::string::npos);
  }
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

  // Hidden while the partner is not on the screen, once it has shrunk away with what it showed.
  placePartner(*ui, false);
  CHECK(ui->elementHasClass("hud", "field-partner-bubble", "closing"));
  CHECK(bubbleNeed(*ui) == "tired");
  ui->tick(input, 0.3);
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "closing"));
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
  auto ui = classicHudUi(content);
  input::InputState input{input::defaultActionMap()};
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
  auto ui = classicHudUi(content);
  input::InputState input{input::defaultActionMap()};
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
    auto ui = classicHudUi(content);
    input::InputState input{input::defaultActionMap()};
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
    ui->tick(input, 0.3);
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "evolving"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble-icon-0", "evolving"));
    // A need after it is the need bubble again.
    setFieldNeeds(*ui, true, false, false);
    CHECK(bubbleNeed(*ui) == "hunger");
  }
}

namespace {

// The needs on the shared bubble's slots, most urgent first; empty slots left out.
std::vector<std::string> sharedNeeds(const Ui& ui) {
  std::vector<std::string> needs;
  for (int slot = 0; slot < 5; ++slot) {
    for (const std::string_view need : {"hunger", "sleep", "toilet", "tired", "injured", "sick"}) {
      if (ui.elementHasClass("hud", std::format("field-need-bubble-icon-{}", slot), need)) {
        needs.emplace_back(need);
      }
    }
  }
  return needs;
}

float iconWidth(const Ui& ui, int slot) {
  const Ui::Rect box = ui.elementRect("hud", std::format("field-need-bubble-icon-{}", slot))
                           .value_or(Ui::Rect{.left = 0.0F, .right = 1.0F});
  return box.right - box.left;
}

// The game's HUD in one skin with the partner in view.
struct PartnerHud {
  explicit PartnerHud(std::string_view skin) : ui{hudUi(content, skin)} { placePartner(*ui, true); }

  Content content;
  std::unique_ptr<Ui> ui;
  input::InputState input{input::defaultActionMap()};
};

} // namespace

TEST_CASE("the chosen need bubble style draws one shared bubble in every skin, most urgent first") {
  // An engine improvement (need_bubble_style, balloon_chips unless chosen): the three new looks are
  // one element styled by ui/hud/need_bubble.rcss alone, shown instead of the skin's own bubble.
  for (const std::string_view skin : {"original", "ribbon", "pixel", "devvago", "modern"}) {
    CAPTURE(skin);
    PartnerHud hud{skin};
    auto& ui = hud.ui;
    auto& input = hud.input;
    setFieldUrgency(*ui, {3, 0, 1, 2, 0, 0});
    setFieldNeeds(*ui, true, false, false);
    // Nothing chosen: the default style, one need in the round balloon.
    CHECK(ui->elementHasClass("hud", "field-need-bubble", "shown"));
    CHECK(ui->elementHasClass("hud", "field-need-bubble", "balloon_chips"));
    CHECK(ui->elementHasClass("hud", "field-need-bubble", "count-1"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-partner-bubble", "shown"));
    CHECK(sharedNeeds(*ui) == std::vector<std::string>{"hunger"});

    for (const std::string_view style : {"tidy_pill", "balloon_chips", "thought_cloud"}) {
      CAPTURE(style);
      ui->setSetting("need_bubble_style", std::string{style});
      ui->update();
      setFieldNeeds(*ui, true, false, true, true);
      CHECK(ui->elementHasClass("hud", "field-need-bubble", style));
      CHECK(ui->elementHasClass("hud", "field-need-bubble", "count-3"));
      CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble", "count-1"));
      CHECK(sharedNeeds(*ui) == std::vector<std::string>{"toilet", "tired", "hunger"});
      // The pill keeps every slot the same size; the others shrink all but the most urgent.
      CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble-slot-0", "small"));
      CHECK(ui->elementHasClass("hud", "field-need-bubble-slot-1", "small") ==
            (style != "tidy_pill"));
      // Small by size, not by a transform: a transformed sprite does not snap to whole pixels and
      // draws a line of its neighbour in the sheet.
      const float shrunk = iconWidth(*ui, 1) / iconWidth(*ui, 0);
      CHECK(shrunk == doctest::Approx(style == "tidy_pill" ? 1.0 : 2.0 / 3.0).epsilon(0.03));
      for (const std::string_view other : {"tidy_pill", "balloon_chips", "thought_cloud"}) {
        if (other != style) {
          CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble", other));
        }
      }
    }

    // Classic hands the needs back to the skin's own bubble (the modern skin's style hides it).
    ui->setSetting("need_bubble_style", std::string{"classic"});
    ui->update();
    ui->tick(input, 0.3);
    CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble", "shown"));
    CHECK(ui->elementHasClass("hud", "field-partner-bubble", "shown"));

    // Closing, it shrinks away whole with what it showed.
    ui->setSetting("need_bubble_style", std::string{"thought_cloud"});
    ui->update();
    CHECK(ui->elementHasClass("hud", "field-need-bubble", "shown"));
    placePartner(*ui, false);
    CHECK(ui->elementHasClass("hud", "field-need-bubble", "closing"));
    CHECK(sharedNeeds(*ui) == std::vector<std::string>{"toilet", "tired", "hunger"});
    ui->tick(input, 0.3);
    CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble", "shown"));
    CHECK_FALSE(ui->elementHasClass("hud", "field-need-bubble", "closing"));
  }
}

namespace {

// How many of its pictures the first need of the shared bubble shows over 45 of its frames.
std::size_t stepsPlayed(Ui& ui, input::InputState& input) {
  std::set<int> seen;
  for (int tick = 0; tick < 45 * 8; ++tick) {
    if (tick % 8 == 0) {
      ui.tick(input, 0.05);
    }
    if (ui.elementHasClass("hud", "field-need-bubble-icon-0", std::format("step-{}", tick % 8))) {
      seen.insert(tick % 8);
    }
  }
  return seen.size();
}

} // namespace

TEST_CASE("every need keeps moving in the shared bubble styles, in every skin") {
  // The original's pictures on its frames (bubble.c: renderConditionBubble), as the steps of
  // ui/hud/need_bubble.rcss: a need drawn as a still picture is the testers' report of 2026-12-23.
  for (const std::string_view skin : {"original", "ribbon", "pixel", "devvago", "modern"}) {
    CAPTURE(skin);
    PartnerHud hud{skin};
    auto& ui = hud.ui;
    auto& input = hud.input;
    for (int need = 0; need < 6; ++need) {
      CAPTURE(need);
      setFieldNeeds(*ui, need == 0, need == 1, need == 2, need == 3, need == 4, need == 5);
      CHECK(stepsPlayed(*ui, input) >= 2);
    }
    // Two needs at once move each at its own pace.
    setFieldUrgency(*ui, {1, 0, 0, 0, 0, 0});
    setFieldNeeds(*ui, true, false, true);
    CHECK(ui->elementHasClass("hud", "field-need-bubble-icon-0", "step-0"));
    CHECK(ui->elementHasClass("hud", "field-need-bubble-icon-1", "step-0"));
    ui->tick(input, 0.46);
    CHECK(ui->elementHasClass("hud", "field-need-bubble-icon-0", "step-4"));
    CHECK(ui->elementHasClass("hud", "field-need-bubble-icon-1", "step-2"));
  }
}

} // namespace dwe::ui::uitest
