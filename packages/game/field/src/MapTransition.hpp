#pragma once

#include <FadeIn.hpp>
#include <FadeOut.hpp>
#include <MapChange.hpp>

#include <optional>
#include <string_view>
#include <utility>

namespace dwe::game::field {

class Field;

// A change whose fade out has ended: the app takes it, then its map is waited for.
struct FadedChange {
  std::optional<MapChange> change{};
  bool waiting = false;

  [[nodiscard]] bool any() const { return change.has_value() || waiting; }
};

// The way from one map to the next: the fade out, the change the app loads, the wait for its map
// and the fade in.
class MapTransition {
public:
  MapTransition(Field& field, const FieldBodies& bodies);

  // A map was entered: no change runs.
  void enter();
  // After enterMap: the fade in starts, held if the player walked out; the script's change asked
  // for while the map loaded, if any, with whether it shows the name.
  std::optional<std::pair<MapChange, bool>> arrive();
  // Play starts on the map just entered (main.c: main: fadeFromBlack(0x28) after initializeMap):
  // the fade in lasts `transition.startFadeInFrames` and holds no one, so the map's cells run from
  // its first frame, and a map change they start fades out from the shade the fade in drew.
  void startPlay();
  // The warp the player stepped on, once the fade out has ended: after taking it the app loads the
  // map and calls enterMap.
  std::optional<MapChange> takeMapChange();
  // A script's map change (map.c: scriptTickChangeMap): the same fades as a warp, with the player
  // standing, and the new map's name only if `showName`. The app takes it as any other.
  void startScriptedMapChange(MapChange change, bool showName);
  // Whether a map change is fading out, waiting to be taken or waiting for its map.
  [[nodiscard]] bool mapChangePending() const { return fadeOut_.active() || faded_.any(); }
  // The map a fade out leads to, while it runs.
  [[nodiscard]] std::optional<std::string_view> mapComing() const;
  // How much the map change's fade takes away from the screen this tick, from 0 (nothing) to 1
  // (everything: black). The original subtracts a grey from every pixel (fade.c: renderFade), and
  // the app draws it that way.
  [[nodiscard]] float fadeLevel() const;
  // Whether a map change's fade runs (fade.c: FADE_PROTECTION): from the fade out's first frame
  // (fadeToBlack sets it) until the fade in's end (renderFadeIn clears it on its last frame), one
  // frame after the player walks again. It keeps the game menu and the pause shut (tamer.c:520,
  // utils2.c: handlePause).
  [[nodiscard]] bool fadeProtected() const { return mapChangePending() || fadeIn_.running(); }
  // The map whose name the map change shows now: from the fade out's name frame until the new map
  // is entered (tamer.c: tamerTickChangeMap, map.c: addMapNameObject). Nothing otherwise.
  [[nodiscard]] std::optional<std::string_view> mapNameShown() const;
  // The held shade fades back in (fadeFromBlack(transition.fadeInFrames)), for when no map change
  // follows; nothing when none is held.
  void releaseShade();
  // The player leaves by `change`: the fade out starts.
  void leave(MapChange change);
  // One tick of the fade out's walk; false when no fade out runs.
  bool walkOut(float seconds);
  [[nodiscard]] auto& fade(this auto& self) { return self.fadeIn_; }

private:
  Field* field_;
  FadeIn fadeIn_;
  FadeOut fadeOut_;
  FadedChange faded_;
  // A script's map change asked for while the app loaded a map: it starts once that map is in.
  std::optional<std::pair<MapChange, bool>> queued_;
};

} // namespace dwe::game::field
