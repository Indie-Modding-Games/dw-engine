#include "touch_controls.hpp"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <tuple>
#include <utility>
#include <variant>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app {

namespace {

using platform::GamepadButton;

// The shape of a button, in units of the layout's size.
struct Shape {
  GamepadButton button;
  glm::vec2 center;
  glm::vec2 size;
  glm::vec4 tint;
  std::string command{};
  // Where it sits while a menu (or anything that is not the field) is up; unset (negative) = where
  // it sits in the field.
  glm::vec2 menu{-1.0F};
};

constexpr glm::vec4 Plain{1.0F, 1.0F, 1.0F, 1.0F};
// The face buttons wear the colors and the symbols of a PlayStation pad: the bottom one confirms,
// the right one cancels.
constexpr glm::vec4 Confirm{0.45F, 0.65F, 1.0F, 1.0F};
constexpr glm::vec4 Cancel{1.0F, 0.45F, 0.45F, 1.0F};
constexpr glm::vec4 Triangle{0.5F, 0.95F, 0.6F, 1.0F};
// The stick reaches this many units from where the finger landed; a push shorter than WalkReach of
// that walks.
constexpr float StickUnits = 1.5F;
constexpr float StickDeadzone = 0.12F;
constexpr float WalkReach = 0.75F;

// A finger's reach past a button's edge, in units: the buttons are used by feel.
constexpr float ReachUnits = 0.15F;
// The room between two buttons, in units: at least both reaches (2 * ReachUnits), so no finger can
// mean two buttons.
constexpr float GapUnits = 0.35F;
// The least unit, as a part of the width, in a window taller than wide.
constexpr float PortraitUnit = 0.1F;
// The buttons after a few seconds without a touch, and the time they take to get there.
constexpr float RestingOpacity = 0.4F;
constexpr std::uint64_t IdleMs = 3000;
constexpr float FadeMs = 800.0F;
// How fast a button's glow follows a press, per second.
constexpr float GlowSpeed = 14.0F;

// A short tick under the finger, as an Android button gives.
void tick() {
#ifdef __ANDROID__
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return;
  }
  jclass type = env->GetObjectClass(activity);
  if (jmethodID method = env->GetMethodID(type, "tick", "()V"); method != nullptr) {
    env->CallVoidMethod(activity, method);
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
#endif
}

// ---- The shapes, as signed distances over [-1, 1] x [-1, 1] (negative inside), drawn into
// textures. ----

using Distance = std::function<float(glm::vec2)>;

float toSegment(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
  const glm::vec2 pa = p - a;
  const glm::vec2 ba = b - a;
  const float t = std::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0F, 1.0F);
  return glm::length(pa - ba * t);
}

// A stroke along a chain of points.
float stroke(glm::vec2 p, std::initializer_list<glm::vec2> points, float width) {
  float best = 1.0e9F;
  const glm::vec2* previous = nullptr;
  for (const glm::vec2& point : points) {
    if (previous != nullptr) {
      best = std::min(best, toSegment(p, *previous, point));
    }
    previous = &point;
  }
  return best - width;
}

float roundedBox(glm::vec2 p, float half, float radius) {
  const glm::vec2 q = glm::abs(p) - glm::vec2{half - radius};
  return glm::length(glm::max(q, glm::vec2{0.0F})) + std::min(std::max(q.x, q.y), 0.0F) - radius;
}

float chevron(glm::vec2 p) {
  return stroke(p, {{-0.5F, 0.25F}, {0.0F, -0.3F}, {0.5F, 0.25F}}, 0.13F);
}

core::Result<render::TextureId> makeShape(render::Renderer& renderer, const Distance& distance) {
  constexpr int Size = 128;
  std::vector<std::byte> pixels(static_cast<std::size_t>(Size) * Size * 4);
  for (int y = 0; y < Size; ++y) {
    for (int x = 0; x < Size; ++x) {
      const glm::vec2 p{(static_cast<float>(x) + 0.5F) / Size * 2.0F - 1.0F,
                        (static_cast<float>(y) + 0.5F) / Size * 2.0F - 1.0F};
      // One pixel is 2 / Size of a unit: a pixel-wide ramp makes the edge smooth.
      const float coverage = std::clamp(0.5F - distance(p) * (Size / 2.0F), 0.0F, 1.0F);
      const auto alpha = static_cast<std::byte>(std::lround(coverage * 255.0F));
      std::byte* pixel =
          &pixels[(static_cast<std::size_t>(y) * Size + static_cast<std::size_t>(x)) * 4];
      pixel[0] = pixel[1] = pixel[2] = std::byte{255};
      pixel[3] = alpha;
    }
  }
  return renderer.createTexture({Size, Size}, pixels);
}

} // namespace

platform::Event TouchControls::connected() {
  return platform::GamepadConnected{
      .id = PadId, .family = platform::GamepadFamily::Touch, .name = "Touch controls"};
}

