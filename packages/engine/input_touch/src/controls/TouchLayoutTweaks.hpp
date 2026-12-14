#pragma once

#include <CoreMath.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "controls/ControlKind.hpp"
#include "controls/ControlShape.hpp"

namespace dwe::input::touch {

// The player's own touch layout (apps/docs/modules/engine/input_touch.md, «Layout editor»): each
// group of buttons moved and sized on top of the fixed table, one layout per orientation.
enum class TweakGroup : std::uint8_t { Hub, Pills, Stick };
inline constexpr std::array AllTweakGroups{TweakGroup::Hub, TweakGroup::Pills, TweakGroup::Stick};

// The controls a split group moves one by one.
inline constexpr std::array SplitKinds{ControlKind::Hub,        ControlKind::Back,
                                       ControlKind::Bubble,     ControlKind::FightBag,
                                       ControlKind::SelectPill, ControlKind::StartPill};

inline constexpr float MinTweakScale = 0.6F;
inline constexpr float MaxTweakScale = 1.6F;
inline constexpr float TweakScaleStep = 0.1F;

struct ControlTweak {
  // In layout units (a button's side), so a layout keeps its look on another window size.
  glm::vec2 offset{0.0F};
  float scale = 1.0F;

  friend bool operator==(const ControlTweak&, const ControlTweak&) = default;
};

struct OrientationTweaks {
  std::array<ControlTweak, AllTweakGroups.size()> groups{};
  std::array<ControlTweak, SplitKinds.size()> own{};
  std::array<bool, AllTweakGroups.size()> split{};

  [[nodiscard]] ControlTweak& group(TweakGroup which) {
    return groups.at(static_cast<std::size_t>(which));
  }
  [[nodiscard]] const ControlTweak& group(TweakGroup which) const {
    return groups.at(static_cast<std::size_t>(which));
  }
  [[nodiscard]] bool isSplit(TweakGroup which) const {
    return split.at(static_cast<std::size_t>(which));
  }
  // The tweak of a split control; nothing for one that only moves with its group.
  [[nodiscard]] ControlTweak* ownOf(ControlKind kind);
  [[nodiscard]] const ControlTweak* ownOf(ControlKind kind) const;

  friend bool operator==(const OrientationTweaks&, const OrientationTweaks&) = default;
};

struct TouchLayoutTweaks {
  OrientationTweaks landscape;
  OrientationTweaks portrait;

  [[nodiscard]] OrientationTweaks& forWindow(float width, float height) {
    return height > width ? portrait : landscape;
  }
  [[nodiscard]] const OrientationTweaks& forWindow(float width, float height) const {
    return height > width ? portrait : landscape;
  }

  friend bool operator==(const TouchLayoutTweaks&, const TouchLayoutTweaks&) = default;
};

// The group a control moves with; nothing for the menu's actions (they keep the menu's row).
[[nodiscard]] std::optional<TweakGroup> groupOf(ControlKind kind);

// Moves and sizes the field places of the laid out shapes; the menu's places stay.
void applyTweaks(std::vector<ControlShape>& shapes, const OrientationTweaks& tweaks, float unit);
[[nodiscard]] glm::vec2 tweakedStickRest(glm::vec2 rest, const OrientationTweaks& tweaks,
                                         float unit);

// One line of text for the settings file, and back; a text that does not read is no layout.
[[nodiscard]] std::string tweaksText(const TouchLayoutTweaks& tweaks);
[[nodiscard]] std::optional<TouchLayoutTweaks> parseTweaks(std::string_view text);

// What the editor moves: a whole group, or one control of a split group.
struct TweakTarget {
  TweakGroup group = TweakGroup::Hub;
  std::optional<ControlKind> own;

  friend bool operator==(const TweakTarget&, const TweakTarget&) = default;
};

// The layout editor's state: a finger picks the nearest button (or the stick) and drags it; the
// panel's buttons size the picked one, split or join its group and reset the orientation.
class TouchLayoutEditor {
public:
  void start(const TouchLayoutTweaks& tweaks) {
    tweaks_ = tweaks;
    picked_.reset();
    dragging_ = false;
  }
  [[nodiscard]] const TouchLayoutTweaks& tweaks() const { return tweaks_; }
  [[nodiscard]] const std::optional<TweakTarget>& picked() const { return picked_; }

  // The controls' field shapes and the stick's resting place as laid out now; `window` picks the
  // orientation. True when the finger landed on something.
  bool press(glm::vec2 point, const std::vector<ControlShape>& shapes, glm::vec2 stickRest,
             float reach, glm::vec2 window);
  void drag(glm::vec2 delta, float unit, glm::vec2 window);
  void release() { dragging_ = false; }
  void resize(int steps, glm::vec2 window);
  void toggleSplit(glm::vec2 window);
  void reset(glm::vec2 window);

private:
  [[nodiscard]] ControlTweak* pickedTweak(glm::vec2 window);

  TouchLayoutTweaks tweaks_;
  std::optional<TweakTarget> picked_;
  bool dragging_ = false;
};

} // namespace dwe::input::touch
