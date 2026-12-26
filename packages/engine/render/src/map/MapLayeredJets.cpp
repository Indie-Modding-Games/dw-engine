#include <CoreMath.hpp>

#include <map/MapLayeredJets.hpp>
#include <map/MapLayeredPoints.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace dwe::render {

namespace {

constexpr double JetCircle = 2.0 * std::numbers::pi;
// Background pixels a second, each second.
constexpr double WaterFalls = 190.0;
constexpr double LavaFalls = 72.0;
constexpr int GobsOfThread = 18;

// What each of a jet's random numbers is for.
enum JetChance : std::uint32_t {
  ThreadSpread,
  DropStart,
  DropWidth,
  DropOpacity,
  LooseDrop,
  LooseAside,
  RingStart,
  RingTurn,
  RingOut,
  SplashStart,
  SplashTurn,
  SplashOut,
  SplashHeight,
  SplashWay,
  ThreadWaver,
};

double flight(double rises, double drops, double gravity) {
  return std::sqrt(2.0 * rises / gravity) + std::sqrt(2.0 * (rises + drops) / gravity);
}

// Where the water of a jet goes.
class JetWay {
public:
  explicit JetWay(const assets::MapJet& jet)
      : jet_{jet},
        seed_{(std::llround(jet.from.x * 8.0F) << 20) + (std::llround(jet.from.y * 8.0F) << 34)},
        rises_{jet.from.y - jet.top}, drops_{std::max(jet.to.y - jet.from.y, 0.0F)},
        gravity_{jet.lava ? LavaFalls : WaterFalls} {}

  // The wider the ring, the more threads.
  [[nodiscard]] int threads() const {
    return 5 + static_cast<int>(15.0F * std::clamp((jet_.lands.x - 3.0F) / 9.0F, 0.0F, 1.0F));
  }
  [[nodiscard]] int dropsOfThread() const { return jet_.lip ? 13 : 8; }
  // The longest a drop is in the air.
  [[nodiscard]] double life() const { return flight(rises_, drops_, gravity_); }
  [[nodiscard]] double chance(std::int64_t index, std::int64_t round, std::uint32_t which) const {
    return chanceOf(index, round + seed_, which);
  }

  struct Place {
    glm::dvec2 pixel{0.0};
    // How much of its way it has done; past 1 it has landed.
    double done = 0.0;
  };
  // Where the water that left at `born` is at `age`: a thread bends as it did when that left.
  [[nodiscard]] Place at(int thread, double born, double age) const {
    const auto waver = [&](double often, std::uint32_t which) {
      return std::sin(JetCircle * ((born * often) + chance(thread, 0, ThreadWaver + which)));
    };
    const double turn =
        JetCircle * (thread + (0.35 * waver(0.23, 0)) + (0.25 * waver(0.41, 1))) / threads();
    // Water keeps its height; lava comes in heaves.
    const double rises =
        rises_ * (jet_.lava ? 0.66 + (0.2 * waver(0.17, 2)) + (0.14 * waver(0.6, 3))
                            : 0.86 + (0.1 * waver(0.31, 2)) + (0.04 * waver(1.7, 3)));
    const double done = age / flight(rises, drops_, gravity_);
    const double up = (std::sqrt(2.0 * gravity_ * rises) * age) - (0.5 * gravity_ * age * age);
    const glm::dvec2 out =
        glm::dvec2{std::cos(turn), std::sin(turn)} * spread(done, chance(thread, 0, ThreadSpread));
    return {.pixel = glm::dvec2{jet_.from} + out - glm::dvec2{0.0, up}, .done = done};
  }
  // A place where it lands: on its ring when it goes over a rim, and else anywhere inside.
  [[nodiscard]] glm::dvec2 landing(double turn, double out) const {
    return glm::dvec2{jet_.to} +
           (glm::dvec2{std::cos(turn * JetCircle), std::sin(turn * JetCircle)} *
            glm::dvec2{jet_.lands} * (jet_.lip ? 1.0 : std::sqrt(out)));
  }

private:
  // How far out the water is; over a rim by the time it is back at the nozzle's height.
  [[nodiscard]] glm::dvec2 spread(double done, double own) const {
    const glm::dvec2 lands{jet_.lands};
    if (!jet_.lip) {
      return lands * (0.45 + (0.55 * own)) * done;
    }
    const double over = flight(rises_, 0.0, gravity_) / life();
    const glm::dvec2 lip = glm::max(glm::dvec2{*jet_.lip}, lands * over);
    return done < over ? lip * (done / over)
                       : glm::mix(lip, lands, std::min((done - over) / (1.0 - over), 1.0));
  }

  const assets::MapJet& jet_;
  std::int64_t seed_;
  double rises_;
  double drops_;
  double gravity_;
};

// A cycle that starts again with other numbers.
struct JetPhase {
  std::int64_t round = 0;
  double age = 0.0;

