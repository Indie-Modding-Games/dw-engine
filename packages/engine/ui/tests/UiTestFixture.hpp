#pragma once

// What the tests of the UI's own documents share: the packs in memory, a UI over them and the
// input that drives it.

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log_ring.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "source_files.hpp"

namespace dwe::ui::uitest {

using assets::MemoryFileSystem;
using assets::VirtualFileSystem;
using platform::GamepadButton;

inline constexpr double Tick = 1.0 / 60.0;
inline constexpr platform::GamepadId Pad = 3;

inline assets::AssetId idOf(std::string_view text) {
  auto id = assets::AssetId::parse(text);
  REQUIRE(id.has_value());
  return *id;
}

// The team pack from the source tree, a stand-in for the base pack it depends on, a pack for the
// tests' own documents in the base layer, all three the engine's own (only the engine's own packs
// of its layers run their documents' Lua), a mod from a mods folder in the layer it declares, and,
// once a test adds to it, a dev pack: all in memory so a test can edit a file.
struct Content {
  MemoryFileSystem memory;
  std::unique_ptr<VirtualFileSystem> files;
  bool hasDevPack = false;

  explicit Content(std::string_view modLayer = "mods")
      : memory{fixture::sourceFolder(DWE_GAME_PACK, "packs/game")} {
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    // Above the team pack, so the tests' files override its own.
    memory.addFile("packs/tests/pack.yaml",
                   "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
    memory.addFile("packs/mod/pack.yaml",
                   std::format("id: mod\nversion: 0.1.0\nlayer: {}\npriority: 0\n", modLayer));
    memory.addFile("packs/dev/pack.yaml", "id: dev\nversion: 0.1.0\nlayer: base\npriority: 0\n");
  }

  void add(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/tests"} / path, text);
  }

  void addToMod(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/mod"} / path, text);
  }

  // White stand-ins, of the disc's sizes, for the images dwx extracts that the original skin draws
  // its sprites from: the skin is offered only when the packs have them.
  void addOriginalArt() {
    for (const auto& [path, width, height] :
         {std::tuple{"texture/etcdat/system_w.png", 256U, 128U},
          std::tuple{"texture/etcdat/fi_info.png", 256U, 64U},
          std::tuple{"texture/etcdat/sboy.png", 256U, 256U},
          std::tuple{"texture/etcdat/bi_in.png", 256U, 64U},
          std::tuple{"texture/etcdat/feel_ef.png", 256U, 64U},
          std::tuple{"texture/etcdat/btlcomnd.png", 256U, 64U},
          std::tuple{"texture/etcna/title2.png", 320U, 240U},
          std::tuple{"texture/etcna/title256.png", 320U, 256U},
          std::tuple{"texture/stddat/time.png", 66U, 29U},
          std::tuple{"texture/stddat/stdtim/002.png", 256U, 120U},
          std::tuple{"texture/stddat/stdtim/003.png", 256U, 256U},
          std::tuple{"texture/stddat/taisen1.png", 256U, 256U},
          std::tuple{"texture/stddat/taisen2.png", 128U, 144U},
          std::tuple{"texture/stddat/16taisen.png", 256U, 256U},
          std::tuple{"map/trai00/texture4/001.png", 256U, 256U}}) {
      assets::Image white{.width = width, .height = height, .pixels = {}};
      white.pixels.assign(std::size_t{width} * height * 4, std::byte{0xFF});
      auto png = assets::encodePng(white);
      REQUIRE(png.has_value());
      memory.addFile(std::filesystem::path{"packs/base"} / path, *png);
    }
  }

  void addToDev(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/dev"} / path, text);
    hasDevPack = true;
  }

  // Mounts the packs; call after adding the tests' files, because mounting lists them.
  VirtualFileSystem& mount() {
    const auto location = [this](std::string_view root, assets::PackOrigin origin,
                                 bool fillsGaps = false) {
      return assets::PackLocation{.fileSystem = &memory,
                                  .root = std::string{root},
                                  .fillsGaps = fillsGaps,
                                  .origin = origin};
    };
    std::vector<assets::PackLocation> locations{location("packs/base", assets::PackOrigin::Engine),
                                                location("packs/game", assets::PackOrigin::Engine),
                                                location("packs/tests", assets::PackOrigin::Engine),
                                                location("packs/mod", assets::PackOrigin::Mod)};
    if (hasDevPack) {
      locations.push_back(location("packs/dev", assets::PackOrigin::Engine, true));
    }
    auto mounted = VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<VirtualFileSystem>(std::move(*mounted));
    return *files;
  }
};

// A clock the tests move by hand.
struct FakeClock {
  double now = 0.0;
};

inline std::unique_ptr<Ui> createUi(const VirtualFileSystem& files, FakeClock* clock = nullptr,
                                    bool hotReload = false,
                                    const script::ScriptLimits& limits = {}) {
  UiDesc desc{.files = &files,
              .width = 1280,
              .height = 720,
              .hotReload = hotReload,
              .clock = {},
              .scripts = limits,
              .cursor = {}};
  if (clock != nullptr) {
    desc.clock = [clock] { return clock->now; };
  }
  auto ui = Ui::create(desc);
  REQUIRE_MESSAGE(ui.has_value(), ui.error().message);
  return std::move(*ui);
}

// Puts on a skin the way the game does: the switch, then its mirror for the scripts
// (apps/game/src/ui_skin_setting.cpp). The layout options come from the skin itself.
inline void useSkin(Ui& ui, std::string_view skin) {
  const auto switched = ui.setSkin(skin);
  REQUIRE_MESSAGE(switched.has_value(), switched.error().message);
  ui.setSetting("ui_skin", std::string{skin});
}

// A frame: a logic tick with whatever the input holds, then layout.
inline void frame(Ui& ui, input::InputState& input) {
  ui.tick(input, Tick);
  input.endTick();
  ui.update();
}

inline void press(Ui& ui, input::InputState& input, platform::KeyCode key) {
  input.handle(platform::KeyChanged{.key = key, .down = true, .repeat = false});
  frame(ui, input);
  input.handle(platform::KeyChanged{.key = key, .down = false, .repeat = false});
  frame(ui, input);
}

inline void press(Ui& ui, input::InputState& input, GamepadButton button) {
  input.handle(platform::GamepadButtonChanged{.id = Pad, .button = button, .down = true});
  frame(ui, input);
  input.handle(platform::GamepadButtonChanged{.id = Pad, .button = button, .down = false});
  frame(ui, input);
}

// Moves the pointer to an element and clicks it, as the platform reports it. Returns whether the UI
// took the click.
inline bool click(Ui& ui, input::InputState& input, std::string_view document,
                  std::string_view element) {
  const auto found = ui.elementCenter(document, element);
  REQUIRE_MESSAGE(found.has_value(), element);
  const Ui::Point center = found.value_or(Ui::Point{});
  const platform::Event move = platform::MouseMoved{.x = center.x, .y = center.y};
  const platform::Event down =
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true};
  const platform::Event up =
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false};
  bool taken = true;
  for (const platform::Event& event : {move, down, up}) {
    const bool took = ui.handleEvent(event);
    if (!std::holds_alternative<platform::MouseMoved>(event)) {
      taken = taken && took;
    }
    if (!took) {
      input.handle(event);
    }
  }
  frame(ui, input);
  return taken;
}

