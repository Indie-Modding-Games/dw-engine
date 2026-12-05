#include <ScriptMotion.hpp>

namespace dwe::game::story {

ScriptMotion::ScriptMotion(ScriptCharactersPort& characters, ScriptScenePort& scene,
                           MotionRules rules)
    : slots_{characters}, ticker_{characters, scene, rules}, walks_{slots_, ticker_, characters},
      slides_{slots_, characters}, poses_{slots_, characters}, scene_{slots_, characters},
      waits_{slots_, characters} {}

void ScriptMotion::scriptBegins() {
  slots_.release();
  waits_.scriptBegins();
}

void ScriptMotion::scriptFrame() {
  slots_.tick(ticker_);
}

void ScriptMotion::talkFrozen(std::int64_t talker) {
  poses_.faceTalk(talker);
}

} // namespace dwe::game::story
