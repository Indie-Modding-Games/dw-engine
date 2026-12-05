#pragma once

#include <FieldBodies.hpp>
#include <MapChange.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::game::field {

// The fade out of a map change (tamer.c: tamerTickChangeMap): the player walks on while the screen
// darkens, and the new map's name shows from its name frame.
class FadeOut {
public:
  explicit FadeOut(const FieldBodies& bodies) : bodies_(&bodies) {}

  // A warp's fade out from the shade `from`.
  void start(MapChange change, std::optional<std::int32_t> from);
  // A script's map change: the player stands, and the name shows only if `showName`.
  void scripted(bool showName);
  [[nodiscard]] bool active() const { return leaving_.has_value(); }
  // A new map: nothing fades out, and no name waits.
  void reset();
  // One tick of the walk out; the change once the fade out has ended.
  std::optional<MapChange> walk(float seconds);
  // Whether the change walked out, for the fade in after it; the next one walks again.
  bool takeWalked();
  [[nodiscard]] float darkness() const;
  // Whether the name shows: past the name frame, or from the end of the fade out while `loading`.
  [[nodiscard]] bool nameShown(bool loading) const;
  // The map being changed to, from the warp until it is entered.
  [[nodiscard]] const std::string& target() const { return target_; }

private:
  const FieldBodies* bodies_;
  // The warp being faded out to, and for how long.
  std::optional<MapChange> leaving_;
  float seconds_ = 0.0F;
  // A walked warp walks on and always shows the name; a script's map change does neither, unless
  // it asks for the name.
  bool walks_ = true;
  bool showsName_ = true;
  // The shade the running fade out started from.
  std::optional<std::int32_t> from_;
  std::string target_;
};

} // namespace dwe::game::field
