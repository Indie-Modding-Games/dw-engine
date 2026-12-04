#include <dwe/content/disc_install.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/rhi/gpu_report.hpp>
#include <dwe/rhi/system_check.hpp>

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>

#include "App.hpp"
#include "dev_views.hpp"
#include "options.hpp"
#include "saves.hpp"
#include "sign_dump.hpp"
#include "dev/viewers/UiDemo.hpp"

int main(int argc, char** argv) {
  using namespace dwe::app;
  auto options = parseOptions(std::span{argv, static_cast<std::size_t>(argc)});
  if (!options) {
    return EXIT_FAILURE;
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
    return checkContentFolder(options->content);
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
