#include "UiDemo.hpp"

#include <ActionMap.hpp>
#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <CoreCollisionTriggers.hpp>
#include <CoreLog.hpp>
#include <FixedStep.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <OptionId.hpp>
#include <Platform.hpp>
#include <PlatformLocale.hpp>
#include <PlatformWindow.hpp>
#include <RaiseTable.hpp>
#include <RenderMapScene.hpp>
#include <Renderer.hpp>
#include <RhiDevice.hpp>
#include <ScriptAnswers.hpp>
#include <ScriptEngineCode.hpp>
#include <Ui.hpp>
#include <UiLook.hpp>
#include <UiMinimap.hpp>
#include <UiRenderer.hpp>

#include <dwe_ui_contract.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "GamepadScript.hpp"
#include "MinimapMarks.hpp"
#include "MinimapPicture.hpp"
#include "MinimapWalkers.hpp"
#include "UiDemoContent.hpp"
#include "UiDemoFixtures.hpp"
#include "UiDemoMenu.hpp"
#include "UiDemoOptions.hpp"
#include "common.hpp"
#include "core/ui/ScreenAliases.hpp"
#include "core/ui/SkinCursor.hpp"
#include "core/ui/UiBackends.hpp"
#include "medal_sheet.hpp"
#include "menu_portraits.hpp"
#include "partner_portrait.hpp"
#include "player_chart.hpp"
#include "present/PlayerSpecies.hpp"