void TouchControls::layout(float windowWidth, float windowHeight) {
  const bool partial = area_.z > 0.0F && area_.w > 0.0F;
  const glm::vec2 origin = partial ? glm::vec2{area_.x, area_.y} : glm::vec2{0.0F};
  const float width = partial ? area_.z : windowWidth;
  const float height = partial ? area_.w : windowHeight;
  windowWidth_ = windowWidth;
  windowHeight_ = windowHeight;
  if (width == width_ && height == height_ && area_ == laidArea_ && scale_ == laidScale_ &&
      !controls_.empty()) {
    return;
  }
  width_ = width;
  height_ = height;
  laidArea_ = area_;
  laidScale_ = scale_;
  // One unit is a button's side: the screen's height decides on a phone held wide, its width on a
  // narrow window.
  float unit = std::min(height * 0.12F, width * 0.075F);
  // Held upright the width is the short side: the buttons keep a size a thumb can hit (a round one
  // a 48 dp target).
  if (height > width) {
    unit = std::max(unit, width * PortraitUnit);
  }
  unit *= scale_;
  reach_ = unit * ReachUnits;
  const float margin = unit * 0.5F;
  const glm::vec2 big{unit * 1.9F, unit * 1.9F};
  const glm::vec2 round{unit * 1.2F, unit * 1.2F};
  const float gapBetween = unit * GapUnits;
  // The hub (the partner's device) sits low on the right; the fan opens from it, up and to the
  // left.
  const glm::vec2 hub{
      std::min(width * 0.91F, width - margin - big.x * 0.5F),
      std::min(height * 0.7F,
               height - margin - big.y * 0.5F)}; // clear of the HUD's bars at the corner
  // The second big place: right above the hub, clear of Back (at its left) and of the fan (which
  // opens up and left). The contextual bubble and the hub swap with each other here, and the
  // tamer's bag in a fight sits in it.
  const glm::vec2 bubbleSize = round * 1.2F;
  const glm::vec2 slot{hub.x, hub.y - big.y * 0.5F - gapBetween - bubbleSize.y * 0.5F};
  // Over a menu the buttons go to the bottom row of the window, where the menus keep their help bar
  // and the lists end above: the hub in the corner, Back at its left, then the menu's own actions
  // further left.
  const float rowY = height - unit * 0.3F - big.y * 0.5F;
  const glm::vec2 hubMenu{hub.x, rowY};
  const float backLeftOfHub = big.x * 0.5F + gapBetween + round.x * 0.5F;
  const glm::vec2 backMenu{hubMenu.x - backLeftOfHub, rowY};
  const auto menuSlot = [&](int index) {
    return glm::vec2{backMenu.x - static_cast<float>(index + 1) * (round.x + gapBetween), rowY};
  };
  // The bag is bigger than the actions: its centre is further so the gap to Back is the same.
  const glm::vec2 bagMenu{backMenu.x - (round.x + bubbleSize.x) * 0.5F - gapBetween, rowY};
  const glm::vec2 shoulder{unit * 1.7F, unit * 0.8F};
  // Select and Start are small, but a finger reaches past them by ReachUnits: 0.9 + 2 * 0.15 units
  // is a 48 dp target.
  const glm::vec2 small{unit * 1.4F, unit * 0.9F};
  // Select and Start sit together at the top's middle, the map pill just left of them: the corners
  // belong to the HUD (the clock, the minimap and the area's name), which the pills would cover.
  const float gap = gapBetween;
  const float pairLeft = (width - (small.x * 2.0F + gap)) * 0.5F;
  const float mapLeft = pairLeft - gap - shoulder.x;
  // The stick's resting place, where its hint is drawn and where a thumb usually lands.
  stick_.radius = unit * StickUnits;
  if (!stick_.active) {
    stick_.center = stick_.knob =
        origin + glm::vec2{margin + unit * 2.0F, height - margin - unit * 2.0F};
  }

  std::vector<Shape> shapes{
      // The hub: opens the fan in the field; over a menu (or while fishing) it is the confirm
      // button.
      {GamepadButton::South, hub, big, Confirm, "hub", hubMenu},
      // Back: only when the fan is open or a menu is, at the hub's left.
      {GamepadButton::East, glm::vec2{hub.x - backLeftOfHub, hub.y}, round, Cancel, {}, backMenu},
      // The contextual action (talk, read, take), a bubble that appears when there is something
      // near.
      {GamepadButton::South, slot, bubbleSize, Confirm},
      // In a fight: the tamer's bag (the menu button, which opens it there), above the hub (the
      // first place at its left
      // over a menu's bottom row).
      {GamepadButton::North, slot, bubbleSize, Plain, "bagfight", bagMenu},
      {GamepadButton::LeftShoulder,
       {mapLeft + shoulder.x * 0.5F, margin + shoulder.y * 0.5F},
       shoulder,
       Plain},
      {GamepadButton::Back, {pairLeft + small.x * 0.5F, margin + small.y * 0.5F}, small, Plain},
      {GamepadButton::Start,
       {pairLeft + small.x + gap + small.x * 0.5F, margin + small.y * 0.5F},
       small,
       Plain},
  };
  // The menu's own actions (the help bar's, which only a pad had): over a menu, in the bottom row;
  // which button each sends is setMenuActions'.
  for (int i = 0; i < MaxMenuActions; ++i) {
    shapes.push_back(
        {GamepadButton::North, menuSlot(i), round, Plain, menuCommand(i), menuSlot(i)});
  }
  // The fan: praise, scold, sleep, bag, partner on an arc around the hub. A command control
  // sends no gamepad event (the Guide button is only a placeholder).
  const std::pair<GamepadButton, const char*> fan[] = {{GamepadButton::Guide, "praise"},
                                                       {GamepadButton::Guide, "scold"},
                                                       {GamepadButton::Guide, "sleep"},
                                                       {GamepadButton::Guide, "bag"},
                                                       {GamepadButton::Guide, "partner"}};
  // Five items 25 degrees apart, far enough from the hub for Back (open with the fan) to stay clear
  // of the middle one and for neighbours to keep a reach's gap; the last one stays inside the
  // window's bottom (checked by the layout tests).
  constexpr float FirstAngle = 112.0F;
  constexpr float LastAngle = 207.0F;
  const float radius = unit * 4.1F;
  const glm::vec2 fanSize = round * 0.85F;
  for (std::size_t i = 0; i < std::size(fan); ++i) {
    const float angle = glm::radians(FirstAngle + (LastAngle - FirstAngle) * static_cast<float>(i) /
                                                      static_cast<float>(std::size(fan) - 1));
    shapes.push_back({fan[i].first, hub + glm::vec2{std::cos(angle), -std::sin(angle)} * radius,
                      fanSize, Plain, fan[i].second});
  }
  std::vector<Control> placed;
  placed.reserve(shapes.size());
  fieldRest_.clear();
  menuRest_.clear();
  for (const Shape& shape : shapes) {
    fieldRest_.push_back({.center = origin + shape.center, .size = shape.size});
    menuRest_.push_back(
        {.center = origin + (shape.menu.x < 0.0F ? shape.center : shape.menu), .size = shape.size});
    const auto old = std::ranges::find_if(controls_, [&](const Control& control) {
      return control.button == shape.button && control.command == shape.command;
    });
    placed.push_back(
        {.button = shape.button,
         .position = origin + shape.center - shape.size * 0.5F,
         .size = shape.size,
         .tint = shape.tint,
         .command = shape.command,
         .pressed = old != controls_.end() && old->pressed,
         .glow = old != controls_.end() ? old->glow : 0.0F,
         .menuButtonHeld = old != controls_.end() ? old->menuButtonHeld : std::nullopt});
  }
  controls_ = std::move(placed);
  placement_.reset();
  refreshPlacement();
}

