#pragma once

#include <Carer.hpp>
#include <PoopCareAdapter.hpp>
#include <Ui.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "care/field/CareHint.hpp"
#include "care/field/CareNotices.hpp"
#include "care/field/CareToasts.hpp"

namespace dwe::app {

inline constexpr std::string_view CareHudDocument = "care_hud";
inline constexpr std::string_view CareAchievementsDocument = "care_achievements";

// What the HUD points at this frame: the action key's prompt over a pile or a bin, and the hint.
struct CareMarks {
  std::string prompt;
  glm::vec2 promptAt{-1.0F};
  CareHintView hint;
};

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
  void show(const session::PoopCareAdapter& care, const CareMarks& marks);

private:
  void publish(const session::PoopCareAdapter& care, const CareMarks& marks);
  void publishRecord(const game::carer::CarerRules& rules, const game::carer::CarerRecord& record);
  // The clean streak and the next level's prize, for the carer screen.
  void publishNext(const game::carer::CarerRules& rules, const game::carer::CarerRecord& record,
                   std::size_t level);
  // A prize's things under a settings prefix: count, <n>.name, <n>.count, gifts, bits, happiness.
  void publishPrize(const std::string& base, const game::carer::Prize* prize);
  void publishProgress(const std::string& base,
                       std::optional<game::carer::AchievementProgress> progress);

  ui::Ui* ui_;
  bool shown_ = false;
  CareToasts toasts_;
  CareNotices notices_;
};

} // namespace dwe::app