inline std::vector<std::string> commandNames(Ui& ui) {
  std::vector<std::string> names;
  for (const UiCommand& command : ui.takeCommands()) {
    names.push_back(command.name);
  }
  return names;
}

// A minimal document: a button that sends a command and a label its script fills.
inline constexpr std::string_view TestDocument = R"rml(<rml>
<head>
	<link type="text/rcss" href="/ui/common/base.rcss"/>
	<script src="logic.lua"></script>
	<script>shown = 0</script>
</head>
<body>
	<p id="label">before</p>
	<button id="first" autofocus="autofocus" onclick="ui.send('pressed', element.id)">One</button>
	<button id="second" onclick="ui.send('pressed', element.id)">Two</button>
</body>
</rml>)rml";

inline constexpr std::string_view TestLogic = R"lua(
function on_show(document)
	shown = shown + 1
	document:get("label"):set_text("shown " .. shown .. " <&>")
end
function greet(name)
	ui.send("greeted", name)
end
)lua";

// The lines written to the log since it was made.
class LogLines {
public:
  [[nodiscard]] std::size_t count(std::string_view text) const {
    return static_cast<std::size_t>(std::ranges::count_if(
        tail_->lines(), [text](const std::string& line) { return line.contains(text); }));
  }

private:
  static constexpr std::size_t Kept = 4096;
  std::shared_ptr<core::LogRing> tail_ = core::keepLogTail(Kept);
};

// A document a mod brings: a script from the game's layers, one of its own, inline Lua and an event
// attribute.
inline constexpr std::string_view ModDocument = R"rml(<rml>
<head>
	<link type="text/rcss" href="/ui/common/base.rcss"/>
	<script src="/ui/test/logic.lua"></script>
	<script src="own.lua"></script>
	<script>ui.send('inline')</script>
</head>
<body>
	<p id="label">before</p>
	<button id="first" autofocus="autofocus" onclick="ui.send('pressed', element.id)">One</button>
</body>
</rml>)rml";

// A template of the game, its override by a mod (with Lua in an event attribute), and a game
// document that uses it.
inline constexpr std::string_view FrameTemplate = R"rml(<template name="frame" content="content">
<head><link type="text/rcss" href="/ui/common/base.rcss"/></head>
<body><button id="framed" onclick="ui.send('game')">Framed</button><div id="content"/></body>
</template>)rml";

inline constexpr std::string_view ModFrameTemplate = R"rml(<template name="frame" content="content">
<head><link type="text/rcss" href="/ui/common/base.rcss"/></head>
<body><button id="framed" onclick="ui.send('hijacked')">Framed</button><div id="content"/></body>
</template>)rml";

inline constexpr std::string_view FramedDocument = R"rml(<rml>
<head>
	<link type="text/template" href="/ui/tpl/frame.rml"/>
	<script>ui.send('inline')</script>
</head>
<body template="frame"><p>inside</p></body>
</rml>)rml";

inline void bumpFieldRevision(Ui& ui) {
  const UiValue current = ui.setting("hud.revision");
  const double* count = std::get_if<double>(&current);
  ui.setSetting("hud.revision", (count == nullptr ? 0.0 : *count) + 1.0);
  ui.update();
}

// A UI that shows the texts of a catalog, as the game creates it.
inline std::unique_ptr<Ui> createUi(const VirtualFileSystem& files,
                                    const localization::Catalog& texts) {
  auto ui = Ui::create(UiDesc{.files = &files,
                              .texts = &texts,
                              .width = 1280,
                              .height = 720,
                              .clock = {},
                              .scripts = {},
                              .cursor = {}});
  REQUIRE_MESSAGE(ui.has_value(), ui.error().message);
  return std::move(*ui);
}

inline localization::Catalog catalogIn(const VirtualFileSystem& files, std::string_view language) {
  auto catalog = localization::Catalog::load(files, language);
  REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
  return std::move(*catalog);
}

} // namespace dwe::ui::uitest
