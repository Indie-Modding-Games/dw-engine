#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace dwe::render {

// How far toward the new palette the original shows a fade that is `progress` (0 to 1) through:
// map.c: tickDaytimeTransition moves each colour A - (A - B) / (6 - frame / 5) of the way from the
// old palette, so the fade steps through 1/6, 1/5, 1/4, 1/3 and 1/2, five frames each, and jumps to
// the new palette at the end.
double timeOfDayFadeShown(double progress);

// Which palette rows a map's background fades between and how far: a row per palette variant and
// a last one, the snapshot, holding the colours shown when a fade was interrupted.
class MapPaletteFade {
public:
  // Shows `row` of `variants`, with no fade under way; the snapshot row holds the first variant.
  void reset(std::size_t variants, std::uint32_t row);
  // Fades to the variant row `target` over `seconds` (0 switches at once). A switch during a fade
  // continues from the colours shown at that moment: writeSnapshot puts them in the snapshot row
  // and says whether it could; without it the fade starts from the nearer end.
  void setVariant(std::uint32_t target, double seconds, const std::function<bool()>& writeSnapshot);
  void advance(double seconds);

  [[nodiscard]] std::uint32_t fromRow() const { return fromRow_; }
  [[nodiscard]] std::uint32_t toRow() const { return toRow_; }
  // How far the fade is, 0 (fromRow) to 1 (toRow), and how far the original shows it.
  [[nodiscard]] double progress() const { return progress_; }
  [[nodiscard]] double shown() const { return timeOfDayFadeShown(progress_); }
  // How much of each variant the colours shown now are.
  [[nodiscard]] std::vector<double> shownWeights() const;

private:
  [[nodiscard]] std::vector<double> rowWeights(std::uint32_t row) const;
  [[nodiscard]] std::uint32_t snapshotRow() const {
    return static_cast<std::uint32_t>(snapshotWeights_.size());
  }

  // progress_ 0 shows fromRow_, 1 toRow_.
  std::uint32_t fromRow_ = 0;
  std::uint32_t toRow_ = 0;
  double progress_ = 1.0;
  double seconds_ = 0.0;
  // The snapshot row's colours as a mix of the variants.
  std::vector<double> snapshotWeights_;
};

} // namespace dwe::render
