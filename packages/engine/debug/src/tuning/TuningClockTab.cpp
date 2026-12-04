#include "TuningClockTab.hpp"

#include <imgui.h>

#include <algorithm>
#include <format>
#include <string>
#include <string_view>

#include "TuningModel.hpp"
#include "TuningText.hpp"

namespace dwe::debug {

namespace {

constexpr const char* RunningLabel = "running";
constexpr const char* SpeedLabel = "speed";
constexpr const char* HourLabel = "hour";
constexpr const char* MinuteLabel = "minute";
constexpr const char* JumpLabel = "jump (as sleeping)";
constexpr const char* NoClockText = "the game has no clock attached";
constexpr const char* SpeedFormat = "x%.0f";
constexpr std::string_view SpeedButtonFormat = "x{:.0f}";
constexpr std::string_view ClockLineFormat = "{}, frame of day {}";

constexpr float HourWidth = 90.0F;
constexpr float MaxSpeed = 3600.0F;
constexpr std::int32_t LastHour = 23;
constexpr std::int32_t LastMinute = 59;

} // namespace

void TuningClockTab::draw(ruleset::GameClock* clock) {
  if (clock == nullptr) {
    coloredLine(TuningDimColor, NoClockText);
    return;
  }
  const std::string time = describeTime(clock->time());
  const std::int64_t frame = clock->frameOfDay();
  textLine(std::vformat(ClockLineFormat, std::make_format_args(time, frame)));
  bool running = clock->running();
  if (ImGui::Checkbox(RunningLabel, &running)) {
    clock->setRunning(running);
  }
  drawSpeed(*clock);
  ImGui::Separator();
  drawJump(*clock);
}

void TuningClockTab::drawSpeed(ruleset::GameClock& clock) {
  auto speed = static_cast<float>(clock.speed());
  if (ImGui::SliderFloat(SpeedLabel, &speed, 0.0F, MaxSpeed, SpeedFormat,
                         ImGuiSliderFlags_Logarithmic)) {
    clock.setSpeed(speed);
  }
  for (const double preset : ClockSpeedPresets) {
    const std::string label = std::vformat(SpeedButtonFormat, std::make_format_args(preset));
    if (ImGui::Button(label.c_str())) {
      clock.setSpeed(preset);
    }
    ImGui::SameLine();
  }
  ImGui::NewLine();
}

void TuningClockTab::drawJump(ruleset::GameClock& clock) {
  ImGui::SetNextItemWidth(HourWidth);
  ImGui::InputInt(HourLabel, &jumpHour_);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(HourWidth);
  ImGui::InputInt(MinuteLabel, &jumpMinute_);
  jumpHour_ = std::clamp(jumpHour_, 0, LastHour);
  jumpMinute_ = std::clamp(jumpMinute_, 0, LastMinute);
  if (ImGui::Button(JumpLabel)) {
    clock.jumpTo(jumpHour_, jumpMinute_);
  }
}

} // namespace dwe::debug
