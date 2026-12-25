#include <AmbienceMoment.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "AmbienceRig.hpp"

using namespace dwe::game::ambience;

namespace {

// A sea whose waves reach the shore at the seconds the test says, and the calls it hears.
class SeaRig : public AmbienceRig {
public:
  explicit SeaRig(std::map<double, float> waves) : waves_{std::move(waves)} {
    enter("shore", "bed: none, animals: [], sources: [{sound: surf, at: [500, 400], radius: 400}]");
    moment.listener = {500.0F, 400.0F};
    moment.waves.between = [this](double after, double until) {
      std::vector<ComingWave> coming;
      for (const auto& [due, strength] : waves_) {
        if (due > after && due <= until) {
          coming.push_back({.strength = strength, .at = at});
        }
      }
      return coming;
    };
  }

  // When each call started, for `seconds`.
  std::map<double, AmbienceCall> hear(double seconds) {
    std::map<double, AmbienceCall> heard;
    double& now = moment.waves.now;
    for (const double end = now + seconds; now < end;) {
      now += FrameSeconds;
      calls.clear();
      frame();
      if (!calls.empty()) {
        heard.emplace(now, calls.front());
      }
    }
    return heard;
  }

  glm::vec2 at{500.0F, 400.0F};

private:
  std::map<double, float> waves_;
};

} // namespace

TEST_CASE("each wave starts its sound as long before the shore as it takes to reach the sand") {
  SeaRig rig{{{10.0, 0.2F}, {20.0, 0.9F}}};
  const auto heard = rig.hear(25.0);
  REQUIRE(heard.size() == 2);
  CHECK(std::abs(heard.begin()->first - 8.5) < 0.02);
  CHECK(heard.begin()->second.file.starts_with("sound/small"));
  CHECK(heard.begin()->second.gain == doctest::Approx(0.5F));
  CHECK(std::abs(heard.rbegin()->first - 17.0) < 0.02);
  CHECK(heard.rbegin()->second.file == "sound/big");
}

TEST_CASE("the same sound does not come twice in a row") {
  std::map<double, float> waves;
  for (int i = 1; i <= 40; ++i) {
    waves.emplace(5.0 * i, 0.1F);
  }
  SeaRig rig{waves};
  std::string last;
  for (const auto& [at, call] : rig.hear(200.0)) {
    CHECK(call.file != last);
    last = call.file;
  }
}

TEST_CASE("a wave sounds from its side of the shore, and not from too far") {
  SeaRig rig{{{5.0, 0.1F}, {10.0, 0.1F}, {15.0, 0.1F}}};
  rig.at = {700.0F, 400.0F};
  const auto right = rig.hear(5.0);
  REQUIRE(right.size() == 1);
  CHECK(right.begin()->second.pan > 0.2F);
  CHECK(right.begin()->second.gain < 0.5F);
  rig.at = {300.0F, 400.0F};
  const auto left = rig.hear(5.0);
  REQUIRE(left.size() == 1);
  CHECK(left.begin()->second.pan < -0.2F);
  rig.at = {950.0F, 400.0F};
  CHECK(rig.hear(5.0).empty());
}

TEST_CASE("a wave whose sound is not loaded goes by in silence") {
  SeaRig rig{{{5.0, 0.9F}, {15.0, 0.9F}}};
  rig.loading.insert("sound/big");
  CHECK(rig.hear(8.0).empty());
  rig.loading.clear();
  CHECK(rig.hear(8.0).size() == 1);
}

TEST_CASE("a clock that stands still or jumps does not bring a wave again") {
  SeaRig rig{{{10.0, 0.9F}}};
  CHECK(rig.hear(7.02).size() == 1);
  rig.calls.clear();
  rig.run(5.0);
  CHECK(rig.calls.empty());
  rig.moment.waves.now = 0.0;
  rig.frame();
  rig.moment.waves.now = 9.0;
  rig.frame();
  CHECK(rig.calls.empty());
}

TEST_CASE("the loop of a shore gives way to the waves the map draws") {
  SeaRig rig{{}};
  rig.hear(5.0);
  CHECK(rig.gain("sound/surf") == 0.0F);
  rig.moment.waves = {};
  rig.hear(5.0);
  CHECK(rig.gain("sound/surf") > 0.9F);
}

TEST_CASE("a map without a file has no waves of its own") {
  SeaRig rig{{{5.0, 0.9F}}};
  rig.enter("town");
  CHECK(rig.hear(8.0).empty());
}