void TouchControls::refreshPlacement() {
  if (controls_.empty()) {
    return;
  }
  // Where the buttons sit: the field's places, the same with the bubble and the hub swapped, or the
  // menu's bottom row.
  const Placement mode = !careShown_                                  ? Placement::Menu
                         : (action_ != TouchAction::Praise && !open_) ? Placement::Swapped
                                                                      : Placement::Field;
  if (placement_ == mode) {
    return;
  }
  placement_ = mode;
  const auto isHub = [](const Control& control) {
    return control.button == GamepadButton::South && control.command == "hub";
  };
  const auto isBubble = [](const Control& control) {
    return control.button == GamepadButton::South && control.command.empty();
  };
  const auto indexOf = [&](const auto& which) {
    return static_cast<std::size_t>(std::ranges::find_if(controls_, which) - controls_.begin());
  };
  const std::size_t hubIndex = indexOf(isHub);
  const std::size_t bubbleIndex = indexOf(isBubble);
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    std::size_t from = i;
    if (mode == Placement::Swapped && i == hubIndex) {
      from = bubbleIndex;
    } else if (mode == Placement::Swapped && i == bubbleIndex) {
      from = hubIndex;
    }
    const Placing& put = mode == Placement::Menu ? menuRest_[from] : fieldRest_[from];
    controls_[i].size = put.size;
    controls_[i].position = put.center - put.size * 0.5F;
  }
}

std::string TouchControls::menuCommand(int index) {
  return "menu" + std::to_string(index);
}

std::vector<GamepadButton>
TouchControls::buttonsOfActions(const input::ActionMap& map,
                                const std::vector<std::string>& actions) {
  // The buttons a menu can ask for, in the order they get a place in the bottom row.
  constexpr GamepadButton Order[] = {GamepadButton::RightShoulder, GamepadButton::LeftShoulder,
                                     GamepadButton::West, GamepadButton::North};
  std::vector<GamepadButton> wanted;
  for (const std::string& action : actions) {
    for (const input::Binding& binding : map.bindings(action)) {
      if (const auto* button = std::get_if<input::GamepadButtonBinding>(&binding)) {
        if (std::ranges::find(Order, button->button) != std::end(Order) &&
            std::ranges::find(wanted, button->button) == wanted.end()) {
          wanted.push_back(button->button);
        }
        break;
      }
    }
  }
  std::vector<GamepadButton> sorted;
  for (const GamepadButton button : Order) {
    if (std::ranges::find(wanted, button) != wanted.end()) {
      sorted.push_back(button);
    }
  }
  return sorted;
}

int TouchControls::menuIndex(const Control& control) {
  if (control.button != GamepadButton::North || !control.command.starts_with("menu")) {
    return -1;
  }
  return std::atoi(control.command.c_str() + 4);
}

