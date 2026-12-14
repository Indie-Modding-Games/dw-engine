#include "controls/TouchLayoutTweaks.hpp"

#include <CoreNumberText.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <ranges>

namespace dwe::input::touch {
namespace {

constexpr std::string_view TextVersion = "touch1";
constexpr char LandscapeTag = 'L';
constexpr char PortraitTag = 'P';
// Offsets past this many units are not a layout someone made (a broken settings line).
constexpr float MaxOffsetUnits = 40.0F;

std::optional<std::size_t> splitIndexOf(ControlKind kind) {
  const auto found = std::ranges::find(SplitKinds, kind);
  if (found == SplitKinds.end()) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - SplitKinds.begin());
}

ControlTweak combined(const OrientationTweaks& tweaks, ControlKind kind, TweakGroup group) {
  ControlTweak tweak = tweaks.group(group);
  if (tweaks.isSplit(group)) {
    if (const ControlTweak* own = tweaks.ownOf(kind)) {
      tweak.offset += own->offset;
      tweak.scale *= own->scale;
    }
  }
  return tweak;
}

void writeTweak(std::string& out, const ControlTweak& tweak) {
  out += std::format(" {:.2f} {:.2f} {:.2f}", tweak.offset.x, tweak.offset.y, tweak.scale);
}

void writeOrientation(std::string& out, char tag, const OrientationTweaks& tweaks) {
  out += ' ';
  out += tag;
  for (const ControlTweak& tweak : tweaks.groups) {
    writeTweak(out, tweak);
  }
  for (const bool split : tweaks.split) {
    out += split ? " 1" : " 0";
  }
  for (const ControlTweak& tweak : tweaks.own) {
    writeTweak(out, tweak);
  }
}

class Reader {
public:
  explicit Reader(std::string_view text) : text_{text} {}

  std::optional<std::string_view> word() {
    while (at_ < text_.size() && text_[at_] == ' ') {
      ++at_;
    }
    if (at_ >= text_.size()) {
      return std::nullopt;
    }
    const std::size_t start = at_;
    while (at_ < text_.size() && text_[at_] != ' ') {
      ++at_;
    }
    return text_.substr(start, at_ - start);
  }

  std::optional<float> number() {
    const auto text = word();
    float value = 0.0F;
    if (!text ||
        core::fromChars(text->data(), text->data() + text->size(), value).ec != std::errc{} ||
        !std::isfinite(value)) {
      return std::nullopt;
    }
    return value;
  }

  bool tweak(ControlTweak& out) {
    const auto x = number();
    const auto y = number();
    const auto scale = number();
    if (!x || !y || !scale || std::abs(*x) > MaxOffsetUnits || std::abs(*y) > MaxOffsetUnits) {
      return false;
    }
    out = {.offset = {*x, *y}, .scale = std::clamp(*scale, MinTweakScale, MaxTweakScale)};
    return true;
  }

  bool orientation(char tag, OrientationTweaks& out) {
    const auto mark = word();
    if (!mark || *mark != std::string_view{&tag, 1}) {
      return false;
    }
    for (ControlTweak& entry : out.groups) {
      if (!tweak(entry)) {
        return false;
      }
    }
    for (std::size_t i = 0; i < out.split.size(); ++i) {
      const auto flag = word();
      if (!flag || (*flag != "0" && *flag != "1")) {
        return false;
      }
      out.split.at(i) = *flag == "1";
    }
    return std::ranges::all_of(out.own, [this](ControlTweak& entry) { return tweak(entry); });
  }

private:
  std::string_view text_;
  std::size_t at_ = 0;
};

} // namespace

ControlTweak* OrientationTweaks::ownOf(ControlKind kind) {
  const auto index = splitIndexOf(kind);
  return index ? &own.at(*index) : nullptr;
}

const ControlTweak* OrientationTweaks::ownOf(ControlKind kind) const {
  const auto index = splitIndexOf(kind);
  return index ? &own.at(*index) : nullptr;
}

std::optional<TweakGroup> groupOf(ControlKind kind) {
  switch (kind) {
  case ControlKind::Hub:
  case ControlKind::Back:
  case ControlKind::Bubble:
  case ControlKind::FightBag:
  case ControlKind::FanItem:
    return TweakGroup::Hub;
  case ControlKind::SelectPill:
  case ControlKind::StartPill:
    return TweakGroup::Pills;
  case ControlKind::MenuAction:
    break;
  }
  return std::nullopt;
}

