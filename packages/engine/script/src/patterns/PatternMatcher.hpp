#pragma once

#include <lua.hpp>

#include <string_view>

#include "patterns/PatternCaptures.hpp"
#include "patterns/PatternSyntax.hpp"

namespace dwe::script::detail {

// Where a pattern item leaves the match: go on with the rest of the pattern, or a final result.
struct PatternStep {
  const char* subject;
  const char* pattern;
  bool finished;

  static PatternStep proceed(const char* subject, const char* pattern) {
    return {.subject = subject, .pattern = pattern, .finished = false};
  }
  static PatternStep finish(const char* result) {
    return {.subject = result, .pattern = nullptr, .finished = true};
  }
};

// Lua's string patterns (lstrlib.c: match and its helpers), with every step charged to the running
// call's instruction budget: Lua's own matcher can backtrack for hours inside one C call, where the
// instruction hook never runs. Same results and errors as Lua 5.5's.
//
// Malformed patterns and an exhausted budget raise Lua errors, which unwind with longjmp: the
// matcher is trivially destructible and works on the subject and pattern of Lua strings, which end
// in '\0' like Lua's matcher expects.
class PatternMatcher {
public:
  // The subject and the pattern, after any '^' anchor, must be Lua strings that outlive the
  // matcher.
  PatternMatcher(lua_State* state, std::string_view subject, std::string_view pattern);

  // Sets the state that errors are raised in: gmatch's iterator may run in another coroutine than
  // gmatch.
  void setState(lua_State* state) { state_ = state; }

  // Matches the whole pattern at a position of the subject: the end of the match, or nullptr.
  // Clears the captures of the previous attempt first.
  const char* matchAt(const char* position);

  // The captures of the last match.
  [[nodiscard]] const PatternCaptures& captures() const { return captures_; }

  [[nodiscard]] const char* subjectEnd() const { return syntax_.subjectEnd(); }

private:
  const char* match(const char* subject, const char* pattern);
  PatternStep matchItem(const char* subject, const char* pattern);
  PatternStep matchEscape(const char* subject, const char* pattern);
  PatternStep matchClass(const char* subject, const char* pattern);
  PatternStep matchRepetition(const char* subject, const char* pattern, const char* classEnd);
  const char* maxExpand(const char* subject, const char* pattern, const char* classEnd);
  const char* minExpand(const char* subject, const char* pattern, const char* classEnd);
  const char* startCapture(const char* subject, const char* pattern, CaptureKind kind);
  const char* endCapture(const char* subject, const char* pattern);

  lua_State* state_;
  PatternSyntax syntax_;
  PatternCaptures captures_;
  int depthLeft_ = 0;
};

} // namespace dwe::script::detail