namespace dwe::app {
namespace {

int failed(std::string_view prefix, const core::Error& error) {
  core::logError("{}{}", prefix, error.message);
  return EXIT_FAILURE;
}

core::Result<std::unique_ptr<PartnerPortrait>>
boundPortrait(render::Renderer& renderer, ui::UiRenderer& uiRenderer, std::string_view texture) {
  auto portrait = PartnerPortrait::create(renderer);
  if (!portrait) {
    return portrait;
  }
  if (auto bound = uiRenderer.bindTexture(std::string{texture}, (*portrait)->figure().texture());
      !bound) {
    return std::unexpected{bound.error()};
  }
  return portrait;
}

void loadPlayerPortrait(PartnerPortrait& portrait, const assets::VirtualFileSystem& files) {
  auto raise = assets::loadRaiseTable(files, *assets::AssetId::parse("data/raise"));
  const std::optional<std::string> species = playerSpecies(files);
  const auto* placement = raise && species ? raise->find(*species) : nullptr;
  if (placement == nullptr) {
    core::logWarning("Player portrait: missing player placement in raise table");
    return;
  }
  if (auto loaded = portrait.load(files, *species, *placement); !loaded) {
    core::logWarning("Player portrait: {}", loaded.error().message);
  }
}

core::Result<std::unique_ptr<ui::Ui>> createDemoUi(platform::Platform& platform,
                                                   const assets::VirtualFileSystem& files,
                                                   ui::UiRenderer& uiRenderer,
                                                   const localization::Catalog& texts,
                                                   platform::PixelSize size) {
  return ui::createUi(
      {
          .files = &files,
          .renderer = &uiRenderer,
          .texts = &texts,
          .width = size.width,
          .height = size.height,
          .scale = 1.0F,
          .hotReload = true,
          .clock = [&platform] { return platform.nowSeconds(); },
          .cursor = skinCursor(platform, "ui demo skin cursor"),
          .engineCode = {.scripts = &script::checkEngineScript,
                         .documents = &script::checkEngineDocument},
          .contract = &dwe_ui_contract_table,
          .screenAliases = ScreenAliases,
          .answers = &ui_answers::scriptAnswers,
      },
      ui::chooseBackend(app::linkedUiBackends(), {}));
}

core::Result<void> loadDocuments(ui::Ui& ui, const UiDemoOptions& options) {
  if (options.uiSkin) {
    if (auto changed = ui.setSkin(*options.uiSkin); !changed) {
      return changed;
    }
  }
  ui.setSetting(ui::UiSkinSetting, std::string{ui.skin()});
  if (options.textFont) {
    ui.setTextFont(*options.textFont);
    ui.setSetting(ui::TextFontSetting, std::string{ui::textFontName(*options.textFont)});
  }
  for (const auto& [name, id] :
       {std::pair{"hud", "ui/hud/document"}, std::pair{"pause_menu", "ui/pause_menu/document"},
        std::pair{"partner_menu", "ui/partner_menu/document"}}) {
    auto asset = assets::AssetId::parse(id);
    if (!asset) {
      return std::unexpected{asset.error()};
    }
    if (auto loaded = ui.loadDocument(name, *asset); !loaded) {
      return loaded;
    }
  }
  return {};
}

// The menus' made-up state; false when a chart file asked for cannot be read (logged).
bool setFixtures(ui::Ui& ui, const UiDemoOptions& options, const assets::VirtualFileSystem& files,
                 const DemoDisplaySettings& settings, const screens::PartnerStatusView& status) {
  setPlayerFixture(ui);
  loadPlayerChart(ui, files);
  loadPlayerMedalsAndCards(ui, files);
  if (options.chart && !loadChartFixture(ui, files, *options.chart, options.chartAllRaised)) {
    return false;
  }
  if (options.chartDetail && !loadChartDetailFixture(ui, *options.chartDetail)) {
    return false;
  }
  setMenuFixture(ui, settings, options.fishing);
  for (const auto& setting : screens::settingsOf(status)) {
    ui.setSetting(setting.name, setting.value);
  }
  ui.setSetting(screens::PartnerRevisionSetting, 1.0);
  publishEmptyBag(ui);
  return true;
}

void showMenus(ui::Ui& ui, bool player) {
  ui.setMenuDocument("pause_menu");
  if (player) {
    ui.setSetting("pause_menu.preview_player", true);
    ui.show("pause_menu", true);
    core::logInfo("ui demo: isolated Player profile CODEX, level 0, Bits 0, time 7:42");
  }
  ui.show("hud");
}

// The preview's own bag and technique editor (--bag-slots), none without it.
struct DemoMenus {
  std::optional<DemoBag> bag;
  std::optional<DemoTechniques> techniques;
};

// The documents and the made-up state of the menus; none when something asked for cannot be had
// (logged).
std::optional<DemoMenus> prepareMenus(ui::Ui& ui, const UiDemoOptions& options,
                                      const assets::VirtualFileSystem& files,
                                      const DemoDisplaySettings& settings,
                                      PartnerPortrait& portrait) {
  if (auto loaded = loadDocuments(ui, options); !loaded) {
    failed("ui demo: ", loaded.error());
    return std::nullopt;
  }
  const screens::PartnerStatusView status = partnerStatusFixture();
  if (!setFixtures(ui, options, files, settings, status)) {
    return std::nullopt;
  }
  DemoMenus menus;
  if (options.bagSlots != 0) {
    auto bag = makeDemoBag(files, options.bagSlots);
    if (!bag) {
      failed("ui demo bag: ", bag.error());
      return std::nullopt;
    }
    menus.bag.emplace(std::move(*bag));
    menus.bag->publish(ui);
    core::logInfo("ui demo: populated {} isolated bag slots; Use effects are not simulated",
                  options.bagSlots);
  }
  showMenus(ui, options.player);
  if (options.bagSlots != 0) {
    menus.techniques = makeDemoTechniques(files, status, portrait, ui);
  }
  return menus;
}

// The map's minimap as the game shows it, with every way out known.
void showDemoMinimap(ui::Ui& ui, const assets::VirtualFileSystem& files, const LoadedMap& map) {
  ui::MinimapGrid grid = ui::minimapGridOf(map.document);
  if (const auto scene = render::loadMapSceneData(files, map.document.id)) {
    grid.picture = minimapPictureOf(scene->smallPicture, map.document, grid);
  }
  ui.setMinimap(grid, map.nameKey);
  const DoorTarget targetOf = [&](std::int32_t trigger) -> std::optional<std::string> {
    const assets::MapWarp* warp = map.document.warp(trigger - core::collision::FirstWarpTrigger);
    return warp != nullptr ? warp->targetMapId : std::nullopt;
  };
  ui.setMinimapMarks(doorMarks(
      minimapDoors(map.document.collision, targetOf, [](std::string_view) { return true; })));
}

struct DemoParts {
  platform::Platform& platform;
  platform::Window& window;
  render::Renderer& renderer;
  ui::UiRenderer& uiRenderer;
  ui::Ui& ui;
  PartnerPortrait& portrait;
  PartnerPortrait& playerPortrait;
  MinimapWalkers& walkers;
  GamepadScript* gamepadScript;
  DemoDisplaySettings& settings;
  DemoBag* bag;
  DemoTechniques* techniques;
};

// What the loop logs when it changes: the focused entry and the menu's page.
struct DemoLogged {
  std::string focused;
  std::string page;
};

bool pollEvents(DemoParts& parts, input::InputState& input, std::vector<platform::Event>& events) {
  bool running = true;
  events.clear();
  parts.platform.pollEvents(events);
  for (const platform::Event& event : events) {
    if (std::holds_alternative<platform::QuitRequested>(event)) {
      running = false;
    }
    if (!parts.ui.handleEvent(event)) {
      input.handle(event);
    }
  }
  return running;
}

void runDemoTicks(DemoParts& parts, input::InputState& input, int ticks) {
  for (int tick = 0; tick < ticks; ++tick) {
    parts.ui.tick(input, TickSeconds);
    if (!parts.ui.isVisible("pause_menu") && !parts.ui.isVisible("partner_menu")) {
      parts.walkers.tick(TickSeconds);
    }
    input.endTick();
  }
}

struct DemoRouters {
  routing::CommandRouter commands{contract::CommandNames};
  routing::CommandRouter options{contract::OptionNames};
};

// The menus' commands go to their routes, the options' changes to the option routes. False once
// the menu quit.
bool applyCommands(DemoParts& parts, DemoRouters& routers, const DemoMenuRoutes& menuRoutes) {
  for (const ui::UiCommand& command : parts.ui.takeCommands()) {
    core::logInfo("ui demo: command {} = {}", command.name, ui::valueText(command.value));
    if (!routers.commands.route(command)) {
      static_cast<void>(routers.options.route(command));
    }
  }
  return !menuRoutes.quitting();
}

void logFocus(const ui::Ui& ui, DemoLogged& logged) {
  const std::string_view document = ui.isVisible("partner_menu") ? "partner_menu" : "pause_menu";
  if (std::string current = ui.focusedElementId(document); current != logged.focused) {
    logged.focused = std::move(current);
    core::logInfo("ui demo: focus {}", logged.focused.empty() ? "-" : logged.focused);
  }
}

void logPage(const ui::Ui& ui, DemoLogged& logged) {
  std::string shown = ui.isVisible("pause_menu") ? ui.elementText("pause_menu", "title") : "";
  if (shown == logged.page) {
    return;
  }
  logged.page = std::move(shown);
  if (!logged.page.empty()) {
    logMenuLayout(ui);
  }
}

void drawDemoFrame(DemoParts& parts) {
  const std::array<render::Drawer*, 1> uiDrawers{&parts.uiRenderer};
  std::vector<render::TextureScene> portraitScenes;
  // The portraits the menus ask for (menu_portraits.hpp).
  const MenuPortraits menuPortraits = MenuPortraits::read(parts.ui, MedalCount);
  if (parts.ui.isVisible("partner_menu") && menuPortraits.partner) {
    portraitScenes.push_back(parts.portrait.scene());
  }
  if (parts.ui.isVisible("pause_menu") && menuPortraits.player) {
    portraitScenes.push_back(parts.playerPortrait.scene());
  }
  const bool drawn = parts.renderer.renderFrame({
      .clearColor = {0.10F, 0.12F, 0.16F, 1.0F},
      .scene = {},
      .ui = uiDrawers,
      .overlay = nullptr,
      .textureScenes = portraitScenes,
      .post = nullptr,
  });
  if (!drawn) {
    parts.platform.waitForEvents(IdleWait);
  }
}

core::Result<void> runDemoLoop(DemoParts& parts) {
  DemoMenuRoutes menuRoutes{parts.ui, parts.bag, parts.techniques};
  DemoOptionRoutes optionRoutes{parts.ui, parts.window, parts.settings};
  DemoRouters routers;
  if (auto added = routers.commands.add(menuRoutes); !added) {
    return added;
  }
  if (auto added = routers.options.add(optionRoutes); !added) {
    return added;
  }
  input::InputState input{input::defaultActionMap()};
  core::FixedStep step{TickSeconds, MaxFrameSeconds};
  std::vector<platform::Event> events;
  double previous = parts.platform.nowSeconds();
  UiCost cost;
  DemoLogged logged;
  bool running = true;
  while (running) {
    if (parts.gamepadScript != nullptr) {
      parts.gamepadScript->frame();
    }
    running = pollEvents(parts, input, events);
    const double now = parts.platform.nowSeconds();
    runDemoTicks(parts, input, step.advance(now - previous));
    previous = now;
    running = applyCommands(parts, routers, menuRoutes) && running;
    logFocus(parts.ui, logged);
    parts.ui.reloadChanged();
    const double uiStart = parts.platform.nowSeconds();
    parts.ui.setMinimapMarkers(parts.walkers.player(), parts.walkers.partner());
    parts.ui.update();
    // Re-assert the skin's cursor after the UI update, as in the game loop.
    parts.platform.cursor().reapply();
    cost.add(parts.platform.nowSeconds() - uiStart, parts.uiRenderer.drawCount());
    logPage(parts.ui, logged);
    drawDemoFrame(parts);
  }
  return {};
}

} // namespace

int runUiDemo(const UiDemoOptions& options) {
  auto platform = platform::Platform::create();
  if (!platform) {
    return failed("", platform.error());
  }
  auto window = platform::Window::create(
      {.title = "dwe ui demo", .width = options.width, .height = options.height});
  if (!window) {
    return failed("", window.error());
  }
  auto device = rhi::Device::create(*window, {.validation = Validation, .vsync = true});
  if (!device) {
    return failed("", device.error());
  }
  auto renderer = render::Renderer::create(**device);
  if (!renderer) {
    return failed("", renderer.error());
  }
  const assets::DiskFileSystem disk;
  auto content = mountContent(disk, options.content);
  if (!content) {
    return failed("ui demo: ", content.error());
  }
  auto uiRenderer = ui::UiRenderer::create(**renderer);
  if (!uiRenderer) {
    return failed("", uiRenderer.error());
  }
  auto texts = localization::Catalog::load(
      content->files,
      options.language.value_or(localization::pickLanguage(
          localization::availableLanguages(content->files), platform::systemLanguage())));
  if (!texts) {
    return failed("ui demo: ", texts.error());
  }
  auto playerPortrait = boundPortrait(**renderer, **uiRenderer, "runtime/player-portrait");
  if (!playerPortrait) {
    return failed("Player portrait: ", playerPortrait.error());
  }
  loadPlayerPortrait(**playerPortrait, content->files);
  auto portrait = boundPortrait(**renderer, **uiRenderer, "runtime/partner-portrait");
  if (!portrait) {
    return failed("ui demo portrait: ", portrait.error());
  }
  auto ui = createDemoUi(*platform, content->files, **uiRenderer, *texts, window->pixelSize());
  if (!ui) {
    return failed("", ui.error());
  }
  DemoDisplaySettings settings;
  std::optional<DemoMenus> menus =
      prepareMenus(**ui, options, content->files, settings, **portrait);
  if (!menus) {
    return EXIT_FAILURE;
  }
  const LoadedMap map = loadDemoMap(&content->files, options.map);
  showDemoMinimap(**ui, content->files, map);
  MinimapWalkers walkers{map.document};
  core::logInfo("ui demo: map {} ({})", map.document.id, map.name);
  std::optional<GamepadScript> gamepadScript;
  if (options.virtualGamepad) {
    gamepadScript.emplace(*platform, *options.virtualGamepad);
  }
  DemoParts parts{.platform = *platform,
                  .window = *window,
                  .renderer = **renderer,
                  .uiRenderer = **uiRenderer,
                  .ui = **ui,
                  .portrait = **portrait,
                  .playerPortrait = **playerPortrait,
                  .walkers = walkers,
                  .gamepadScript = gamepadScript ? &*gamepadScript : nullptr,
                  .settings = settings,
                  .bag = menus->bag ? &*menus->bag : nullptr,
                  .techniques = menus->techniques ? &*menus->techniques : nullptr};
  const core::Result<void> ran = runDemoLoop(parts);
  // The locals go in reverse order: the UI releases its textures into the UI renderer's renderer
  // before either.
  (*device)->waitIdle();
  return ran ? EXIT_SUCCESS : failed("ui demo: ", ran.error());
}

} // namespace dwe::app
