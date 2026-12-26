#include "AnimalCalls.hpp"

#include <AmbienceSpace.hpp>

#include <algorithm>

namespace dwe::game::ambience {

namespace {

constexpr float RainStops = 0.1F;
constexpr float SnowStops = 0.35F;
constexpr float StormStops = 0.05F;
// The quietest a call from anywhere is, against the loudest: the animals are near and far.
constexpr float FarCall = 0.3F;
// A caller further than this share of its radius is not heard, so it saves its breath.
constexpr float HeardCall = 0.02F;

} // namespace

float AmbienceDice::unit() {
  state_ += 0x9E3779B97F4A7C15U;
  std::uint64_t mixed = state_;
  mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9U;
  mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBU;
  mixed ^= mixed >> 31U;
  return static_cast<float>(mixed >> 40U) / static_cast<float>(1U << 24U);
}

std::size_t AmbienceDice::below(std::size_t count) {
  return std::min(static_cast<std::size_t>(unit() * static_cast<float>(count)), count - 1);
}

bool callsNow(const AmbienceAnimal& animal, const AmbienceHours& hours,
              const AmbienceMoment& moment) {
  if (moment.storm > StormStops) {
    return false;
  }
  const bool wet = moment.rain > RainStops;
  if (animal.weather == AnimalWeather::Wet && wet) {
    return true;
  }
  return !wet && moment.snow <= SnowStops && hours[static_cast<std::size_t>(moment.hour)];
}

AnimalCalls::AnimalCalls(const AmbienceCatalog& catalog, std::uint64_t seed)
    : catalog_{&catalog}, dice_{seed} {
  wait_ = silence(catalog.mix.callSilence) / 2.0F;
}

void AnimalCalls::enter(const FieldAmbience& map) {
  placeWaits_.assign(map.callers.size(), 0.0F);
  for (float& wait : placeWaits_) {
    wait = silence(catalog_->mix.placeSilence);
  }
}

const std::string& AnimalCalls::nextCall(const AmbienceAnimal& animal) {
  std::size_t call = dice_.below(animal.calls.size());
  if (animal.calls[call] == last_) {
    call = (call + 1) % animal.calls.size();
  }
  last_ = animal.calls[call];
  return animal.calls[call];
}

void AnimalCalls::callFromAnywhere(const FieldAmbience& map, const AmbienceMoment& moment,
                                   std::vector<AmbienceCall>& calls) {
  std::vector<const AmbienceAnimal*> awake;
  const auto add = [&](const std::vector<std::string>& names) {
    for (const std::string& name : names) {
      const AmbienceAnimal* animal = catalog_->animal(name);
      if (animal != nullptr && callsNow(*animal, animal->hours, moment) &&
          !std::ranges::contains(awake, animal)) {
        awake.push_back(animal);
      }
    }
  };
  add(map.animals);
  if (!map.animals.empty() && map.bed && moment.rain > RainStops) {
    add(map.bed->rainAnimals);
  }
  if (awake.empty()) {
    return;
  }
  const AmbienceAnimal& animal = *awake[dice_.below(awake.size())];
  const float near = dice_.unit();
  calls.push_back({.file = nextCall(animal),
                   .gain = animal.gain * (FarCall + ((1.0F - FarCall) * near * near)),
                   .pan = catalog_->mix.side * dice_.between(-1.0F, 1.0F)});
}

void AnimalCalls::callFrom(const HeardPlace& place, const AmbienceMoment& moment,
                           std::vector<AmbienceCall>& calls) {
  const AmbienceAnimal* animal = catalog_->animal(place.sound.animal);
  if (animal == nullptr || !callsNow(*animal, place.hours, moment) || !openNow(place, moment)) {
    return;
  }
  const PlaceHeard at = heardFrom(place.points, place.radius, moment.listener, catalog_->mix);
  if (at.level > HeardCall) {
    calls.push_back({.file = nextCall(*animal),
                     .gain = animal->gain * place.sound.gain * place.gain * at.level,
                     .pan = at.pan});
  }
}

void AnimalCalls::update(float seconds, const FieldAmbience& map, const AmbienceMoment& moment,
                         std::vector<AmbienceCall>& calls) {
  if (moment.scene != AmbienceScene::Field) {
    return;
  }
  wait_ -= seconds;
  if (wait_ <= 0.0F) {
    wait_ = silence(catalog_->mix.callSilence);
    callFromAnywhere(map, moment, calls);
  }
  for (std::size_t i = 0; i < std::min(placeWaits_.size(), map.callers.size()); ++i) {
    placeWaits_[i] -= seconds;
    if (placeWaits_[i] <= 0.0F) {
      placeWaits_[i] = silence(catalog_->mix.placeSilence);
      callFrom(map.callers[i], moment, calls);
    }
  }
}

} // namespace dwe::game::ambience
