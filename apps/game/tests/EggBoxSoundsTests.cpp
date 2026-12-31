#include <StoryPorts.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <set>

#include "care/feeding/EggBoxSounds.hpp"

namespace {

// Slot 8 loops until it is stopped, as the egg box's opening sound does.
class LoopingPort final : public dwe::game::story::SoundPort {
public:
  void playSound(std::int64_t slot, std::int64_t /*sound*/) override {
    if (slot == 8) {
      playing.insert(next_++);
    }
  }
  std::optional<std::int64_t> playHeldSound(std::int64_t slot, std::int64_t sound) override {
    const std::int64_t held = next_;
    playSound(slot, sound);
    return held;
  }
  void stopHeldSound(std::int64_t held) override { playing.erase(held); }

  std::set<std::int64_t> playing;

private:
  std::int64_t next_ = 0;
};

} // namespace

TEST_CASE("egg box: the opening sound loops only until the egg is taken") {
  LoopingPort port;
  dwe::app::EggBoxSounds sounds;
  sounds.use(dwe::session::StoryEggBoxRules{.open = {.slot = 8, .sound = 4},
                                            .move = {.slot = 0, .sound = 2},
                                            .choose = {.slot = 0, .sound = 3}});
  sounds.open(&port);
  CHECK(port.playing.size() == 1U);
  sounds.move(&port);
  sounds.choose(&port);
  sounds.stop(&port);
  CHECK(port.playing.empty());
}