  static JetPhase of(double cycles) {
    const double whole = std::floor(cycles);
    return {.round = static_cast<std::int64_t>(whole), .age = cycles - whole};
  }
};

void addThread(std::vector<LayeredPoint>& water, const JetWay& way, int thread, double seconds) {
  const double life = way.life();
  const int drops = way.dropsOfThread();
  // Half the way to the next drop: they touch, and look like one thread.
  const double half = 0.5 * life / drops;
  for (int drop = 0; drop < drops; ++drop) {
    const int slot = (thread * 16) + drop;
    const JetPhase turn = JetPhase::of((seconds / life) + way.chance(thread, 0, DropStart) +
                                       ((drop + (0.5 * way.chance(slot, 1, DropStart))) / drops));
    const double age = turn.age * life;
    const double born = seconds - age;
    const JetWay::Place now = way.at(thread, born, age);
    if (now.done >= 1.0) {
      continue;
    }
    const auto own = [&](std::uint32_t which) { return way.chance(slot, turn.round, which); };
    const glm::dvec2 along = way.at(thread, born, age + half).pixel -
                             way.at(thread, born, std::max(age - half, 0.0)).pixel;
    const double ends = std::min((1.0 - now.done) * 8.0, 1.0);
    const double apart = 1.25 - (0.75 * now.done * own(LooseDrop));
    water.push_back({.pixel = now.pixel,
                     .half = {std::max(glm::length(along) * 0.5 * apart, 0.5) + 0.3,
                              (0.65 + (0.25 * own(DropWidth))) * (1.0 - (0.15 * now.done))},
                     .angle = static_cast<float>(std::atan2(along.y, along.x)),
                     .opacity = static_cast<float>(0.48 * (1.0 - (0.35 * now.done)) *
                                                   (0.55 + (0.45 * own(DropOpacity))) * ends)});
    if (own(LooseDrop) < 0.3 && now.done > 0.35) {
      const glm::dvec2 aside{(own(LooseAside) - 0.5) * 3.0 * now.done, own(DropWidth) - 0.5};
      water.push_back({.pixel = now.pixel + aside,
                       .half = glm::vec2{0.6F},
                       .opacity = static_cast<float>(0.45 * ends)});
    }
  }
}

// The ring where something landed, as it opens.
LayeredPoint ringOf(const JetWay& way, int ring, const JetPhase& turn, double wide, double flat) {
  return {.pixel = way.landing(way.chance(ring, turn.round, RingTurn),
                               way.chance(ring, turn.round, RingOut)),
          .half = {wide, wide * flat}};
}

void addRings(std::vector<LayeredPoint>& water, const JetWay& way, double seconds) {
  constexpr int Rings = 9;
  // A ring opens as flat as the water's ellipses are.
  constexpr double Flat = 0.58;
  for (int ring = 0; ring < Rings; ++ring) {
    const double life = 1.1 + (0.5 * way.chance(ring, 1, RingStart));
    const JetPhase turn = JetPhase::of((seconds / life) + way.chance(ring, 0, RingStart));
    LayeredPoint& point = water.emplace_back(ringOf(way, ring, turn, 0.6 + (2.6 * turn.age), Flat));
    point.opacity =
        static_cast<float>(0.3 * std::pow(1.0 - turn.age, 1.5) * std::min(turn.age * 6.0, 1.0));
    point.hollow = 0.55F;
  }
}

void addSplashes(std::vector<LayeredPoint>& water, const JetWay& way, double seconds) {
  constexpr double SplashLife = 0.3;
  for (int splash = 0; splash < way.threads() * 2; ++splash) {
    const JetPhase turn = JetPhase::of((seconds / SplashLife) + way.chance(splash, 0, SplashStart));
    const auto own = [&](std::uint32_t which) { return way.chance(splash, turn.round, which); };
    const double to = own(SplashWay) * JetCircle;
    const double height = 1.2 + (2.5 * own(SplashHeight));
    const double up = 4.0 * height * turn.age * (1.0 - turn.age);
    water.push_back(
        {.pixel = way.landing(own(SplashTurn), own(SplashOut)) +
                  glm::dvec2{std::cos(to) * 2.0 * turn.age, (std::sin(to) * 1.1 * turn.age) - up},
         .half = glm::vec2{0.55F},
         .opacity = static_cast<float>(0.45 * (1.0 - turn.age))});
  }
}

// From the yellow heat it comes up with to the dull red it lands with.
glm::vec3 lavaColour(double heat) {
  constexpr glm::vec3 Dull{0.36F, 0.05F, 0.01F};
  constexpr glm::vec3 Glowing{0.95F, 0.34F, 0.05F};
  constexpr glm::vec3 Hot{1.0F, 0.84F, 0.36F};
  const auto part = static_cast<float>(std::clamp(heat, 0.0, 1.0));
  return part < 0.5F ? glm::mix(Dull, Glowing, part * 2.0F)
                     : glm::mix(Glowing, Hot, (part * 2.0F) - 1.0F);
}

// One gob of lava, a streak of its own light; some have grown a crust that hides what is behind.
void addGob(std::vector<LayeredPoint>& lava, const JetWay& way, int thread, int gob,
            double seconds) {
  const int slot = (thread * 32) + gob;
  const double life = way.life();
  const JetPhase turn = JetPhase::of((seconds / life) + way.chance(thread, 0, DropStart) +
                                     ((gob + way.chance(slot, 1, DropStart)) / GobsOfThread));
  const auto own = [&](std::uint32_t which) { return way.chance(slot, turn.round, which); };
  const double age = turn.age * life;
  const double born = seconds - age;
  const JetWay::Place now = way.at(thread, born, age);
  if (now.done >= 1.0) {
    return;
  }
  const glm::dvec2 aside{(own(LooseAside) - 0.5) * (2.0 + (9.0 * now.done)),
                         (own(LooseDrop) - 0.5) * 5.0};
  const glm::dvec2 along = way.at(thread, born, age + 0.05).pixel - now.pixel;
  const double wide = 0.8 + (1.6 * own(DropWidth) * own(DropWidth));
  const double heat = 1.1 - (now.done * (0.8 + (0.5 * own(DropOpacity))));
  LayeredPoint point{.pixel = now.pixel + aside,
                     .half = {wide + (0.75 * glm::length(along)), wide},
                     .angle = static_cast<float>(std::atan2(along.y, along.x)),
                     .opacity = static_cast<float>(std::min((1.0 - now.done) * 10.0, 1.0))};
  if (own(SplashWay) < 0.3 * now.done) {
    point.colour = glm::vec4{lavaColour(heat - 0.45), 1.0F};
    lava.push_back(point);
    point.half *= 0.7F;
  }
  point.colour = glm::vec4{lavaColour(heat), 0.0F};
  lava.push_back(point);
}

// The mass that wells up at the nozzle, before it comes apart.
void addCore(std::vector<LayeredPoint>& lava, const JetWay& way, double seconds) {
  constexpr int Beads = 12;
  for (int bead = 0; bead < Beads; ++bead) {
    const double age = way.life() * 0.02 * bead;
    const glm::dvec2 first = way.at(bead % way.threads(), seconds - age, age).pixel;
    const glm::dvec2 second = way.at((bead + 3) % way.threads(), seconds - age, age).pixel;
    const double up = static_cast<double>(bead) / Beads;
    const double flickers =
        0.8 + (0.2 * std::sin(JetCircle * ((seconds * 1.9) + way.chance(bead, 0, RingStart))));
    lava.push_back({.pixel = (first + second) * 0.5,
                    .half = {3.4 - (1.6 * up), 5.0},
                    .opacity = static_cast<float>(0.55 * (1.0 - (0.7 * up)) * flickers),
                    .colour = glm::vec4{lavaColour(0.95 - (0.4 * up)), 0.0F}});
  }
}

void addGlow(std::vector<LayeredPoint>& lava, const JetWay& way, double seconds) {
  constexpr int Rings = 14;
  constexpr double Flat = 0.47;
  for (int ring = 0; ring < Rings; ++ring) {
    const double life = 1.3 + (0.7 * way.chance(ring, 1, RingStart));
    const JetPhase turn = JetPhase::of((seconds / life) + way.chance(ring, 0, RingStart));
    LayeredPoint& point =
        lava.emplace_back(ringOf(way, ring, turn, 2.0 + (8.0 * std::sqrt(turn.age)), Flat));
    point.opacity =
        static_cast<float>(0.55 * std::pow(1.0 - turn.age, 1.4) * std::min(turn.age * 8.0, 1.0));
    point.hollow = 0.45F;
    point.colour = glm::vec4{1.0F, 0.55F, 0.14F, 0.0F};
  }
}

} // namespace

