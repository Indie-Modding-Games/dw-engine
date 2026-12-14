#pragma once

#include <Carer.hpp>
#include <PoopCareAdapter.hpp>
#include <Ui.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "care/field/CareNotices.hpp"
#include "care/field/CareToasts.hpp"

namespace dwe::app {

inline constexpr std::string_view CareHudDocument = "care_hud";
inline constexpr std::string_view CareAchievementsDocument = "care_achievements";

// The care_hud document: shown while the care is on, with the prompt, the bag, the points, the
// achievements and the notices.
class CareHud {
public:
  explicit CareHud(ui::Ui& ui) : ui_(&ui), toasts_(ui) {}

  [[nodiscard]] auto& notices(this auto& self) { return self.notices_; }
  [[nodiscard]] CareToasts& toasts() { return toasts_; }
  // Takes the care's notices into the toasts.
  void take(session::PoopCareAdapter& care) { notices_.take(care, toasts_); }
  // A toast of its own, published at once.
  void toast(CareToast toast);
  // Shows or hides the document with the care and publishes its settings, once a frame.
  void show(const session::PoopCareAdapter& care, const std::string& prompt, glm::vec2 promptAt);

private:
  void publish(const session::PoopCareAdapter& care, const std::string& prompt, glm::vec2 promptAt);
  void publishRecord(const game::carer::CarerRules& rules, const game::carer::CarerRecord& record);
  void publishProgress(const std::string& base,
                       std::optional<game::carer::AchievementProgress> progress);

  ui::Ui* ui_;
  bool shown_ = false;
  CareToasts toasts_;
  CareNotices notices_;
};

} // namespace dwe::app
