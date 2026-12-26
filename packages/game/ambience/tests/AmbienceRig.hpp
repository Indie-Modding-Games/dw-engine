#pragma once

#include <AmbienceDirector.hpp>
#include <AmbienceMoment.hpp>
#include <AssetsAmbience.hpp>
#include <AssetsMapAmbience.hpp>
#include <MapAmbience.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::ambience {

inline constexpr std::string_view RigCatalog = R"(
sounds:
  day_bed: {file: sound/day}
  night_bed: {file: sound/night}
  rain_bed: {file: sound/rain_bed}
  leaves: {file: sound/leaves}
  grass: {file: sound/grass, gain: 0.4, wind: 2}
  waterfall: {file: sound/waterfall}
  stream: {file: sound/stream}
  bell: {file: sound/bell}
  fire: {file: sound/fire}
  nest: {animal: bird}
  surf: {file: sound/surf, shore_waves: true}
aliases: {cascade: waterfall}
beds:
  forest: {day: day_bed, night: night_bed, rain: rain_bed, animals: [bird, owl], rain_animals: [frog]}
  plain: {day: day_bed}
  trees: {day: leaves}
  meadow: {day: grass}
animals:
  bird: {calls: [sound/bird_1, sound/bird_2], hours: [day]}
  owl: {calls: [sound/owl], hours: [night]}
  frog: {calls: [sound/frog], hours: [night], weather: wet}
waves:
  - {from: 0, calls: [sound/small_1, sound/small_2, sound/small_3], to_sand: 1.5, gain: 0.5}
  - {from: 0.5, calls: [sound/big], to_sand: 3}
regions:
  - {maps: [wood*], bed: forest}
  - {maps: [town], bed: plain, animals: []}
mix: {map_fade: 2, hour_fade: 10, scene_fade: 1, call_silence: [5, 10], place_silence: [2, 4], wave_reach: 400}
)";

// A director over the rig's catalog, whose clips are all loaded but the ones a test holds back.
class AmbienceRig {
public:
  AmbienceRig() {
    auto read = std::make_shared<AmbienceCatalog>();
    const auto added = assets::addAmbience(*read, RigCatalog);
    REQUIRE_MESSAGE(added, (added ? "" : added.error().message));
    REQUIRE(assets::catalogProblems(*read).empty());
    catalog = std::move(read);
    director = std::make_unique<AmbienceDirector>(catalog, 7);
  }

  // `ambience` is what is inside the braces of the map's ambience; its region's without it.
  void enter(std::string_view mapId, std::string_view ambience = {}) {
    if (ambience.empty()) {
      director->enter(fieldAmbience(*catalog, nullptr, mapId));
      return;
    }
    const auto map =
        assets::parseMapAmbience(std::format("picture: [1000, 800]\nambience: {{{}}}\n", ambience));
    REQUIRE_MESSAGE(map, (map ? "" : map.error().message));
    director->enter(fieldAmbience(*catalog, &*map, mapId));
  }

  void frame(double seconds = FrameSeconds) {
    director->update(seconds, moment, [this](const std::string& file) {
      asked.insert(file);
      return missing.contains(file)   ? ClipState::Missing
             : loading.contains(file) ? ClipState::Loading
                                      : ClipState::Ready;
    });
    for (const AmbienceCall& call : director->calls()) {
      calls.push_back(call);
    }
  }

  void run(double seconds) {
    for (double at = 0.0; at < seconds; at += FrameSeconds) {
      frame();
    }
  }

  [[nodiscard]] const AmbienceLoop* loop(std::string_view file) const {
    const auto found = std::ranges::find(director->loops(), file, &AmbienceLoop::file);
    return found != director->loops().end() ? &*found : nullptr;
  }
  [[nodiscard]] float gain(std::string_view file) const {
    const AmbienceLoop* playing = loop(file);
    return playing != nullptr ? playing->gain : 0.0F;
  }
  [[nodiscard]] bool called(std::string_view part) const {
    return std::ranges::any_of(calls,
                               [&](const AmbienceCall& call) { return call.file.contains(part); });
  }

  static constexpr double FrameSeconds = 1.0 / 60.0;

  std::shared_ptr<const AmbienceCatalog> catalog;
  std::unique_ptr<AmbienceDirector> director;
  AmbienceMoment moment;
  std::set<std::string, std::less<>> loading;
  std::set<std::string, std::less<>> missing;
  std::set<std::string, std::less<>> asked;
  std::vector<AmbienceCall> calls;
};

} // namespace dwe::game::ambience
