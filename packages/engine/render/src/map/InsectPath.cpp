#include <map/InsectPath.hpp>
#include <map/InsectWander.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace dwe::render {

namespace {

constexpr double Circle = 2.0 * std::numbers::pi;

// The chances of an insect, each a few numbers from the next: some take two or three.
enum InsectChoice : std::uint32_t {
  ActChoice = 1,
  ActKind,
  RestChoice,
  AwayPlace,
  AwayStray = 6,
  RoundAngle = 9,
  RoundRadius,
  RoundJitter,
  FlyPlace = 14,
  FlapChoice = 17,
  BeatStray,
  HoverStray,
  HoverStrayUp,
  FlyLeg,
  FirstBeat,
  SitsWings,
  SitsAhead,
};

struct InsectMoment {
  const assets::MapInsects& insects;
  InsectChance chance;
  std::int32_t index = 0;
};

// What an insect does for a while: how far it is into sitting down, or into going away.
struct InsectAct {
  std::int64_t number = 0;
  double sits = 0.0;
  double leaves = 0.0;
};

struct ActStyle {
  // About how long each lasts, and how long it takes to sit down or to go.
  double length = 9.0;
  double turn = 1.1;
  // How many of them it spends sitting, and how many away.
  double sitting = 0.0;
  double away = 0.0;
};

InsectAct actAt(const InsectMoment& moment, const ActStyle& style, double seconds) {
  const auto leg = moment.chance.legAt(ActChoice, seconds, style.length);
  const double kind = moment.chance.pick(ActKind, leg.number);
  const double into = eased(std::min(seconds - leg.from, leg.until - seconds) / style.turn);
  const bool canSit = !moment.insects.rests.empty();
  const double sitting = canSit ? style.sitting : 0.0;
  return {.number = leg.number,
          .sits = kind < sitting ? into : 0.0,
          .leaves = kind >= sitting && kind < sitting + style.away ? into : 0.0};
}

// A place to sit that no other of the group takes, where there are enough.
glm::dvec2 restOf(const InsectMoment& moment, std::int64_t act) {
  const auto& rests = moment.insects.rests;
  if (rests.empty()) {
    return glm::dvec2{moment.insects.at};
  }
  const auto count = static_cast<std::size_t>(moment.insects.count);
  const auto own = static_cast<std::size_t>(moment.index);
  if (rests.size() < count) {
    const glm::dvec2 beside = moment.chance.place(RestChoice, 0) * 2.0;
    return glm::dvec2{rests[own % rests.size()]} + beside;
  }
  const std::size_t choices = (rests.size() - own + count - 1) / count;
  const auto choice =
      static_cast<std::size_t>(moment.chance.pick(RestChoice, act) * static_cast<double>(choices));
  return glm::dvec2{rests[own + (std::min(choice, choices - 1) * count)]};
}

glm::dvec2 withinReach(const assets::MapInsects& insects, glm::dvec2 part) {
  const double far = glm::length(part);
  return glm::dvec2{insects.at} + (part / std::max(far, 1.0) * glm::dvec2{insects.reach});
}

constexpr ActStyle MothActs{.length = 8.0, .turn = 1.0, .sitting = 0.22, .away = 0.28};

// Rounds that turn back, now wide and now against the lamp, with a sharp turn here and there.
glm::dvec2 mothPlace(const InsectMoment& moment, double seconds) {
  const InsectChance& chance = moment.chance;
  const double angle =
      Circle * (chance.pick(FirstBeat, 1) + (1.5 * chance.noise(RoundAngle, seconds / 2.3)));
  const double wide = 0.5 + (0.5 * chance.noise(RoundRadius, seconds / 0.85));
  const glm::dvec2 round =
      glm::dvec2{std::cos(angle), 0.8 * std::sin(angle)} * (0.2 + (0.34 * wide));
  const glm::dvec2 near = round + (chance.wander(RoundJitter, seconds, 0.3) * 0.13);
  const InsectAct act = actAt(moment, MothActs, seconds);
  const glm::dvec2 dark = (chance.place(AwayPlace, act.number) * 0.25) +
                          (glm::normalize(chance.place(AwayPlace, act.number) + 0.001) * 0.6) +
                          (chance.wander(AwayStray, seconds, 0.9) * 0.2);
  return glm::mix(withinReach(moment.insects, glm::mix(near, dark, act.leaves)),
                  restOf(moment, act.number), act.sits);
}

constexpr ActStyle FlyActs{.length = 5.0, .turn = 0.3, .sitting = 0.35};

// Hangs in one place, darts to another.
glm::dvec2 flyPlace(const InsectMoment& moment, double seconds) {
  constexpr double Dart = 0.3;
  const InsectChance& chance = moment.chance;
  const auto leg = chance.legAt(FlyLeg, seconds, 0.8);
  const glm::dvec2 stay =
      glm::mix(chance.place(FlyPlace, leg.number - 1) * 0.9,
               chance.place(FlyPlace, leg.number) * 0.9, eased((seconds - leg.from) / Dart));
  const glm::dvec2 hover{chance.noise(HoverStray, seconds / 0.17),
                         chance.noise(HoverStrayUp, seconds / 0.13)};
  const InsectAct act = actAt(moment, FlyActs, seconds);
  return glm::mix(withinReach(moment.insects, stay + (hover * 0.07)), restOf(moment, act.number),
                  act.sits);
}

constexpr ActStyle ButterflyActs{.length = 6.0, .turn = 1.2, .sitting = 0.3};

// A few strokes, then a glide: 0 to 1 of each.
struct Flapping {
  double strokes = 0.0;
  double lift = 0.0;
};

Flapping flappingAt(const InsectChance& chance, double seconds) {
  constexpr double Strokes = 0.65;
  constexpr double Ease = 0.12;
  const auto leg = chance.legAt(FlapChoice, seconds, 1.15);
  const double part = (seconds - leg.from) / (leg.until - leg.from);
  const double rises = eased(part / Strokes);
  const double sinks = eased((part - Strokes) / (1.0 - Strokes));
  return {.strokes = eased(std::min(part, Strokes - part) / Ease), .lift = rises - sinks};
}

glm::dvec2 butterflyPlace(const InsectMoment& moment, double seconds) {
  const InsectChance& chance = moment.chance;
  const glm::dvec2 way = chance.wander(FlyPlace, seconds, 1.7) * 0.85;
  const InsectAct act = actAt(moment, ButterflyActs, seconds);
  const glm::dvec2 lift{0.0, flappingAt(chance, seconds).lift * 3.0 / moment.insects.reach.y};
  return glm::mix(withinReach(moment.insects, way - lift), restOf(moment, act.number), act.sits);
}

constexpr ActStyle DragonflyActs{.length = 7.0, .turn = 0.6, .sitting = 0.3};

// Straight and fast to a place, and hangs there.
glm::dvec2 dragonflyPlace(const InsectMoment& moment, double seconds) {
  constexpr double Dash = 0.55;
  const InsectChance& chance = moment.chance;
  const auto leg = chance.legAt(FlyLeg, seconds, 1.9);
  const glm::dvec2 stay =
      glm::mix(chance.place(FlyPlace, leg.number - 1), chance.place(FlyPlace, leg.number),
               eased((seconds - leg.from) / Dash));
  const glm::dvec2 hover{chance.noise(HoverStray, seconds / 0.7),
                         chance.noise(HoverStrayUp, seconds / 0.5)};
  const InsectAct act = actAt(moment, DragonflyActs, seconds);
  return glm::mix(withinReach(moment.insects, (stay * 0.93) + (hover * 0.05)),
                  restOf(moment, act.number), act.sits);
}

glm::dvec2 batPlace(const InsectMoment& moment, double seconds) {
  return withinReach(moment.insects, moment.chance.wander(FlyPlace, seconds, 0.95));
}

// A kind's way, how often it beats its wings, and how high they go: the middle and how far from it.
struct InsectStyle {
  glm::dvec2 (*place)(const InsectMoment&, double);
  ActStyle acts;
  double beats = 0.0;
  double raise = 0.0;
  double stroke = 0.0;
  // How high they are when it sits, and how far it opens and closes them then.
  double sitting = 0.0;
  double breath = 0.0;
};

// By assets::MapInsectKind.
constexpr std::array InsectStyles{
    InsectStyle{.place = mothPlace,
                .acts = MothActs,
                .beats = 8.5,
                .raise = 0.35,
                .stroke = 0.85,
                .sitting = -0.12},
    InsectStyle{.place = flyPlace, .acts = FlyActs},
    InsectStyle{.place = butterflyPlace,
                .acts = ButterflyActs,
                .beats = 5.5,
                .raise = 0.45,
                .stroke = 0.85,
                .sitting = 0.8,
                .breath = 0.6},
    InsectStyle{.place = dragonflyPlace, .acts = DragonflyActs, .raise = 0.08},
    InsectStyle{.place = batPlace, .acts = {}, .beats = 4.2, .raise = 0.2, .stroke = 0.75},
};

// What a frame shows of a beat is its middle over the time the frame lasts, so a fast one is
// narrower and does not flicker.
double beatShown(double beats) {
  constexpr double FrameSeconds = 1.0 / 60.0;
  const double half = std::numbers::pi * beats * FrameSeconds;
  return half > 0.0 ? std::sin(half) / half : 1.0;
}

float raiseOf(const InsectMoment& moment, const InsectStyle& style, double sits, double seconds) {
  const InsectChance& chance = moment.chance;
  const double beat = (seconds * style.beats) + chance.pick(FirstBeat, 0) +
                      (0.8 * chance.noise(BeatStray, seconds / 0.9));
  const bool glides = moment.insects.kind == assets::MapInsectKind::Butterfly;
  const double strokes = glides ? flappingAt(chance, seconds).strokes : 1.0;
  const double flying =
      style.raise + (style.stroke * strokes * beatShown(style.beats) * std::sin(beat * Circle));
  const double sitting = style.sitting + (style.breath * chance.noise(SitsWings, seconds / 1.4));
  return static_cast<float>(std::lerp(flying, sitting, sits));
}

// Where it is going, and which way it chose to sit.
glm::vec2 aheadOf(const InsectMoment& moment, const InsectStyle& style, const InsectAct& act,
                  double seconds) {
  constexpr double Look = 0.05;
  constexpr double Slanted = 0.75;
  const glm::dvec2 way =
      (style.place(moment, seconds + Look) - style.place(moment, seconds - Look)) /
      glm::dvec2{1.0, Slanted};
  const double angle = Circle * moment.chance.pick(SitsAhead, act.number);
  const glm::dvec2 sat{std::cos(angle), std::sin(angle)};
  const glm::dvec2 ahead = way + (sat * (0.05 + act.sits));
  const double far = glm::length(ahead);
  return far > 0.0 ? glm::vec2{ahead / far} : glm::vec2{sat};
}

} // namespace

InsectPose insectAt(const assets::MapInsects& insects, std::int32_t index, double seconds) {
  const InsectMoment moment{
      .insects = insects, .chance = InsectChance{insects.at, index}, .index = index};
  const InsectStyle& style = InsectStyles.at(static_cast<std::size_t>(insects.kind));
  const InsectAct act = actAt(moment, style.acts, seconds);
  return {.pixel = style.place(moment, seconds),
          .ahead = aheadOf(moment, style, act, seconds),
          .raise = raiseOf(moment, style, act.sits, seconds),
          .sits = static_cast<float>(act.sits)};
}

} // namespace dwe::render
