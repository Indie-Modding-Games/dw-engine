#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <MapAmbience.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::ambience {

// The loops of a map's places: the loudest ones where the player stands, as many as the mix lets
// sound at once. One that gives way fades out first and the one that takes its turn fades in after
// it, and the one playing keeps its turn against one hardly louder. A new map keeps a loop of the
// same sound and lets the others fade. A place that follows a sprite of the map comes and goes with
// it.
class SourceMix {
public:
  explicit SourceMix(const AmbienceMix& mix) : mix_{&mix} {}

  void enter(const FieldAmbience& map);
  void update(float seconds, const FieldAmbience& map, const HourShares& hours,
              const AmbienceMoment& moment, const ClipStates& clips);
  void silence() { sources_.clear(); }

  void addLoops(std::vector<AmbienceLoop>& loops, float wind) const;

private:
  struct Source {
    // Its place on the map, none for one of the map before.
    std::optional<std::size_t> place;
    AmbienceSound sound;
    float presence = 0.0F;
    float level = 0.0F;
    float pan = 0.0F;
    float pitch = 1.0F;
    // Seconds it takes to come in.
    float fade = 0.0F;
    std::uint32_t id = 0;
    bool wanted = false;
  };
  struct Heard {
    std::size_t place = 0;
    float level = 0.0F;
    float pan = 0.0F;
    float score = 0.0F;
  };

  [[nodiscard]] std::vector<Heard> heardAt(const FieldAmbience& map, const HourShares& hours,
                                           const AmbienceMoment& moment,
                                           const ClipStates& clips) const;
  void followSprites(float seconds, const FieldAmbience& map, const AmbienceMoment& moment);
  [[nodiscard]] Source* playing(std::size_t place);
  void choose(const FieldAmbience& map, const std::vector<Heard>& heard);
  void move(float seconds, const std::vector<Heard>& heard, const ClipStates& clips);

  const AmbienceMix* mix_;
  std::vector<Source> sources_;
  std::uint32_t nextId_ = 0;
  // How much the map's sprites let each place sound, and the seconds since the map was entered.
  std::vector<float> open_;
  float since_ = 0.0F;
};

} // namespace dwe::game::ambience
