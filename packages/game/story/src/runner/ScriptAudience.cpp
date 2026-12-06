#include "runner/ScriptAudience.hpp"

namespace dwe::game::story::runner {

void ScriptAudience::scriptBegins() const {
  for (ScriptFrameSystem* system : systems_) {
    system->scriptBegins();
  }
}

void ScriptAudience::scriptStarted() const {
  for (ScriptFrameListener* listener : listeners_) {
    listener->scriptStarted();
  }
}

void ScriptAudience::scriptFrame() const {
  for (ScriptFrameSystem* system : systems_) {
    system->scriptFrame();
  }
}

void ScriptAudience::frameBegan() const {
  for (ScriptFrameListener* listener : listeners_) {
    listener->frameBegan();
  }
}

void ScriptAudience::talkFrozen(std::int64_t talker) const {
  for (ScriptFrameSystem* system : systems_) {
    system->talkFrozen(talker);
  }
}

void ScriptAudience::scriptStopped() const {
  for (ScriptFrameListener* listener : listeners_) {
    listener->scriptStopped();
  }
}

} // namespace dwe::game::story::runner
