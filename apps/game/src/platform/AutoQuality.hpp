#pragma once

#include <Ui.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "core/display/GraphicsChanger.hpp"
#include "core/settings/UserSettings.hpp"
#include "software_mode.hpp"

namespace dwe::app {

// What a frame tells the automatic quality: how long it took, the wait of the frame limit in it,
// whether it counts (a frame drawn of a game being played, no movie, no load), and its map.
struct QualityFrame {
  double seconds = 0.0;
  double waited = 0.0;
  bool counts = false;
  std::string_view map;
};

// The automatic quality while the game is played: the software mode's quality steps and a weak
// card's lighter presets, each following the frames' time.
class AutoQuality {
public:
  explicit AutoQuality(std::string gpuName) : gpuName_{std::move(gpuName)} {}

  void startSoftware(int level, int frameLimit) { qualityTuner_.emplace(level, frameLimit); }
  void startWeak() { weakGpuWatch_.emplace(); }
  // `show` gives the map on screen what the settings' defaults say now.
  void tune(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui,
            UserSettings& settings, const std::function<void()>& show);

private:
  void tuneSoftware(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui,
                    UserSettings& settings, const std::function<void()>& show);
  void tuneWeak(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui);

  std::string gpuName_;
  std::string map_;
  std::optional<QualityTuner> qualityTuner_;
  std::optional<SlowFrameWatch> weakGpuWatch_;
};

} // namespace dwe::app
