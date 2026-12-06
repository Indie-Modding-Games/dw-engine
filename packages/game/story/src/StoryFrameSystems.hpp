#pragma once

#include <cstdint>

// What runs inside the story's frame besides the sections: the scripted moves, and later the boxes.
// The original ticks them in tickScript before the waits are checked and the next order runs
// (script_interp.c: tickScript), and only while a script runs.
namespace dwe::game::story {

class ScriptFrameSystem {
public:
  ScriptFrameSystem() = default;
  ScriptFrameSystem(const ScriptFrameSystem&) = delete;
  ScriptFrameSystem& operator=(const ScriptFrameSystem&) = delete;
  ScriptFrameSystem(ScriptFrameSystem&&) = delete;
  ScriptFrameSystem& operator=(ScriptFrameSystem&&) = delete;
  virtual ~ScriptFrameSystem() = default;

  // A script starts (script_interp.c: callScriptSection).
  virtual void scriptBegins() = 0;
  // One frame of the original while a script runs, before its waits are checked.
  virtual void scriptFrame() = 0;
  // The script froze the world for a talk with the character whose script id is `talker`, the
  // section the event started at (script_interp.c: scriptPauseGame).
  virtual void talkFrozen(std::int64_t talker) = 0;
};

// A system that keeps time with the script, as script_interp.c: tickScript ticks the textboxes
// before it runs the script's next order and closes them when the script stops.
class ScriptFrameListener {
public:
  ScriptFrameListener() = default;
  ScriptFrameListener(const ScriptFrameListener&) = delete;
  ScriptFrameListener& operator=(const ScriptFrameListener&) = delete;
  ScriptFrameListener(ScriptFrameListener&&) = delete;
  ScriptFrameListener& operator=(ScriptFrameListener&&) = delete;
  virtual ~ScriptFrameListener() = default;

  // A script starts (script_interp.c: callScriptSection).
  virtual void scriptStarted() = 0;
  // A frame of the original begins while a script runs, before its section goes on.
  virtual void frameBegan() = 0;
  // The script ended or left for a map change (script_interp.c: tickScript, closeAllTextboxes).
  virtual void scriptStopped() = 0;
};

} // namespace dwe::game::story