void applyTweaks(std::vector<ControlShape>& shapes, const OrientationTweaks& tweaks, float unit) {
  const auto hub = std::ranges::find(shapes, ControlKind::Hub, &ControlShape::kind);
  const glm::vec2 hubCenter = hub != shapes.end() ? hub->fieldCenter : glm::vec2{0.0F};
  const ControlTweak hubGroup = tweaks.group(TweakGroup::Hub);
  for (ControlShape& shape : shapes) {
    const auto group = groupOf(shape.kind);
    if (!group) {
      continue;
    }
    const ControlTweak tweak = combined(tweaks, shape.kind, *group);
    if (*group == TweakGroup::Hub) {
      // The cluster grows around the hub, so its buttons keep their gaps at another size.
      shape.fieldCenter = hubCenter + (shape.fieldCenter - hubCenter) * hubGroup.scale;
    }
    shape.fieldCenter += tweak.offset * unit;
    shape.size *= tweak.scale;
    if (*group == TweakGroup::Pills) {
      shape.menuCenter = shape.fieldCenter;
    }
  }
}

glm::vec2 tweakedStickRest(glm::vec2 rest, const OrientationTweaks& tweaks, float unit) {
  return rest + tweaks.group(TweakGroup::Stick).offset * unit;
}

std::string tweaksText(const TouchLayoutTweaks& tweaks) {
  std::string out{TextVersion};
  writeOrientation(out, LandscapeTag, tweaks.landscape);
  writeOrientation(out, PortraitTag, tweaks.portrait);
  return out;
}

std::optional<TouchLayoutTweaks> parseTweaks(std::string_view text) {
  Reader reader{text};
  TouchLayoutTweaks tweaks;
  if (reader.word() != TextVersion || !reader.orientation(LandscapeTag, tweaks.landscape) ||
      !reader.orientation(PortraitTag, tweaks.portrait) || reader.word()) {
    return std::nullopt;
  }
  return tweaks;
}

bool TouchLayoutEditor::press(glm::vec2 point, const std::vector<ControlShape>& shapes,
                              glm::vec2 stickRest, float reach, glm::vec2 window) {
  const OrientationTweaks& tweaks = tweaks_.forWindow(window.x, window.y);
  float best = std::numeric_limits<float>::max();
  std::optional<TweakTarget> found;
  for (const ControlShape& shape : shapes) {
    const auto group = groupOf(shape.kind);
    if (!group || shape.kind == ControlKind::FanItem) {
      continue;
    }
    const glm::vec2 half = shape.size * 0.5F + glm::vec2{reach};
    const glm::vec2 away = glm::abs(point - shape.fieldCenter);
    if (away.x > half.x || away.y > half.y) {
      continue;
    }
    if (const float distance = glm::length(point - shape.fieldCenter); distance < best) {
      best = distance;
      found = TweakTarget{.group = *group,
                          .own = tweaks.isSplit(*group) ? std::optional{shape.kind} : std::nullopt};
    }
  }
  if (!found && glm::length(point - stickRest) <= reach * 3.0F) {
    found = TweakTarget{.group = TweakGroup::Stick, .own = std::nullopt};
  }
  if (!found) {
    return false;
  }
  picked_ = found;
  dragging_ = true;
  return true;
}

ControlTweak* TouchLayoutEditor::pickedTweak(glm::vec2 window) {
  if (!picked_) {
    return nullptr;
  }
  OrientationTweaks& tweaks = tweaks_.forWindow(window.x, window.y);
  return picked_->own ? tweaks.ownOf(*picked_->own) : &tweaks.group(picked_->group);
}

void TouchLayoutEditor::drag(glm::vec2 delta, float unit, glm::vec2 window) {
  ControlTweak* tweak = dragging_ && unit > 0.0F ? pickedTweak(window) : nullptr;
  if (tweak == nullptr) {
    return;
  }
  tweak->offset = glm::clamp(tweak->offset + delta / unit, glm::vec2{-MaxOffsetUnits},
                             glm::vec2{MaxOffsetUnits});
}

void TouchLayoutEditor::resize(int steps, glm::vec2 window) {
  if (ControlTweak* tweak = pickedTweak(window)) {
    const float scale = tweak->scale + (static_cast<float>(steps) * TweakScaleStep);
    tweak->scale = std::clamp(std::round(scale * 10.0F) / 10.0F, MinTweakScale, MaxTweakScale);
  }
}

void TouchLayoutEditor::toggleSplit(glm::vec2 window) {
  if (!picked_ || picked_->group == TweakGroup::Stick) {
    return;
  }
  OrientationTweaks& tweaks = tweaks_.forWindow(window.x, window.y);
  bool& split = tweaks.split.at(static_cast<std::size_t>(picked_->group));
  split = !split;
  if (!split) {
    for (const ControlKind kind : SplitKinds) {
      if (groupOf(kind) == picked_->group) {
        *tweaks.ownOf(kind) = {};
      }
    }
    picked_->own.reset();
  }
}

void TouchLayoutEditor::reset(glm::vec2 window) {
  tweaks_.forWindow(window.x, window.y) = {};
  picked_.reset();
}

} // namespace dwe::input::touch
