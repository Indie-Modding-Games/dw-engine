#include <ContentUserData.hpp>
#include <DiscInstall.hpp>
#include <Platform.hpp>
#include <PlatformMemory.hpp>
#include <RhiGpuReport.hpp>
#include <SystemCheck.hpp>

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>

#include "App.hpp"
#include "dev/viewers/UiDemo.hpp"
#include "dev_views.hpp"
#include "options.hpp"
#include "saves.hpp"
#include "sign_dump.hpp"

int main(int argc, char** argv) {
  using namespace dwe::app;
  dwe::platform::giveBackLargeBlocks();
  auto options = parseOptions(std::span{argv, static_cast<std::size_t>(argc)});
  if (!options) {
    return EXIT_FAILURE;
  }
  if (options->launcherFlags) {
    std::fputs(launcherFlagsText().c_str(), stdout);
    return EXIT_SUCCESS;
  }
  if (options->checkSystem) {
    const auto check = dwe::rhi::checkSystem(options->compatibleMode);
    std::fputs(dwe::rhi::formatSystemCheck(check).c_str(), stdout);
    return check.result == dwe::rhi::SystemCheckResult::Ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (!options->contentGiven) {
    const auto userData = dwe::platform::userDataFolder(dwe::content::UserDataOrganization,
                                                        dwe::content::UserDataApplication);
    options->content =
        dwe::content::defaultContentFolder(userData ? std::optional{*userData} : std::nullopt);
  }
  if (options->listSaves) {
    return listSaves(*options);
  }
  if (!options->dumpSigns.empty()) {
    return dumpSigns(*options);
  }
  if (options->checkContent) {
    return checkContentFolder(options->content, options->mods);
  }
  dwe::rhi::gpuInstallCrashReporter();
  if (options->uiDemo) {
    UiDemoOptions demo{.content = options->content,
                       .language = options->language,
                       .width = options->width,
                       .height = options->height,
                       .virtualGamepad = options->virtualGamepad,
                       .uiSkin = options->uiSkin,
                       .textFont = options->textFont,
                       .fishing = options->uiDemoFishing,
                       .player = options->uiDemoPlayer,
                       .chart = options->uiDemoChart,
                       .chartDetail = options->uiDemoChartDetail,
                       .chartAllRaised = options->uiDemoChartAllRaised,
                       .bagSlots = options->uiDemoBagSlots};
    if (!options->maps.empty()) {
      demo.map = options->maps.front();
    }
    return runUiDemo(demo);
  }
  return wantsDevView(*options) ? runDevView(*options) : App::run(*options);
}
