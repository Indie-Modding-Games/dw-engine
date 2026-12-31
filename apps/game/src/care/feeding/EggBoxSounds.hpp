#pragma once

#include <StoryPorts.hpp>
#include <StoryScenes.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

// The egg box's sounds (story_scenes.yaml: death.egg_box). The opening one loops, so it is held
// until the egg is taken (dooa.c: the rebirth starts with stopSound).
class EggBoxSounds {
public:
  void use(const std::optional<session::StoryEggBoxRules>& rules) { rules_ = rules; }
  void open(game::story::SoundPort* port);
  void move(game::story::SoundPort* port) const;
  void choose(game::story::SoundPort* port) const;
  void stop(game::story::SoundPort* port);

private:
  std::optional<session::StoryEggBoxRules> rules_;
  std::optional<std::int64_t> opening_;
};

} // namespace dwe::app
