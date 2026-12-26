#pragma once

#include <AmbienceDirector.hpp>
#include <AmbienceMoment.hpp>
#include <Audio.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "ambience/NatureVoices.hpp"

namespace dwe::app {

// Plays the nature sound of the field's maps (an engine addition; the original has none) on the
// Nature bus: it gives the director each frame's moment and turns the loops and the calls it
// answers into voices. With the volume at zero, or without audio, it reads, loads and plays
// nothing.
class NatureAmbience {
public:
  // `audio` may be null (no sound); both must outlive the ambience. The seed is for its own dice.
  // With `reports` the log gets what sounds, twice a second.
  NatureAmbience(audio::Audio* audio, const assets::VirtualFileSystem& files, std::uint64_t seed,
                 bool reports = false);

  // One frame on a map: the moment, its places in the pixels of the map's background, and
  // that background's size.
  void update(std::string_view mapId, double seconds, game::ambience::AmbienceMoment moment,
              glm::vec2 background);
  // Whether the original's own maps, whose ids name no pack, have nature sound; on by default.
  void setIslandMaps(bool on);
  // Stops every voice and lets go of every clip.
  void stop();

  // The animals and waves sounding now.
  [[nodiscard]] std::size_t callCount() const { return voices_.callCount(); }
  [[nodiscard]] std::size_t voiceCount() const { return voices_.voiceCount(); }
  [[nodiscard]] std::size_t clipCount() const { return voices_.clipCount(); }

private:
  // What the log has been told, in seconds played.
  struct Report {
    double played = 0.0;
    double next = 0.0;
  };

  // Reads the catalog the first time and the map's ambience when it is another map.
  bool enter(std::string_view mapId);
  void report(Report& report, double seconds, const game::ambience::AmbienceMoment& moment) const;

  const assets::VirtualFileSystem* files_;
  std::uint64_t seed_;
  std::shared_ptr<const game::ambience::AmbienceCatalog> catalog_;
  std::optional<game::ambience::AmbienceDirector> director_;
  std::string mapId_;
  bool islandMaps_ = true;
  NatureVoices voices_;
  std::optional<Report> report_;
};

} // namespace dwe::app
