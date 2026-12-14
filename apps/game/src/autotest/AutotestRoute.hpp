#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <GameSession.hpp>
#include <PlatformEvents.hpp>
#include <PlatformWindow.hpp>
#include <RenderFrameCompare.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

// A scripted run of the game (`dwe-game --autotest <route.yaml>`,
// apps/docs/guides/vertical-slice.md): the steps of a route drive the real game through the same
// events a player makes.

enum class AutotestDevice : std::uint8_t { Keyboard, Gamepad, Mouse };

// What a wait step waits for; every condition given must hold.
struct AutotestCondition {
  std::optional<std::string> map;
  std::optional<float> partnerWithin;
  std::optional<glm::vec2> playerNear;
  float playerRadius = 100.0F;
  std::optional<bool> menuOpen;
  // A document of the UI shown or hidden (shown: battle, hidden: battle).
  std::optional<std::string> shown;
  std::optional<std::string> hidden;
  // A map change under way that shows this map's name (its id): the only condition checked during a
  // map change.
  std::optional<std::string> mapNameShown;
  // A condition of the partner, by the status page's key (partner_has:
  // partner_menu.condition.sleepy).
  std::optional<std::string> partnerHas;
  // A setting with this value (setting: {battle.phase: end}), as expect_setting reads it.
  std::optional<std::pair<std::string, std::string>> setting;
  // The model the partner is drawn with (partner_model: digimon/species_b/model), as
  // SpeciesModels::partnerModel gives it.
  std::optional<std::string> partnerModel;
};

// walk_to: {trigger | point, radius, walk, stop_on_*, encounters}.
struct AutotestWalk {
  std::optional<std::int32_t> trigger;
  float radius = 60.0F;
  bool walk = false;
  // Done when the trigger's warp starts the map change, without waiting for the new map.
  bool stopOnWarp = false;
  // Done when a story script takes hold of the player on the way (a step cell's scene, or a
  // tournament's board or match), with the scene left running for the next steps.
  bool stopOnScene = false;
  // Done when the story lock keeps the trigger's exit closed and its notice shows.
  bool stopOnClosed = false;
  // An encounter on the way (a script holds the player, or a fight) is waited out.
  bool encounters = false;
  // `encounters: win`: the encounter's fight ends with the enemies beaten (the battle_win command)
  // once it starts, so a route's partner never loses on the way.
  bool winEncounters = false;
};

// wait: {seconds, ticks, conditions, confirm, answer, win_after}.
struct AutotestWait {
  double seconds = 0.0;
  // While it waits, the story's textbox pages and a fight's end box are confirmed, and a fight
  // plays out on its own (a long scene played through).
  bool confirm = false;
  // With confirm and `answer: true`: a selection is answered too, with the entry its cursor is on
  // (a long run of the same choice, such as a shop job's customers).
  bool answer = false;
  // With confirm: a fight on screen for this many seconds is ended with battle_win(""), as the
  // debug command does (a route that checks a path, not the fight).
  std::optional<double> winAfter;
};

// expect_range: the bounds, ends included.
struct AutotestRange {
  double low = 0.0;
  double high = 0.0;
};

struct AutotestStep {
  enum class Kind : std::uint8_t {
    Wait,          // wait: {seconds} or conditions, with a timeout
    WalkTo,        // walk_to: {trigger | point, radius, walk}: walk there with the device
    Menu,          // menu: open | close, with the device
    MenuSelect,    // menu_select: <element id>: focus and activate an entry of the menu
    ExpectSetting, // expect_setting: {name: value}: a setting the game publishes to the UI
    Screenshot,    // screenshot: <name>
    Resize,        // resize: [width, height]
    Fullscreen,    // fullscreen: true | false
    Press, // press: <control>, release: <control>, tap: <control> (key or gamepad button names)
    Release,
    Tap,
    Axis,     // axis: {axis, value}: a stick or trigger of the virtual gamepad
    Click,    // click: [x, z]: a mouse click on a ground point; click: {element: <document>#<id>}
              // on the centre of a UI element; click: {window: [x, y]} on a window pixel
    Script,   // script: <lua>: runs a line of the game's scripts, as the console does (battle("0"))
    Remember, // remember: <name>: keeps a setting's value for a later expect_change
    ExpectChange, // expect_change: {name: up | down | changed}: the setting moved from the
                  // remembered value
    ScriptIf, // script_if: {script, and wait's conditions}: runs the script only if they all hold
    Hold,     // hold: {keys: [<key>...], ticks}: exactly these keys held for that many logic
              // ticks; back-to-back hold steps follow each other tick for tick (feedTick)
    When,     // when: {wait's conditions, steps}: its steps (the ones after it) run only if the
              // conditions all hold now
    ExpectTextFits, // expect_text_fits: <document> | all: every text the player sees in it fits its
                    // box (Ui::overflowingTexts); a text that does not fails the route at its end
    ExpectClear,    // expect_clear: <document>: nothing the player sees in it lies over what
                    // another shown document draws (Ui::drawnRects); <document>#<element>: that
                    // element is shown and lies over nothing else (Ui::drawnRectsAround)
    Hover,          // hover: as click's element and window forms, the pointer moved there
    ExpectRange,    // expect_range: {name: [low, high]}: a setting's number lies in the range
    RememberFrame,  // remember_frame: <name>: keeps the next frame for a later expect_frame
    ExpectFrame,    // expect_frame: {like: <name>, layout, detail}: a frame passes for the
                    // remembered one (render::framesAlike) before the timeout
    Show,           // show: <document>: shows a UI document that has no way in on this platform
  };
  Kind kind = Kind::Wait;
  render::FrameLimits frameLimits;
  std::string text; // what the step is about: a control, an element, a name, a setting's value
  std::string name; // a setting's name
  // wait: logic ticks to wait, besides the seconds (game time, which a slow frame drops); hold: the
  // ticks the keys are held.
  std::uint64_t ticks = 0;
  double timeout = 10.0;
  AutotestCondition until;
  // walk_to's point, a click's ground point, or with `windowPoint` a click's or hover's window
  // pixel (`text` names a UI element instead when it is set).
  std::optional<glm::vec2> point;
  bool windowPoint = false;
  AutotestWalk walkTo;
  AutotestWait wait;
  bool flag = false; // menu open, fullscreen on
  // when: how many of the steps after it are its own, skipped when its conditions do not hold.
  std::size_t block = 0;
  platform::PixelSize size{.width = 0, .height = 0};
  float value = 0.0F;
  AutotestRange range;
  std::optional<AutotestDevice> device;
  // hold: the keys held, by name (keyNamed).
  std::vector<std::string> keys;
};

