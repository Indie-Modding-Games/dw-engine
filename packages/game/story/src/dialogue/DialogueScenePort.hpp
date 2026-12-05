#pragma once

#include <cstdint>

namespace dwe::game::story {

// What a textbox does outside the story: hold the player still while someone speaks.
class DialogueScenePort {
public:
  DialogueScenePort() = default;
  DialogueScenePort(const DialogueScenePort&) = delete;
  DialogueScenePort& operator=(const DialogueScenePort&) = delete;
  DialogueScenePort(DialogueScenePort&&) = delete;
  DialogueScenePort& operator=(DialogueScenePort&&) = delete;
  virtual ~DialogueScenePort() = default;

  // script_interp.c: scriptPauseGame with the speaker (NoSpeaker for a sized box).
  virtual void freeze(std::int64_t speaker) = 0;
  // Whether the speaker stands on the map, so its box grows from it (script_textbox.c:
  // setupBoxOrigin).
  [[nodiscard]] virtual bool onMap(std::int64_t speaker) const = 0;
};

} // namespace dwe::game::story
