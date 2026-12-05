#include "patterns/PatternSyntax.hpp"

#include <cctype>

#include "lua_errors.hpp"
#include "messages.hpp"

namespace dwe::script::detail {
namespace {

// Whether c is in the class that a letter after '%' names, such as %a or %D (match_class in
// lstrlib.c).
bool inClass(int c, int letter) {
  bool inside = false;
  switch (std::tolower(letter)) {
  case 'a':
    inside = std::isalpha(c) != 0;
    break;
  case 'c':
    inside = std::iscntrl(c) != 0;
    break;
  case 'd':
    inside = std::isdigit(c) != 0;
    break;
  case 'g':
    inside = std::isgraph(c) != 0;
    break;
  case 'l':
    inside = std::islower(c) != 0;
    break;
  case 'p':
    inside = std::ispunct(c) != 0;
    break;
  case 's':
    inside = std::isspace(c) != 0;
    break;
  case 'u':
    inside = std::isupper(c) != 0;
    break;
  case 'w':
    inside = std::isalnum(c) != 0;
    break;
  case 'x':
    inside = std::isxdigit(c) != 0;
    break;
  case 'z':
    inside = c == 0;
    break;
  default:
    return letter == c;
  }
  return std::islower(letter) != 0 ? inside : !inside;
}

int byteAt(const char* position) {
  return static_cast<unsigned char>(*position);
}

// Whether c is in the set [...] that starts at set and whose ']' is at setEnd (matchbracketclass in
// lstrlib.c).
bool inSet(int c, const char* set, const char* setEnd) {
  bool matches = true;
  if (*(set + 1) == '^') {
    matches = false;
    ++set;
  }
  while (++set < setEnd) {
    if (*set == PatternEscape) {
      ++set;
      if (inClass(c, byteAt(set))) {
        return matches;
      }
    } else if (*(set + 1) == '-' && set + 2 < setEnd) {
      set += 2;
      if (byteAt(set - 2) <= c && c <= byteAt(set)) {
        return matches;
      }
    } else if (byteAt(set) == c) {
      return matches;
    }
  }
  return !matches;
}

} // namespace

PatternSyntax::PatternSyntax(std::string_view subject, std::string_view pattern)
    : subjectBegin_{subject.data()}, subjectEnd_{subject.data() + subject.size()},
      patternBegin_{pattern.data()}, patternEnd_{pattern.data() + pattern.size()} {}

const char* PatternSyntax::classEnd(lua_State* state, const char* pattern) const {
  const char first = *pattern++;
  if (first == PatternEscape) {
    if (pattern == patternEnd_) {
      raiseError(state, {messages::PatternEndsWithEscape});
    }
    return pattern + 1;
  }
  if (first != '[') {
    return pattern;
  }
  if (*pattern == '^') {
    ++pattern;
  }
  // The first character of a set may be ']' itself.
  do {
    if (pattern == patternEnd_) {
      raiseError(state, {messages::PatternMissingBracket});
    }
    const bool escaped = *pattern == PatternEscape;
    ++pattern;
    if (escaped && pattern < patternEnd_) {
      ++pattern;
    }
  } while (*pattern != ']');
  return pattern + 1;
}

bool PatternSyntax::singleMatch(const char* subject, const char* pattern, const char* end) const {
  if (subject >= subjectEnd_) {
    return false;
  }
  const int c = byteAt(subject);
  switch (*pattern) {
  case '.':
    return true;
  case PatternEscape:
    return inClass(c, byteAt(pattern + 1));
  case '[':
    return inSet(c, pattern, end - 1);
  default:
    return byteAt(pattern) == c;
  }
}

const char* PatternSyntax::frontierEnd(lua_State* state, const char* subject,
                                       const char* set) const {
  if (*set != '[') {
    raiseError(state, {messages::FrontierWithoutSet});
  }
  const char* end = classEnd(state, set);
  const char previous = subject == subjectBegin_ ? '\0' : *(subject - 1);
  if (!inSet(static_cast<unsigned char>(previous), set, end - 1) &&
      inSet(byteAt(subject), set, end - 1)) {
    return end;
  }
  return nullptr;
}

BalanceEnd PatternSyntax::balanceEnd(lua_State* state, const char* subject,
                                     const char* pattern) const {
  if (pattern >= patternEnd_ - 1) {
    raiseError(state, {messages::PatternMissingBalanceArguments});
  }
  if (*subject != *pattern) {
    return {.end = nullptr, .scanned = 0};
  }
  const char open = *pattern;
  const char close = *(pattern + 1);
  int depth = 1;
  const char* position = subject;
  const char* result = nullptr;
  while (result == nullptr && ++position < subjectEnd_) {
    if (*position == close) {
      if (--depth == 0) {
        result = position + 1;
      }
    } else if (*position == open) {
      ++depth;
    }
  }
  return {.end = result, .scanned = static_cast<std::size_t>(position - subject)};
}

} // namespace dwe::script::detail
