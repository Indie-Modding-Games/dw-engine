#include <ActionMap.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <RecordingBackend.hpp>
#include <RunningRecording.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiTableBackend.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "ContractDesc.hpp"

namespace dwe::contract {
namespace {

constexpr double Tick = 1.0 / 60.0;
constexpr platform::GamepadId Pad = 1;

using Steps = std::vector<std::uint8_t>;

// The recording backend with the input and the choices it is given kept.
class Keeping {
public:
  static inline Steps steps;
  static inline std::vector<dwe_ui_event> events;
  static inline std::optional<std::uint32_t> menuScreen;
  static inline std::string folder;

  static void forget() {
    steps.clear();
    events.clear();
    menuScreen.reset();
    folder.clear();
  }

  static int entry(std::uint32_t abi, const dwe_ui_host* host, const dwe_ui_backend_api** out,
                   char* error, std::uint32_t cap) {
    constexpr auto Kept = [](dwe_ui_backend_api& api) {
      static const dwe_ui_frame_api Frame = [](dwe_ui_frame_api frame) {
        frame.event = &event;
        frame.tick = &tick;
        return frame;
      }(*api.frame);
      static const dwe_ui_screen_api Screens = [](dwe_ui_screen_api screens) {
        screens.set_menu_screen = &setMenuScreen;
        return screens;
      }(*api.screens);
      api.frame = &Frame;
      api.screens = &Screens;
      api.create = &create;
    };
    return ui_backend::changedRecording<Kept>(abi, host, out, error, cap);
  }

private:
  static int event(dwe_ui_backend* /*backend*/, const dwe_ui_event* made) {
    events.push_back(*made);
    return 0;
  }
  static void tick(dwe_ui_backend* /*backend*/, const std::uint8_t* made, std::uint32_t count,
                   std::uint32_t /*device*/, double /*seconds*/) {
    const std::span all{made, count};
    steps.assign(all.begin(), all.end());
  }
  static void setMenuScreen(dwe_ui_backend* /*backend*/, std::uint32_t screen) {
    menuScreen = screen;
  }
  static int create(const dwe_ui_host* host, const dwe_ui_create* config, dwe_ui_backend** out,
                    char* error, std::uint32_t cap) {
    folder.assign(config->pack_folder, config->pack_folder_len);
    return ui_backend::RecordingBackend::api().create(host, config, out, error, cap);
  }
};

// A UI on that backend, with the player's pad.
class Fixture {
public:
  explicit Fixture(ui::BackendPack pack = {}) : packs_{DWE_GAME_PACK} {
    Keeping::forget();
    auto made = ui::createUi(descOver(packs_.files()),
                             ui::tableBackend(&Keeping::entry, {}, std::move(pack)));
    REQUIRE_MESSAGE(made.has_value(), made.error().message);
    ui_ = std::move(*made);
    input_.handle(platform::GamepadConnected{
        .id = Pad, .family = platform::GamepadFamily::Generic, .name = "pad"});
  }

  [[nodiscard]] ui::Ui& ui() { return *ui_; }

  // The steps of the tick a button goes down on.
  Steps press(platform::GamepadButton button) {
    set(button, true);
    const Steps steps = tick();
    set(button, false);
    tick();
    return steps;
  }

  void set(platform::GamepadButton button, bool down) {
    input_.handle(platform::GamepadButtonChanged{.id = Pad, .button = button, .down = down});
  }

  void push(float down) {
    input_.handle(
        platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftY, .value = down});
  }

  Steps tick() {
    ui_->tick(input_, Tick);
    input_.endTick();
    return Keeping::steps;
  }

private:
  test_support::StandInBasePacks packs_;
  std::unique_ptr<ui::Ui> ui_;
  input::InputState input_{input::defaultActionMap()};
};

} // namespace

TEST_CASE("a backend without documents gets the menu steps of the player's input") {
  Fixture fixture;
  CHECK(fixture.tick().empty());
  CHECK(fixture.press(platform::GamepadButton::South) == Steps{DWE_UI_NAV_CONFIRM});
  CHECK(fixture.press(platform::GamepadButton::East) == Steps{DWE_UI_NAV_CANCEL});

  fixture.push(1.0F);
  CHECK(fixture.tick() == Steps{DWE_UI_NAV_DOWN});
  int repeats = 0;
  for (int held = 0; held < 60; ++held) {
    repeats += static_cast<int>(fixture.tick().size());
  }
  CHECK(repeats > 3);
  CHECK(repeats < 10);
}

TEST_CASE("start is the menu step while the game has no menu to open") {
  Fixture fixture;
  CHECK(fixture.press(platform::GamepadButton::Start) == Steps{DWE_UI_NAV_MENU});
  fixture.ui().setMenuDocument("pause_menu");
  CHECK(Keeping::menuScreen != DWE_UI_NO_SCREEN);
  CHECK(fixture.press(platform::GamepadButton::Start).empty());
  fixture.ui().setMenuDocument("");
  CHECK(Keeping::menuScreen == DWE_UI_NO_SCREEN);
  CHECK(fixture.press(platform::GamepadButton::Start) == Steps{DWE_UI_NAV_MENU});
}

TEST_CASE("every pointer event tells where the pointer is") {
  Fixture fixture;
  fixture.ui().handleEvent(platform::MouseMoved{.x = 40.6F, .y = 20.2F});
  fixture.ui().handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true});
  REQUIRE(Keeping::events.size() == 2);
  for (const dwe_ui_event& event : Keeping::events) {
    CHECK(event.x == 40);
    CHECK(event.y == 20);
  }
  CHECK(Keeping::events.back().type == DWE_UI_EV_POINTER_DOWN);
}

TEST_CASE("parts of a wheel step add up to whole ones") {
  Fixture fixture;
  int steps = 0;
  for (int turn = 0; turn < 8; ++turn) {
    fixture.ui().handleEvent(platform::MouseWheelMoved{.x = 0.0F, .y = -0.25F});
    steps += Keeping::events.back().dy;
  }
  CHECK(steps == -2);
}

TEST_CASE("a backend reads the UI of the pack that asked for it") {
  const Fixture own;
  CHECK(Keeping::folder == "ui");
  const Fixture packed{{.choice = "recording", .folder = "ui/addons/other"}};
  CHECK(Keeping::folder == "ui/addons/other");
}

TEST_CASE("a backend without documents scales by the window as the documents do") {
  Fixture fixture;
  fixture.ui().resize(1920, 1080);
  CHECK(fixture.ui().dpRatio() == doctest::Approx(1.5F));
  fixture.ui().resize(960, 720);
  CHECK(fixture.ui().dpRatio() == doctest::Approx(1.0F));
}

} // namespace dwe::contract
