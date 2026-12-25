#include "ShoreWaves.hpp"

#include <AmbienceSpace.hpp>

#include <span>
#include <string>
#include <utility>

namespace dwe::game::ambience {

namespace {

// Beyond this the clock has jumped, or nobody listened: what was due in between is gone.
constexpr double LongestFrame = 1.0;

} // namespace

ShoreWaves::ShoreWaves(const AmbienceCatalog& catalog, std::uint64_t seed)
    : catalog_{&catalog}, dice_{seed}, next_(catalog.waves.size(), 0) {}

std::size_t ShoreWaves::sizeOf(float strength) const {
  std::size_t size = 0;
  while (size + 1 < catalog_->waves.size() && catalog_->waves[size + 1].from <= strength) {
    ++size;
  }
  return size;
}

void ShoreWaves::update(const FieldAmbience& map, const AmbienceMoment& moment,
                        const ClipStates& clips, std::vector<AmbienceCall>& calls) {
  if (!moment.waves || map.picture.x <= 0.0F) {
    return;
  }
  const double now = moment.waves.now;
  const double before = std::exchange(heardUntil_, now);
  if (now < before || now - before > LongestFrame) {
    return;
  }
  for (std::size_t size = 0; size < catalog_->waves.size(); ++size) {
    const AmbienceWave& wave = catalog_->waves[size];
    // Asked every frame, so it is loaded when its wave comes.
    const bool ready = clips(wave.calls[next_[size]]) == ClipState::Ready;
    for (const ComingWave& coming : moment.waves.between(before + wave.toSand, now + wave.toSand)) {
      const PlaceHeard heard = heardFrom(std::span{&coming.at, 1}, catalog_->mix.waveReach,
                                         moment.listener, catalog_->mix);
      if (sizeOf(coming.strength) != size || !ready || heard.level <= 0.0F) {
        continue;
      }
      calls.push_back(
          {.file = wave.calls[next_[size]], .gain = wave.gain * heard.level, .pan = heard.pan});
      if (wave.calls.size() > 1) {
        next_[size] = (next_[size] + 1 + dice_.below(wave.calls.size() - 1)) % wave.calls.size();
      }
    }
  }
}

} // namespace dwe::game::ambience
