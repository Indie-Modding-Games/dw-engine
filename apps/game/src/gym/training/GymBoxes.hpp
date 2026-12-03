#pragma once

#include <dwe/game/gym/course_flow.hpp>
#include <dwe/game/gym/growing_box.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "GymScreenDesc.hpp"
#include "core/ui/ShownDocument.hpp"

namespace dwe::app {

inline constexpr std::string_view GymStatsDocument = "gym_stats";
inline constexpr std::string_view GymSlotsDocument = "gym_slots";

// The course's boxes: the roulette that grows out of the machine (trn_slots.c) and the stats box
// that grows out of the partner and counts the gains (trn_hud.c), on the gym_slots and gym_stats
// documents; and each session's record for the routes.
class GymBoxes {
public:
  explicit GymBoxes(const GymScreenDesc& desc);

  // Grows and shrinks the boxes as the run (none: no course) shows them.
  void tick(double seconds, const game::gym::CourseRun* run);
  [[nodiscard]] bool closed() const { return stats_.closed() && slots_.closed(); }
  // Once per frame: publishes the boxes.
  void update(const game::gym::CourseRun* run, const std::vector<GymNotice>& notices);
  // apps/docs/guides/check-training.md: a route reads them with expect_range.
  void publishRecord(const game::gym::CourseRun& run);

private:
  // What the stats box published last.
  struct Published {
    std::optional<game::gym::GymStats> shown;
    std::size_t notices = 0;
    std::optional<game::gym::BoxRect> outline;
    bool standing = false;
  };

  void updateSlots(const game::gym::CourseRun* run);
  void publishCountup(screens::ScreenSettings& settings, const game::gym::StatCountup& countup,
                      const std::vector<GymNotice>& notices) const;

  const GymScreenDesc* desc_;
  game::gym::GrowingBox stats_;
  game::gym::GrowingBox slots_;
  double seconds_ = 0.0;
  ShownDocument statsDocument_;
  ShownDocument slotsDocument_;
  Published published_;
  std::int32_t sessions_ = 0;
};

} // namespace dwe::app
