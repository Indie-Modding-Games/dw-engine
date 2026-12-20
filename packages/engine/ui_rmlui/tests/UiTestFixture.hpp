#pragma once

// What the tests of the UI's own documents share: the packs in memory, a UI over them and the
// input that drives it.

#include <ActionMap.hpp>
#include <FileSystem.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <LogRing.hpp>
#include <PlatformEvents.hpp>
#include <RmlUiBackend.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game_pack_fixture.hpp"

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

// The packs a test builds in memory, with its own files in the tests pack and a mod's in the mod
// pack.
struct PackFiles {
  MemoryFileSystem memory;
  std::unique_ptr<VirtualFileSystem> files;

  explicit PackFiles(const MemoryFileSystem& start) : memory{start} {}

  void add(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/tests"} / path, text);
  }

  void addToMod(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/mod"} / path, text);
  }

  // Mounts the packs; call after adding the tests' files, because mounting lists them.
  VirtualFileSystem& mountAt(std::span<const assets::PackLocation> locations) {
    auto mounted = VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<VirtualFileSystem>(std::move(*mounted));
    return *files;
  }
};

// The team pack from the source tree, a stand-in for the base pack it depends on, a pack for the
// tests' own documents in the base layer, all three the engine's own (only the engine's own packs
// of its layers run their documents' Lua), a mod from a mods folder in the layer it declares, and,
// once a test adds to it, a dev pack: all in memory so a test can edit a file.
struct Content : PackFiles {
  bool hasDevPack = false;

  explicit Content(std::string_view modLayer = "mods") : PackFiles{fixture::teamPack()} {
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    // Above the team pack, so the tests' files override its own.
    memory.addFile("packs/tests/pack.yaml",
                   "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
    memory.addFile("packs/mod/pack.yaml",
                   std::format("id: mod\nversion: 0.1.0\nlayer: {}\npriority: 0\n", modLayer));
    memory.addFile("packs/dev/pack.yaml", "id: dev\nversion: 0.1.0\nlayer: base\npriority: 0\n");
  }

  // White stand-ins for the drawings the original skin draws its sprites from, and for the map
  // texture of its title.
  void addOriginalArt() {
    for (const fixture::ArtStandIn& art : fixture::OriginalArt) {
      memory.addFile(std::filesystem::path{"packs/base"} / art.path,
                     fixture::whitePng(art.width, art.height));
    }
    memory.addFile("packs/base/map/trai00/texture4/001.png", fixture::whitePng(256, 256));
  }

  void addToDev(std::string_view path, std::string_view text) {
    memory.addFile(std::filesystem::path{"packs/dev"} / path, text);
    hasDevPack = true;
  }

  VirtualFileSystem& mount() {
    const auto location = [this](std::string_view root, assets::PackOrigin origin,
                                 bool fillsGaps = false) {
      return assets::PackLocation{.fileSystem = &memory,
                                  .root = std::string{root},
                                  .fillsGaps = fillsGaps,
                                  .origin = origin};
    };
    std::vector<assets::PackLocation> locations{
        location("packs/base", assets::PackOrigin::Engine),
        location("packs/game", assets::PackOrigin::Engine),
        location(fixture::ClassicUiRoot, assets::PackOrigin::Engine),
        location("packs/tests", assets::PackOrigin::Engine),
        location("packs/mod", assets::PackOrigin::Mod)};
    if (hasDevPack) {
      locations.push_back(location("packs/dev", assets::PackOrigin::Engine, true));
    }
    return mountAt(locations);
  }
};

// A clock the tests move by hand.
struct FakeClock {
  double now = 0.0;
};

// The UI the tests make: a 1280x720 window.
inline UiDesc testUiDesc(const VirtualFileSystem& files) {
  return UiDesc{.files = &files,
                .width = 1280,
                .height = 720,
                .clock = {},
                .cursor = {},
                .engineCode = fixture::engineCode()};
}

inline std::unique_ptr<Ui> createUi(const UiDesc& desc, const script::ScriptLimits& limits = {}) {
  auto ui = ui::createUi(desc, RmlUiBackend::entry(limits));
  REQUIRE_MESSAGE(ui.has_value(), ui.error().message);
  return std::move(*ui);
}

inline void followClock(UiDesc& desc, const FakeClock& clock) {
  desc.clock = [&clock] { return clock.now; };
}

inline std::unique_ptr<Ui> createUi(const VirtualFileSystem& files, FakeClock* clock = nullptr,
                                    bool hotReload = false,
                                    const script::ScriptLimits& limits = {}) {
  UiDesc desc = testUiDesc(files);
  desc.hotReload = hotReload;
  if (clock != nullptr) {
    followClock(desc, *clock);
  }
  return createUi(desc, limits);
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

// Where an element's centre is drawn; the element must be there.
inline Ui::Point centerOf(const Ui& ui, std::string_view document, std::string_view element) {
  const auto found = ui.elementCenter(document, element);
  REQUIRE_MESSAGE(found.has_value(), element);
  return found.value_or(Ui::Point{});
}

inline void moveTo(Ui& ui, Ui::Point at) {
  ui.handleEvent(platform::MouseMoved{.x = at.x, .y = at.y});
}

// Presses or lets go of the left button; whether the UI took it.
inline bool leftButton(Ui& ui, bool down) {
  return ui.handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = down});
}

// Moves the pointer to an element and clicks it, as the platform reports it. Returns whether the UI
// took the click.
inline bool click(Ui& ui, input::InputState& input, std::string_view document,
                  std::string_view element) {
  const Ui::Point center = centerOf(ui, document, element);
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
  UiDesc desc = testUiDesc(files);
  desc.texts = &texts;
  return createUi(desc);
}

inline localization::Catalog catalogIn(const VirtualFileSystem& files, std::string_view language) {
  auto catalog = localization::Catalog::load(files, language);
  REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
  return std::move(*catalog);
}

// Loads each document by its name, from ui/<name>/document.
inline void loadDocuments(Ui& ui, std::initializer_list<std::string_view> names) {
  for (const std::string_view name : names) {
    REQUIRE(ui.loadDocument(name, idOf(std::format("ui/{}/document", name))));
  }
}

inline void addTestDocument(PackFiles& packs) {
  packs.add("ui/test/document.rml", TestDocument);
  packs.add("ui/test/logic.lua", TestLogic);
}

// A UI with the minimal document loaded as "test"; with a clock, one that reloads edited files.
inline std::unique_ptr<Ui> testDocumentUi(Content& content, FakeClock* clock = nullptr) {
  addTestDocument(content);
  auto ui = createUi(content.mount(), clock, clock != nullptr);
  loadDocuments(*ui, {"test"});
  return ui;
}
// A UI with the HUD shown, in a skin when one is named.
inline std::unique_ptr<Ui> hudUi(Content& content, std::string_view skin = {}) {
  auto ui = createUi(content.mount());
  loadDocuments(*ui, {"hud"});
  if (!skin.empty()) {
    ui->setSetting("ui_skin", std::string{skin});
  }
  ui->show("hud");
  return ui;
}
// Shows a document modal and clicks one of its elements; the commands the click sent.
inline std::vector<std::string> commandsOfClick(Ui& ui, std::string_view document,
                                                std::string_view element) {
  input::InputState input{input::defaultActionMap()};
  ui.show(document, true);
  frame(ui, input);
  CHECK(click(ui, input, document, element));
  return commandNames(ui);
}
} // namespace dwe::ui::uitest