bool TouchControls::isFanItem(const Control& control) {
  return (control.button == GamepadButton::Guide && control.command != "hub") ||
         (control.button == GamepadButton::North && control.command.empty());
}

bool TouchControls::active(const Control& control) const {
  // In the DS format the pills (map, select, start) are gone from the panel: the hinge takes them.
  if ((panelMenu_ || (area_.z > 0.0F && area_.w > 0.0F)) &&
      (control.button == GamepadButton::LeftShoulder || control.button == GamepadButton::Back ||
       control.button == GamepadButton::Start)) {
    return false;
  }
  if (const int menu = menuIndex(control); menu >= 0) {
    // Only over a menu that has such an action (not in the DS panel, which has its own entries, nor
    // in a fight).
    return static_cast<std::size_t>(menu) < menuActions_.size() && !careShown_ && !battle_ &&
           !(area_.z > 0.0F && area_.w > 0.0F);
  }
  if (control.command == "hub") {
    // In the DS format the field has no hub: care and the entries are the panel's, and the
    // contextual button (talk, fish, take) is the one that shows when there is something to do.
    // Over a menu the hub is the confirm button.
    return !(area_.z > 0.0F && area_.w > 0.0F && careShown_);
  }
  if (control.command == "bagfight") {
    return battle_;
  }
  if (control.button == GamepadButton::East) {
    return open_ || !careShown_;
  }
  if (control.button == GamepadButton::South) {
    return careShown_ && action_ != TouchAction::Praise && !open_;
  }
  if (isFanItem(control)) {
    // In the DS format the panel holds the care, bag, partner and menu entries: there is no fan.
    return open_ && careShown_ && !(area_.z > 0.0F && area_.w > 0.0F);
  }
  // The island map is for walking or running in the world: not in a training course, a fight,
  // fishing or a menu (the title included), which is where the care buttons are not shown either.
  if (control.button == GamepadButton::LeftShoulder) {
    // There is no map button in any format: a touch on the minimap opens the map (game.cpp).
    return false;
  }
  return true;
}

int TouchControls::controlAt(glm::vec2 point) const {
  int best = -1;
  float bestDistance = 0.0F;
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    const Control& control = controls_[i];
    if (!active(control)) {
      continue;
    }
    const glm::vec2 low = control.position - glm::vec2{reach_};
    const glm::vec2 high = control.position + control.size + glm::vec2{reach_};
    if (point.x < low.x || point.y < low.y || point.x > high.x || point.y > high.y) {
      continue;
    }
    // Where the reaches of two buttons overlap, the nearer center wins.
    const glm::vec2 offset = point - (control.position + control.size * 0.5F);
    const float distance = offset.x * offset.x + offset.y * offset.y;
    if (best < 0 || distance < bestDistance) {
      best = static_cast<int>(i);
      bestDistance = distance;
    }
  }
  return best;
}

void TouchControls::setPressed(int index, bool down, std::vector<platform::Event>& out) {
  Control& control = controls_[static_cast<std::size_t>(index)];
  if (control.pressed == down) {
    return;
  }
  control.pressed = down;
  if (down) {
    tick();
  }
  if (const int menu = menuIndex(control); menu >= 0) {
    // The menu's own action: the button of the pad it stands for.
    if (down && static_cast<std::size_t>(menu) < menuActions_.size()) {
      control.menuButtonHeld = menuActions_[static_cast<std::size_t>(menu)];
      out.emplace_back(platform::GamepadButtonChanged{
          .id = PadId, .button = *control.menuButtonHeld, .down = true});
    } else if (!down && control.menuButtonHeld) {
      out.emplace_back(platform::GamepadButtonChanged{
          .id = PadId, .button = *control.menuButtonHeld, .down = false});
      control.menuButtonHeld.reset();
    }
    return;
  }
  if (control.command == "hub") {
    // Over a menu (or while fishing) the hub is the confirm button; in the field it opens and
    // closes the fan.
    if (down) {
      // (In the DS format the hub is always the action button: the fan's entries are the panel's.)
      hubAsConfirm_ = !careShown_ || (area_.z > 0.0F && area_.w > 0.0F);
      if (!hubAsConfirm_) {
        open_ = !open_;
        return;
      }
    } else if (!hubAsConfirm_) {
      return;
    }
    out.emplace_back(platform::GamepadButtonChanged{
        .id = PadId, .button = platform::GamepadButton::South, .down = down});
    return;
  }
  if (control.button == platform::GamepadButton::East && !down && backAsClose_) {
    backAsClose_ = false;
    return;
  }
  if (control.button == platform::GamepadButton::East && down && open_ && careShown_) {
    // Back also puts the fan away.
    open_ = false;
    backAsClose_ = true;
    return;
  }
  if (down && isFanItem(control)) {
    open_ = false;
  }
  if (!control.command.empty() && control.command != "bagfight") {
    if (down) {
      commands_.push_back(control.command);
    }
    return;
  }
  out.emplace_back(
      platform::GamepadButtonChanged{.id = PadId, .button = control.button, .down = down});
}

