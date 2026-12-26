#include "AmbienceDirector.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dwe::game::ambience {

AmbienceDirector::AmbienceDirector(std::shared_ptr<const AmbienceCatalog> catalog,
                                   std::uint64_t seed)
    : catalog_{std::move(catalog)}, voices_{.beds = BedMix{*catalog_},
                                            .sources = SourceMix{catalog_->mix},
                                            .animals = AnimalCalls{*catalog_, seed},
                                            .waves = ShoreWaves{*catalog_, ~seed}} {}

void AmbienceDirector::enter(FieldAmbience map) {
  map_ = std::move(map);
  voices_.sources.enter(map_);
  voices_.animals.enter(map_);
  hourKnown_ = false;
}

float AmbienceDirector::shareOf(AmbienceScene scene) const {
  switch (scene) {
  case AmbienceScene::Talk:
    return catalog_->mix.dialogue;
  case AmbienceScene::Battle:
    return catalog_->mix.battle;
  case AmbienceScene::Silent:
    return 0.0F;
  case AmbienceScene::Field:
    break;
  }
  return 1.0F;
}

// Each hour's share moves in a line, so together they always add up to 1.
void AmbienceDirector::followHour(float seconds, AmbienceHour hour) {
  const float step = hourKnown_ ? seconds / catalog_->mix.hourFade : 1.0F;
  hourKnown_ = true;
  const auto now = static_cast<std::size_t>(hour);
  float others = 0.0F;
  for (std::size_t i = 0; i < AmbienceHourCount; ++i) {
    if (i != now) {
      others += hours_[i];
    }
  }
  const float kept = others > 0.0F ? std::max(others - step, 0.0F) / others : 0.0F;
  for (std::size_t i = 0; i < AmbienceHourCount; ++i) {
    hours_[i] = i == now ? 1.0F - (others * kept) : hours_[i] * kept;
  }
}

void AmbienceDirector::update(double seconds, const AmbienceMoment& moment,
                              const ClipStates& clips) {
  const auto passed = static_cast<float>(std::max(seconds, 0.0));
  followHour(passed, moment.hour);
  scene_ = stepToward(scene_, shareOf(moment.scene), passed / catalog_->mix.sceneFade);
  voices_.beds.update(passed, map_, hours_, moment, clips);
  voices_.sources.update(passed, map_, hours_, moment, clips);
  heard_ = {};
  voices_.beds.addLoops(heard_.loops, moment.wind);
  voices_.sources.addLoops(heard_.loops, moment.wind);
  for (AmbienceLoop& loop : heard_.loops) {
    loop.gain = std::min(loop.gain, 1.0F) * scene_;
  }
  voices_.waves.update(map_, moment, clips, heard_.calls);
  voices_.animals.update(passed, map_, moment, heard_.calls);
}

void AmbienceDirector::silence() {
  voices_.beds.silence();
  voices_.sources.silence();
  heard_ = {};
  hourKnown_ = false;
  scene_ = 1.0F;
}

} // namespace dwe::game::ambience
