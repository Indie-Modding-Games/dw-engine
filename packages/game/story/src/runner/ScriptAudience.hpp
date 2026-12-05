#pragma once

#include <StoryFrameSystems.hpp>

#include <cstdint>
#include <utility>
#include <vector>

namespace dwe::game::story::runner {

// What keeps time with the script: the systems that tick inside the story's frame, in their order
// (script_interp.c: tickScript), and the listeners told how the script runs.
class ScriptAudience {
public:
  explicit ScriptAudience(std::vector<ScriptFrameSystem*> systems) : systems_{std::move(systems)} {}

  // Tells `listener`, which must outlive the runner or be removed first, how the script runs.
  void add(ScriptFrameListener& listener) { listeners_.push_back(&listener); }
  void remove(const ScriptFrameListener& listener) { std::erase(listeners_, &listener); }

  void scriptBegins() const;
  void scriptStarted() const;
  void scriptFrame() const;
  void frameBegan() const;
  void talkFrozen(std::int64_t talker) const;
  void scriptStopped() const;

private:
  std::vector<ScriptFrameSystem*> systems_;
  std::vector<ScriptFrameListener*> listeners_;
};

} // namespace dwe::game::story::runner