void TouchControls::moveStick(glm::vec2 point, std::vector<platform::Event>& out) {
  const glm::vec2 offset = point - stick_.center;
  const float reach = glm::length(offset);
  const float push = std::min(reach / stick_.radius, 1.0F);
  stick_.knob = reach > stick_.radius ? stick_.center + offset / reach * stick_.radius : point;
  // Past a margin the whole stick follows the finger, so the thumb never runs out of room.
  if (reach > stick_.radius * 1.4F) {
    stick_.center += offset / reach * (reach - stick_.radius * 1.4F);
  }
  glm::vec2 axes{0.0F};
  if (push > StickDeadzone) {
    axes = offset / reach;
  }
  // A short push walks (the walk action is the stick's click); a push to the stop runs.
  const bool walk = push > StickDeadzone && push < WalkReach;
  if (axes.x != sentAxes_.x) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = PadId, .axis = platform::GamepadAxis::LeftX, .value = axes.x});
  }
  if (axes.y != sentAxes_.y) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = PadId, .axis = platform::GamepadAxis::LeftY, .value = axes.y});
  }
  sentAxes_ = axes;
  if (walk != sentWalk_) {
    out.emplace_back(platform::GamepadButtonChanged{
        .id = PadId, .button = platform::GamepadButton::LeftStick, .down = walk});
    sentWalk_ = walk;
  }
}

void TouchControls::releaseStick(std::vector<platform::Event>& out) {
  if (stickFinger_) {
    stickFinger_.reset();
    stick_.active = false;
    // Back to the resting place on the next layout.
    width_ = 0.0F;
  }
  if (sentAxes_.x != 0.0F) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = PadId, .axis = platform::GamepadAxis::LeftX, .value = 0.0F});
  }
  if (sentAxes_.y != 0.0F) {
    out.emplace_back(platform::GamepadAxisMoved{
        .id = PadId, .axis = platform::GamepadAxis::LeftY, .value = 0.0F});
  }
  if (sentWalk_) {
    out.emplace_back(platform::GamepadButtonChanged{
        .id = PadId, .button = platform::GamepadButton::LeftStick, .down = false});
  }
  sentAxes_ = {};
  sentWalk_ = false;
}

void TouchControls::handle(const SDL_Event& event, std::vector<platform::Event>& out) {
  refreshPlacement();
  if (controls_.empty()) {
    return;
  }
  const auto refresh = [&] {
    for (std::size_t i = 0; i < controls_.size(); ++i) {
      const bool held = std::ranges::any_of(
          fingers_, [&](const auto& finger) { return finger.second == static_cast<int>(i); });
      setPressed(static_cast<int>(i), held, out);
    }
  };
  switch (event.type) {
  case SDL_EVENT_FINGER_DOWN:
  case SDL_EVENT_FINGER_MOTION: {
    touched_ = true;
    const glm::vec2 point{event.tfinger.x * windowWidth_, event.tfinger.y * windowHeight_};
    if (stickFinger_ == event.tfinger.fingerID) {
      moveStick(point, out);
      break;
    }
    const int index = controlAt(point);
    if (index >= 0) {
      fingers_[event.tfinger.fingerID] = index;
    } else {
      fingers_.erase(event.tfinger.fingerID);
      // A new touch on the left half of the buttons' area (the DS format's lower half), off the
      // buttons, puts the stick under the thumb; a touch on the game's half is none of the
      // buttons'.
      const bool partial = area_.z > 0.0F && area_.w > 0.0F;
      const bool inArea = !partial || (point.y >= area_.y && point.y < area_.y + area_.w);
      // With a menu open in the panel, the stick starts only in the band under it (the rest is the
      // menu's, touched). In the DS format the stick starts only in the lower left corner of the
      // panel, so a thumb never lands on the buttons by accident.
      const bool inStickZone =
          !menuOpen_ && (partial ? (point.x < width_ * 0.3F && point.y >= area_.y + area_.w * 0.5F)
                                 : point.x < width_ * 0.5F);
      const bool inBand =
          !(panelMenu_ || panelHome_) || point.y >= area_.y + area_.w * (1.0F - MenuBandFraction);
      if (event.type == SDL_EVENT_FINGER_DOWN && !stickFinger_ && inArea && inBand && inStickZone) {
        stickFinger_ = event.tfinger.fingerID;
        stick_.active = true;
        stick_.center = stick_.knob = point;
        tick();
      }
    }
    refresh();
    break;
  }
  case SDL_EVENT_FINGER_UP:
  case SDL_EVENT_FINGER_CANCELED:
    touched_ = true;
    if (stickFinger_ == event.tfinger.fingerID) {
      releaseStick(out);
    }
    fingers_.erase(event.tfinger.fingerID);
    refresh();
    break;
  default:
    break;
  }
}

void TouchControls::releaseAll(std::vector<platform::Event>& out) {
  fingers_.clear();
  releaseStick(out);
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    setPressed(static_cast<int>(i), false, out);
  }
}