float reachOf(const assets::MapJet& jet, glm::vec2 first, glm::vec2 last) {
  // The splashes go a little farther than the ring.
  const glm::vec2 Splash{jet.lava ? 11.0F : 4.0F};
  const glm::vec2 wide = glm::max(jet.lands, jet.lip.value_or(glm::vec2{0.0F})) + Splash;
  const glm::vec2 low = glm::min(glm::vec2{jet.from.x, jet.top}, jet.to) - wide;
  const glm::vec2 high = glm::max(jet.from, jet.to) + wide;
  const glm::vec2 out = glm::max(first - low, high - last);
  return std::max({out.x, out.y, 0.0F});
}

void addJet(std::vector<LayeredPoint>& water, const assets::MapJet& jet, double seconds) {
  const JetWay way{jet};
  if (jet.lava) {
    addGlow(water, way, seconds);
    addCore(water, way, seconds);
    for (int gob = 0; gob < way.threads() * GobsOfThread; ++gob) {
      addGob(water, way, gob / GobsOfThread, gob % GobsOfThread, seconds);
    }
    return;
  }
  addRings(water, way, seconds);
  for (int thread = 0; thread < way.threads(); ++thread) {
    addThread(water, way, thread, seconds);
  }
  addSplashes(water, way, seconds);
}

} // namespace dwe::render
