#pragma once

#include <lua.hpp>

#include <cstddef>
#include <string_view>

namespace dwe::script::detail {

inline constexpr char PatternEscape = '%';

// Where a balance item %bxy ends in the subject, and how many bytes it read to find out.
struct BalanceEnd {
  const char* end;
  std::size_t scanned;
};

// The subject and the pattern of a match, and how the pattern's character classes read: single
// characters, %-classes, [sets], frontiers and balances (lstrlib.c). Malformed classes raise Lua
// errors in the state given.
class PatternSyntax {
public:
  PatternSyntax(std::string_view subject, std::string_view pattern);

  [[nodiscard]] const char* subjectBegin() const { return subjectBegin_; }
  [[nodiscard]] const char* subjectEnd() const { return subjectEnd_; }
  [[nodiscard]] const char* patternBegin() const { return patternBegin_; }
  [[nodiscard]] const char* patternEnd() const { return patternEnd_; }

  // Where the single character class that starts at pattern ends.
  const char* classEnd(lua_State* state, const char* pattern) const;

  // Whether the character at subject is in the class [pattern, classEnd).
  [[nodiscard]] bool singleMatch(const char* subject, const char* pattern,
                                 const char* classEnd) const;

  // The end of the set of a frontier %f[set] when subject is at that frontier, or nullptr.
  const char* frontierEnd(lua_State* state, const char* subject, const char* set) const;

  // The end of the balance %bxy whose x is at pattern, starting at subject (end is nullptr when it
  // does not match).
  BalanceEnd balanceEnd(lua_State* state, const char* subject, const char* pattern) const;

private:
  const char* subjectBegin_;
  const char* subjectEnd_;
  const char* patternBegin_;
  const char* patternEnd_;
};

} // namespace dwe::script::detail