float TouchControls::opacity(std::uint64_t nowMs) {
  refreshPlacement();
  const float seconds =
      lastFrameMs_ == 0 ? 0.0F : static_cast<float>(nowMs - lastFrameMs_) / 1000.0F;
  lastFrameMs_ = nowMs;
  if (!careShown_) {
    open_ = false;
  }
  if (touched_ || holdsFinger()) {
    touched_ = false;
    lastTouchMs_ = nowMs;
  }
  for (Control& control : controls_) {
    const float target = control.pressed ? 1.0F : 0.0F;
    control.glow += (target - control.glow) * std::min(1.0F, GlowSpeed * seconds);
  }
  const auto quiet = static_cast<float>(nowMs - lastTouchMs_);
  const float fade = std::clamp((quiet - static_cast<float>(IdleMs)) / FadeMs, 0.0F, 1.0F);
  return opacityScale_ * (1.0F - fade * (1.0F - RestingOpacity));
}

core::Result<TouchControlsDrawer> TouchControlsDrawer::create(render::Renderer& renderer,
                                                              TouchControls& controls) {
  auto quads = render::QuadBatch::create(renderer);
  if (!quads) {
    return std::unexpected{quads.error()};
  }
  Glyphs glyphs{};
  const std::vector<std::pair<render::TextureId*, Distance>> shapes{
      {&glyphs.disc, [](glm::vec2 p) { return glm::length(p) - 0.96F; }},
      {&glyphs.ring, [](glm::vec2 p) { return std::abs(glm::length(p) - 0.9F) - 0.06F; }},
      {&glyphs.cross,
       [](glm::vec2 p) {
         return std::min(toSegment(p, {-0.5F, -0.5F}, {0.5F, 0.5F}),
                         toSegment(p, {-0.5F, 0.5F}, {0.5F, -0.5F})) -
                0.1F;
       }},
      {&glyphs.circle, [](glm::vec2 p) { return std::abs(glm::length(p) - 0.52F) - 0.1F; }},
      {&glyphs.triangle,
       [](glm::vec2 p) {
         return stroke(p, {{0.0F, -0.58F}, {0.55F, 0.4F}, {-0.55F, 0.4F}, {0.0F, -0.58F}}, 0.1F);
       }},
      {&glyphs.letterL,
       [](glm::vec2 p) {
         return stroke(p, {{-0.35F, -0.55F}, {-0.35F, 0.55F}, {0.45F, 0.55F}}, 0.11F);
       }},
      {&glyphs.menu,
       [](glm::vec2 p) {
         return std::min({toSegment(p, {-0.55F, -0.42F}, {0.55F, -0.42F}),
                          toSegment(p, {-0.55F, 0.0F}, {0.55F, 0.0F}),
                          toSegment(p, {-0.55F, 0.42F}, {0.55F, 0.42F})}) -
                0.09F;
       }},
      {&glyphs.back, [](glm::vec2 p) { return std::abs(roundedBox(p, 0.5F, 0.18F)) - 0.09F; }},
      // Refresh: an open circle of an arrow (270 degrees) with its head at the end.
      {&glyphs.refresh,
       [](glm::vec2 p) {
         float best = 1.0e9F;
         glm::vec2 last{};
         for (int step = 0; step <= 9; ++step) {
           const float angle = glm::radians(40.0F + 30.0F * static_cast<float>(step));
           const glm::vec2 point{std::cos(angle) * 0.5F, -std::sin(angle) * 0.5F};
           if (step > 0) {
             best = std::min(best, toSegment(p, last, point));
           }
           last = point;
         }
         best = std::min({best, toSegment(p, last, last + glm::vec2{0.3F, 0.02F}),
                          toSegment(p, last, last + glm::vec2{0.02F, -0.3F})});
         return best - 0.09F;
       }},
  };
  for (const auto& [texture, distance] : shapes) {
    auto made = makeShape(renderer, distance);
    if (!made) {
      return std::unexpected{made.error()};
    }
    *texture = *made;
  }
  return TouchControlsDrawer{std::move(*quads), renderer.whiteTexture(), controls, glyphs};
}

TouchControlsDrawer::TouchControlsDrawer(render::QuadBatch quads, render::TextureId white,
                                         TouchControls& controls, Glyphs glyphs)
    : quads_(std::move(quads)), white_(white), controls_(&controls), glyphs_(glyphs) {}

// The DS format's lower half: the panel's ground and, over the crease, the hinge strip: a dark band
// with a lighter edge on each side and a row of small notches, like the hinge of the console.
void TouchControlsDrawer::drawDsFrame(render::DrawContext& context) {
  const auto width = static_cast<float>(context.extent().width);
  const float shown = ds_.progress;
  const auto rect = [&](float x, float y, float w, float h, glm::vec4 color) {
    color.a *= shown;
    quads_.add({.position = {x, y}, .size = {w, h}, .color = color, .texture = white_});
  };
  const auto top = static_cast<float>(ds_.hingeTop);
  const auto hinge = static_cast<float>(ds_.hingeHeight);
  rect(0.0F, static_cast<float>(ds_.panelTop), width, static_cast<float>(ds_.panelHeight),
       {0.05F, 0.07F, 0.13F, 1.0F});
  rect(0.0F, top, width, hinge, {0.02F, 0.03F, 0.06F, 1.0F});
  const float edge = std::max(2.0F, hinge * 0.14F);
  rect(0.0F, top, width, edge, {0.35F, 0.55F, 0.85F, 1.0F});
  rect(0.0F, top + hinge - edge, width, edge, {0.35F, 0.55F, 0.85F, 1.0F});
  const float notch = hinge * 0.34F;
  const float step = notch * 2.6F;
  for (float x = step; x < width - step; x += step) {
    rect(x, top + (hinge - notch) * 0.5F, notch * 1.6F, notch, {0.12F, 0.2F, 0.35F, 1.0F});
  }
}

