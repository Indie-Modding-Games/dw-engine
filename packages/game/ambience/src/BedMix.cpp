#include "BedMix.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dwe::game::ambience {

void BedMix::want(const std::string& name, float share) {
  if (!(share > 0.0F)) {
    return;
  }
  const auto found = std::ranges::find(beds_, name, &Bed::name);
  if (found != beds_.end()) {
    found->target += share;
    return;
  }
  beds_.push_back({.name = name, .share = 0.0F, .target = share, .id = nextId_++});
}

void BedMix::update(float seconds, const FieldAmbience& map, const HourShares& hours,
                    const AmbienceMoment& moment, const ClipStates& clips) {
  for (Bed& bed : beds_) {
    bed.target = 0.0F;
  }
  if (map.bed) {
    const float wet = map.bed->rain.empty() ? 0.0F : std::clamp(moment.rain * 2.0F, 0.0F, 1.0F);
    for (std::size_t hour = 0; hour < AmbienceHourCount; ++hour) {
      want(map.bed->hours[hour], hours[hour] * (1.0F - wet));
    }
    want(map.bed->rain, wet);
  }
  const float step = seconds / catalog_->mix.mapFade;
  for (Bed& bed : beds_) {
    const AmbienceSound* sound = catalog_->sound(bed.name);
    const bool ready = sound != nullptr && clips(sound->file) == ClipState::Ready;
    const float target = ready ? std::min(bed.target, 1.0F) : 0.0F;
    bed.share = stepToward(bed.share, target, step);
  }
  std::erase_if(beds_, [](const Bed& bed) { return bed.share <= 0.0F && bed.target <= 0.0F; });
}

void BedMix::addLoops(std::vector<AmbienceLoop>& loops, float wind) const {
  for (const Bed& bed : beds_) {
    if (const AmbienceSound* sound = catalog_->sound(bed.name)) {
      loops.push_back({.id = bed.id * 2,
                       .file = sound->file,
                       .gain = std::sqrt(bed.share) * windGain(*sound, wind)});
    }
  }
}

} // namespace dwe::game::ambience
