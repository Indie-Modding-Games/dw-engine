#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <AnimalCalls.hpp>
#include <BedMix.hpp>
#include <MapAmbience.hpp>
#include <ShoreWaves.hpp>
#include <SourceMix.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace dwe::game::ambience {

// What sounds on the field at each frame, without playing it: the bed, the nearest places, the
// waves and the animals, by the hour, the weather, the scene and where the player is. Its clock is
// the frames' seconds and its dice are its own, so nothing the game saves, traces or sends depends
// on it.
class AmbienceDirector {
public:
  AmbienceDirector(std::shared_ptr<const AmbienceCatalog> catalog, std::uint64_t seed);

  void enter(FieldAmbience map);
  void update(double seconds, const AmbienceMoment& moment, const ClipStates& clips);
  // Everything stops at once, as before the first map.
  void silence();

  // The loops of this frame, with their gains; one at 0 waits for its clip.
  [[nodiscard]] std::span<const AmbienceLoop> loops() const { return heard_.loops; }
  // The calls that start this frame, without the scene's share.
  [[nodiscard]] std::span<const AmbienceCall> calls() const { return heard_.calls; }
  // The scene's share of the volume, 0 to 1, which the loops' gains already have.
  [[nodiscard]] float sceneShare() const { return scene_; }
  [[nodiscard]] const FieldAmbience& map() const { return map_; }

private:
  [[nodiscard]] float shareOf(AmbienceScene scene) const;
  void followHour(float seconds, AmbienceHour hour);

  std::shared_ptr<const AmbienceCatalog> catalog_;
  FieldAmbience map_;
  struct Voices {
    BedMix beds;
    SourceMix sources;
    AnimalCalls animals;
    ShoreWaves waves;
  };
  Voices voices_;
  struct Heard {
    std::vector<AmbienceLoop> loops;
    std::vector<AmbienceCall> calls;
  };
  Heard heard_;
  HourShares hours_{};
  bool hourKnown_ = false;
  float scene_ = 1.0F;
};

} // namespace dwe::game::ambience
