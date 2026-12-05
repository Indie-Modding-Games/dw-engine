#include <MapPaletteFade.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace dwe::render {

double timeOfDayFadeShown(double progress) {
  constexpr double Frames = 25.0;
  constexpr double FramesPerStep = 5.0;
  constexpr double FirstDivisor = 6.0;
  if (progress >= 1.0) {
    return 1.0;
  }
  const double frame = std::floor(std::max(0.0, progress) * Frames);
  return 1.0 / (FirstDivisor - std::floor(frame / FramesPerStep));
}

void MapPaletteFade::reset(std::size_t variants, std::uint32_t row) {
  fromRow_ = row;
  toRow_ = row;
  progress_ = 1.0;
  snapshotWeights_.assign(variants, 0.0);
  snapshotWeights_.front() = 1.0;
}

void MapPaletteFade::setVariant(std::uint32_t target, double seconds,
                                const std::function<bool()>& writeSnapshot) {
  seconds_ = seconds;
  if (seconds <= 0.0) {
    fromRow_ = target;
    toRow_ = target;
    progress_ = 1.0;
    return;
  }
  if (progress_ >= 1.0) {
    if (target == toRow_) {
      return;
    }
    fromRow_ = toRow_;
  } else if (target == toRow_) {
    return;
  } else if (target == fromRow_) {
    // Back to where the fade came from: run it backwards from where it is.
    std::swap(fromRow_, toRow_);
    progress_ = 1.0 - progress_;
    return;
  } else {
    snapshotWeights_ = shownWeights();
    if (writeSnapshot()) {
      fromRow_ = snapshotRow();
    } else {
      fromRow_ = progress_ >= 0.5 ? toRow_ : fromRow_;
    }
  }
  toRow_ = target;
  progress_ = 0.0;
}

void MapPaletteFade::advance(double seconds) {
  if (progress_ < 1.0) {
    progress_ = seconds_ > 0.0 ? std::min(1.0, progress_ + (seconds / seconds_)) : 1.0;
  }
}

std::vector<double> MapPaletteFade::rowWeights(std::uint32_t row) const {
  if (row == snapshotRow()) {
    return snapshotWeights_;
  }
  std::vector<double> weights(snapshotWeights_.size(), 0.0);
  if (row < weights.size()) {
    weights[row] = 1.0;
  }
  return weights;
}

std::vector<double> MapPaletteFade::shownWeights() const {
  const double fade = shown();
  std::vector<double> weights = rowWeights(toRow_);
  if (fade >= 1.0) {
    return weights;
  }
  const std::vector<double> from = rowWeights(fromRow_);
  for (std::size_t variant = 0; variant < weights.size(); ++variant) {
    weights[variant] = std::lerp(from[variant], weights[variant], fade);
  }
  return weights;
}

} // namespace dwe::render
