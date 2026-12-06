#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::script::detail {

enum class CaptureKind : std::uint8_t { Text, Position };

// The captures of a pattern match, opened and closed while it runs, and pushed to Lua once it is
// done (lstrlib.c). Errors are raised in the state given; trivially destructible, as the matcher.
class PatternCaptures {
public:
  // The most captures one pattern may have (LUA_MAXCAPTURES in lstrlib.c).
  static constexpr int MaxCaptures = 32;

  explicit PatternCaptures(const char* subjectBegin) : subjectBegin_{subjectBegin} {}

  void clear() { level_ = 0; }

  // Opens a capture at start; cancelOpen drops it again when the rest of the pattern fails.
  void open(lua_State* state, const char* start, CaptureKind kind);
  void cancelOpen() { --level_; }

  // Closes the last capture still open at end and returns its index; reopen undoes that when the
  // rest of the pattern fails.
  int close(lua_State* state, const char* end);
  void reopen(int index);

  // Matches the back reference %1 to %9 at subject: the end of the match, or nullptr. Each step of
  // the comparison is charged to the call's instruction budget.
  const char* matchBack(lua_State* state, const char* subject, const char* subjectEnd,
                        char index) const;

  // Pushes the captures, or the whole match [start, end) when the pattern has none and start is
  // not null. Returns how many values it pushed.
  int pushAll(lua_State* state, const char* start, const char* end) const;

  // Pushes the capture at index, or the whole match when the pattern has no captures and index is
  // 0.
  void push(lua_State* state, int index, const char* start, const char* end) const;

  // Adds the capture at index to a buffer, as push would give it.
  void add(lua_State* state, luaL_Buffer& buffer, int index, const char* start,
           const char* end) const;

private:
  struct Capture {
    const char* start = nullptr;
    std::ptrdiff_t length = 0;
  };

  // The text of a capture, or nullptr after pushing a position capture.
  const char* text(lua_State* state, int index, const char* start, const char* end,
                   std::size_t& length) const;
  int referenced(lua_State* state, char index) const;
  int toClose(lua_State* state) const;

  const char* subjectBegin_;
  int level_ = 0;
  std::array<Capture, MaxCaptures> captures_{};
};

} // namespace dwe::script::detail