// How a route starts the game, which the game reads before the steps run.
struct AutotestStart {
  // Whether the route starts at the main menu; without it the game goes straight to the field.
  bool mainMenu = false;
  // Whether it starts at the screen before the main menu, where the original look says "Press
  // Start" (boot_screen); the game itself always shows it.
  bool bootScreen = false;
  // Whether that screen comes after the language box, as the game shows it (language_first).
  bool languageFirst = false;
  // Whether the skin picker comes before that screen, after the language box when there is one, as
  // on each boot of the game (skin_first).
  bool skinFirst = false;
  // Whether a new game from the main menu shows its rules screen (ui/new_game_rules) for the route
  // to answer (new_game_rules); otherwise it starts with the command line's ruleset.
  bool newGameRules = false;
  // Whether a new game of a mode that offers it shows the randomizer's setup (new_game_randomizer)
  // after its rules; otherwise it starts as no randomized run.
  bool newGameRandomizer = false;
  // Whether a new game from the main menu asks the opening's questions and the names first
  // (new_game_scene), as without a route; otherwise it starts without them.
  bool newGameScene = false;
  // What walks the player (walk_control: keys, mouse; walk_control.hpp): the mouse for a mouse
  // route, the keys otherwise. With the keys, a click on the ground (click: [x, z]) gives the walk
  // order itself, as a shortcut of the route like place().
  std::optional<bool> walksWithMouse;
  // How a new game starts (new_game); without it, on the seeded chain (a free field), so only
  // routes through the opening say original.
  std::optional<session::NewGameChain> newGameChain;
  // The names a new game starts with (names: {player, partner}), as if the opening's naming box had
  // asked for them; an autotest skips that box, so without it the names stay unset.
  std::optional<session::NewGameChoice> names;
  // A save file to start from (load_save: <path>, relative to the route), as a bug report's route
  // does: the game loads it instead of starting a new game, and the field opens where it was saved.
  std::optional<std::filesystem::path> loadSave;
  // The player's settings the run starts with (settings: <path to a settings.yaml>, relative to
  // the route), read and never written; without it the run plays with the defaults.
  std::optional<std::filesystem::path> settings;
  // Whether the game's movies play as without a route (movies: true), for a route that sees the
  // ending through to its credits; without it, a moment's movie counts as played at once.
  bool movies = false;
};

struct AutotestRoute {
  std::string name;
  AutotestDevice device = AutotestDevice::Keyboard;
  // The family of the virtual gamepad, for gamepad routes.
  platform::GamepadFamily gamepadFamily = platform::GamepadFamily::Xbox;
  double timeout = 600.0;
  AutotestStart start;
  // Whether each screenshot also checks that every text the player sees fits its box (text_fit:
  // true), as expect_text_fits: all at that moment, for a route made for something else.
  bool textFit = false;
  std::vector<AutotestStep> steps;
};

// Whether the mouse walks the player: as walk_control says, or for a mouse route.
[[nodiscard]] inline bool autotestWalksWithMouse(const AutotestStart& start,
                                                 AutotestDevice device) {
  return start.walksWithMouse.value_or(device == AutotestDevice::Mouse);
}

// Reads a route (the format is in apps/docs/guides/vertical-slice.md). Errors name the line and
// column.
core::Result<AutotestRoute> parseAutotestRoute(std::string_view yaml);

// The steps' names in routes, as AutotestStep::Kind lists them.
[[nodiscard]] std::string_view autotestStepName(AutotestStep::Kind kind);
// Whether a name is a step's (--skip-steps checks its names with it).
[[nodiscard]] bool isAutotestStepName(std::string_view name);
[[nodiscard]] std::string_view autotestDeviceName(AutotestDevice device);

} // namespace dwe::app
