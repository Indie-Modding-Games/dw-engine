#pragma once

#include <RhiDevice.hpp>
#include <RhiGpuReport.hpp>
#include <SystemCheck.hpp>
#include <Ui.hpp>
#include <UpscaleCache.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "core/display/GraphicsChanger.hpp"
#include "core/settings/UserSettings.hpp"
#include "options.hpp"
#include "platform/AutoQuality.hpp"
#include "software_mode.hpp"

namespace dwe::app {

// The enhanced graphics the run starts with: the saved choices, adapted to the graphics card (the
// processor's software mode, a weak card, the launcher's low-performance mode) and --graphics on
// top for this run only; then, while the game is played, the automatic quality that follows the
// frames.
class GraphicsStart {
public:
  GraphicsStart(rhi::Device& device, const Options& options, UserSettings& settings, bool autotest,
                bool keepsCaches);

  [[nodiscard]] const GraphicsOptions& options() const { return start_; }
  [[nodiscard]] const std::shared_ptr<const render::UpscaleCache>& upscaleCache() const {
    return upscaleCache_;
  }
  // Publishes the graphics mode and the start notice, and sets up the changer's automatic part.
  void publish(ui::Ui& ui, GraphicsChanger& graphics) const;
  // Counts down the start notice of the software or the compatible mode, which a movie covers;
  // true while it is still up.
  bool tickNotice(double frameSeconds, bool showingMovie, ui::UiScreens& ui);
  void tune(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui,
            UserSettings& settings, const std::function<void(bool)>& weather) {
    quality_.tune(frame, graphics, ui, settings, weather);
  }

private:
  void startSoftware(UserSettings& settings);
  void startWeak(const UserSettings& settings);
  void startLowPerformance();

  rhi::GpuInfo gpu_;
  bool softwareMode_ = false;
  bool compatiblePath_ = false;
  bool weakGpu_ = false;
  bool compatibleNotice_ = false;
  double noticeSeconds_ = 0.0;
  std::string autoReason_;
  GraphicsKnobs automaticKnobs_;
  GraphicsOptions start_;
  std::shared_ptr<const render::UpscaleCache> upscaleCache_;
  AutoQuality quality_;
};

} // namespace dwe::app