// A small battery in the top left corner: an outline, a nub and a fill by the charge (green, amber
// under 30 %, red under 15 %, blue while charging).
void TouchControlsDrawer::drawBattery(render::DrawContext& context) {
  if (battery_ < 0) {
    return;
  }
  const bool charging = battery_ >= 1000;
  const float level = static_cast<float>(battery_ % 1000) / 100.0F;
  const auto width = static_cast<float>(context.extent().width);
  const auto height = static_cast<float>(context.extent().height);
  const float h = std::clamp(std::min(width, height) * 0.03F, 22.0F, 52.0F);
  const float w = h * 1.9F;
  const float line = std::max(2.0F, h * 0.09F);
  const glm::vec2 at{h * 0.9F, h * 0.7F};
  const glm::vec4 white{1.0F, 1.0F, 1.0F, 0.85F};
  const auto rect = [&](float x, float y, float rw, float rh, glm::vec4 color) {
    quads_.add(
        {.position = {at.x + x, at.y + y}, .size = {rw, rh}, .color = color, .texture = white_});
  };
  rect(-line * 1.5F, -line * 1.5F, w + line * 3.0F, h + line * 3.0F, {0.0F, 0.0F, 0.0F, 0.35F});
  rect(0.0F, 0.0F, w, line, white);
  rect(0.0F, h - line, w, line, white);
  rect(0.0F, 0.0F, line, h, white);
  rect(w - line, 0.0F, line, h, white);
  rect(w, h * 0.3F, line * 1.8F, h * 0.4F, white);
  glm::vec4 fill{0.35F, 0.85F, 0.4F, 0.95F};
  if (charging) {
    fill = {0.35F, 0.7F, 1.0F, 0.95F};
  } else if (level < 0.15F) {
    fill = {0.95F, 0.25F, 0.2F, 0.95F};
  } else if (level < 0.30F) {
    fill = {0.98F, 0.75F, 0.2F, 0.95F};
  }
  const float inner = (w - line * 4.0F) * std::clamp(level, 0.0F, 1.0F);
  rect(line * 2.0F, line * 2.0F, inner, h - line * 4.0F, fill);
}

