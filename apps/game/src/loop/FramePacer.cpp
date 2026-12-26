#include "loop/FramePacer.hpp"

#include <FieldParts.hpp>

#include <algorithm>
#include <chrono>
#include <string_view>
#include <thread>

#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "dev/control/RemoteControl.hpp"
#include "flow/GameStarts.hpp"
#include "flow/TitleFlow.hpp"
#include "platform/GraphicsStart.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

FramePacer::FramePacer(const Deps& deps, const FrameState& state)
    : deps_{deps}, state_{state}, frameRateCap_{deps.config.settings},
      styleNotice_{deps.config, deps.ui} {}

void FramePacer::afterDraw(bool drawn, bool showingMovie) {
  keepPipelines();
  const bool graphicsNotice =
      deps_.graphicsStart.tickNotice(state_.frameSeconds, showingMovie, deps_.ui);
  styleNotice_.tick(state_.frameSeconds, showingMovie || graphicsNotice);
  tune(drawn, showingMovie);
  deps_.title.tickLoad(state_.frameSeconds, deps_.starts);
  wait(drawn);
}

void FramePacer::keepPipelines() {
  if (pipelineCacheSaveLeft_ <= 0.0) {
    return;
  }
  pipelineCacheSaveLeft_ -= std::clamp(state_.frameSeconds, 0.0, MaxFrameSeconds);
  if (pipelineCacheSaveLeft_ <= 0.0) {
    rhi::savePipelineCache(deps_.shell.device());
  }
}

void FramePacer::tune(bool drawn, bool showingMovie) {
  const PlaySession* playing = deps_.flow.playing();
  const QualityFrame frame{
      .seconds = state_.frameSeconds,
      .waited = limiterWaited_,
      .counts = drawn && !showingMovie && playing != nullptr && !deps_.title.loading(),
      .map = playing != nullptr ? std::string_view{playing->scene().field().terrain().mapId()}
                                : std::string_view{},
  };
  UserSettings& settings = deps_.config.settings;
  deps_.graphicsStart.tune(frame, deps_.graphics, deps_.ui, settings, [this, &settings] {
    auto& look = deps_.flow.playing()->scene().parts().look;
    look.weather.setWeatherEnabled(
        settings.graphics.weather.value_or(settings.graphics.weatherDefault));
    look.graphics.setMapLayers(mapLayersLook(settings.maps));
  });
}

void FramePacer::wait(bool drawn) {
  if (!drawn || (deps_.control != nullptr && deps_.control->idle())) {
    deps_.platform.waitForEvents(IdleWait);
  }
  limiterWaited_ = frameLimiter_.wait(deps_.platform.nowSeconds(),
                                      frameRateCap_.limit(deps_.graphics.options().frameLimit));
  if (limiterWaited_ > 0.0) {
    std::this_thread::sleep_for(std::chrono::duration<double>(limiterWaited_));
  }
}

} // namespace dwe::app