void TouchControlsDrawer::draw(render::DrawContext& context) {
  if (frameOnly_) {
    if (ds_.active) {
      quads_.clear();
      drawDsFrame(context);
      quads_.draw(context);
    }
    return;
  }
  if (!visible_) {
    quads_.clear();
    drawBattery(context);
    quads_.draw(context);
    return;
  }
  controls_->layout(static_cast<float>(context.extent().width),
                    static_cast<float>(context.extent().height));
  const float opacity = controls_->opacity(SDL_GetTicks());
  quads_.clear();
  drawBattery(context);

  const auto put = [&](glm::vec2 center, glm::vec2 size, render::TextureId texture,
                       glm::vec4 color) {
    color.a *= opacity;
    quads_.add(
        {.position = center - size * 0.5F, .size = size, .color = color, .texture = texture});
  };
  // A pill: two round ends and the stretch between them (a column of the disc, stretched).
  const auto pill = [&](glm::vec2 center, glm::vec2 size, glm::vec4 color) {
    color.a *= opacity;
    const float cap = size.y * 0.5F;
    const glm::vec2 low = center - size * 0.5F;
    quads_.add({.position = low,
                .size = {cap, size.y},
                .uvMax = {0.5F, 1.0F},
                .color = color,
                .texture = glyphs_.disc});
    quads_.add({.position = {low.x + size.x - cap, low.y},
                .size = {cap, size.y},
                .uvMin = {0.5F, 0.0F},
                .color = color,
                .texture = glyphs_.disc});
    quads_.add({.position = {low.x + cap, low.y},
                .size = {size.x - cap * 2.0F, size.y},
                .uvMin = {0.5F, 0.0F},
                .uvMax = {0.5F, 1.0F},
                .color = color,
                .texture = glyphs_.disc});
  };

  const auto find = [&](GamepadButton button) -> const TouchControls::Control* {
    for (const TouchControls::Control& control : controls_->controls()) {
      if (control.button == button) {
        return &control;
      }
    }
    return nullptr;
  };
  const auto centerOf = [](const TouchControls::Control& c) { return c.position + c.size * 0.5F; };

  // The stick: a ring where it rests (a faint hint) or where the thumb landed, and a knob that
  // follows the finger.
  if (controls_->stickShown()) {
    const TouchControls::Stick& stick = controls_->stick();
    const float diameter = stick.radius * 2.0F;
    put(stick.center, glm::vec2{diameter}, glyphs_.disc,
        {1.0F, 1.0F, 1.0F, stick.active ? 0.12F : 0.06F});
    put(stick.center, glm::vec2{diameter}, glyphs_.ring,
        {1.0F, 1.0F, 1.0F, stick.active ? 0.35F : 0.18F});
    put(stick.knob, glm::vec2{stick.radius * 0.8F}, glyphs_.disc,
        {1.0F, 1.0F, 1.0F, stick.active ? 0.55F : 0.22F});
  }

  // The face buttons: a disc in the button's color with its symbol, shrinking a little under the
  // finger. The fan, the contextual bubble, back and the hub (drawn last, over the rest): a plate
  // with the game's own icon.
  const auto iconOf = [&](const TouchControls::Control& control) -> std::size_t {
    if (control.command == "hub") {
      if (controls_->careShown()) {
        return 9; // the character's head (the original's menu icon)
      }
      // Idle, the hub opens the digivice fan: it wears the character's head (the menu's icon).
      return controls_->action() == TouchAction::Praise
                 ? 9
                 : static_cast<std::size_t>(controls_->action());
    }
    if (control.command == "bagfight")
      return 6;
    if (control.command == "praise")
      return 0;
    if (control.command == "scold")
      return 4;
    if (control.command == "sleep")
      return 5;
    if (control.command == "bag")
      return 6;
    if (control.command == "partner")
      return 10;
    switch (control.button) {
    case GamepadButton::East:
      return 8;
    case GamepadButton::North:
      return 9;
    default:
      return static_cast<std::size_t>(controls_->action());
    }
  };
  const auto drawRound = [&](const TouchControls::Control& control) {
    const float scale = 0.94F - 0.1F * control.glow;
    const bool hub = control.command == "hub";
    if (const int menu = TouchControls::menuIndex(control); menu >= 0) {
      put(centerOf(control), control.size * scale, glyphs_.disc,
          {1.0F, 1.0F, 1.0F, 0.16F + 0.3F * control.glow});
      put(centerOf(control), control.size * scale, glyphs_.ring, {1.0F, 1.0F, 1.0F, 0.45F});
      const GamepadButton button = controls_->menuActions()[static_cast<std::size_t>(menu)];
      const glm::vec2 inner = control.size * scale * 0.62F;
      if (button == GamepadButton::West && hasIcons_) {
        put(centerOf(control), inner * 1.2F, icons_[9], {1.0F, 1.0F, 1.0F, 0.92F});
      } else if (button == GamepadButton::LeftShoulder) {
        put(centerOf(control), inner, glyphs_.letterL, {1.0F, 1.0F, 1.0F, 0.9F});
      } else if (button == GamepadButton::North) {
        put(centerOf(control), inner, glyphs_.menu, {1.0F, 1.0F, 1.0F, 0.9F});
      } else {
        // The right shoulder (refresh the list, the next tab): the circling arrow.
        put(centerOf(control), inner, glyphs_.refresh, {1.0F, 1.0F, 1.0F, 0.9F});
      }
      return;
    }
    const glm::vec3 tint = hub ? glm::vec3{control.tint} : glm::vec3{1.0F};
    put(centerOf(control), control.size * scale, glyphs_.disc,
        {tint, (hub ? 0.2F : 0.16F) + 0.3F * control.glow});
    put(centerOf(control), control.size * scale, glyphs_.ring, {tint, hub ? 0.7F : 0.45F});
    if (hasIcons_) {
      put(centerOf(control), control.size * scale * (hub ? 0.78F : 0.7F), icons_[iconOf(control)],
          {1.0F, 1.0F, 1.0F, 0.92F});
    }
  };
  for (const bool hubPass : {false, true}) {
    for (const TouchControls::Control& control : controls_->controls()) {
      const bool isPill = control.button == GamepadButton::LeftShoulder ||
                          control.button == GamepadButton::Back ||
                          control.button == GamepadButton::Start;
      if (isPill || (control.command == "hub") != hubPass || !controls_->active(control)) {
        continue;
      }
      drawRound(control);
    }
  }

  // The shoulders and the two small ones: pills with a letter or a sign.
  const std::tuple<GamepadButton, render::TextureId, float> pills[] = {
      {GamepadButton::LeftShoulder, glyphs_.letterL, 0.55F},
      {GamepadButton::Back, glyphs_.back, 0.6F},
      {GamepadButton::Start, glyphs_.menu, 0.6F},
  };
  for (const auto& [button, symbol, fill] : pills) {
    if (const auto* control = find(button); control != nullptr && controls_->active(*control)) {
      const float scale = 1.0F - 0.06F * control->glow;
      pill(centerOf(*control), control->size * scale,
           {1.0F, 1.0F, 1.0F, 0.16F + 0.3F * control->glow});
      if (button == GamepadButton::LeftShoulder && hasIcons_) {
        // The shoulder opens the island map: it wears the map.
        put(centerOf(*control), glm::vec2{control->size.y * 0.95F}, icons_[7],
            {1.0F, 1.0F, 1.0F, 0.85F + 0.15F * control->glow});
        continue;
      }
      put(centerOf(*control), glm::vec2{control->size.y * fill * 1.5F}, symbol,
          {1.0F, 1.0F, 1.0F, 0.7F + 0.3F * control->glow});
    }
  }
  quads_.draw(context);
}

} // namespace dwe::app
