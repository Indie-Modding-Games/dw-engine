#include "patterns/PatternMatcher.hpp"

#include <cctype>

#include "budget.hpp"
#include "lua_errors.hpp"
#include "messages.hpp"

namespace dwe::script::detail {
namespace {

// The deepest the matcher recurses, so a pattern cannot overflow the C stack (MAXCCALLS in
// lstrlib.c).
constexpr int MaxMatchDepth = 200;

PatternStep proceed(const char* subject, const char* pattern) {
  return PatternStep::proceed(subject, pattern);
}

PatternStep finish(const char* result) {
  return PatternStep::finish(result);
}

} // namespace

PatternMatcher::PatternMatcher(lua_State* state, std::string_view subject, std::string_view pattern)
    : state_{state}, syntax_{subject, pattern}, captures_{subject.data()} {}

const char* PatternMatcher::matchAt(const char* position) {
  depthLeft_ = MaxMatchDepth;
  captures_.clear();
  chargeBudget(state_, 1);
  return match(position, syntax_.patternBegin());
}

// The pattern items one after another; the items that end the match (captures, repetitions)
// recurse.
const char* PatternMatcher::match(const char* subject, const char* pattern) {
  if (depthLeft_-- == 0) {
    raiseError(state_, {messages::PatternTooComplex});
  }
  PatternStep step = proceed(subject, pattern);
  while (!step.finished && step.pattern != syntax_.patternEnd()) {
    chargeBudget(state_, 1);
    step = matchItem(step.subject, step.pattern);
  }
  ++depthLeft_;
  return step.subject;
}

PatternStep PatternMatcher::matchItem(const char* subject, const char* pattern) {
  switch (*pattern) {
  case '(':
    if (*(pattern + 1) == ')') {
      return finish(startCapture(subject, pattern + 2, CaptureKind::Position));
    }
    return finish(startCapture(subject, pattern + 1, CaptureKind::Text));
  case ')':
    return finish(endCapture(subject, pattern + 1));
  case '$':
    if (pattern + 1 == syntax_.patternEnd()) {
      return finish(subject == syntax_.subjectEnd() ? subject : nullptr);
    }
    return matchClass(subject, pattern);
  case PatternEscape:
    return matchEscape(subject, pattern);
  default:
    return matchClass(subject, pattern);
  }
}

// %b, %f and back references; any other escape is a character class.
PatternStep PatternMatcher::matchEscape(const char* subject, const char* pattern) {
  const char kind = *(pattern + 1);
  if (kind == 'b') {
    const BalanceEnd balance = syntax_.balanceEnd(state_, subject, pattern + 2);
    if (balance.scanned > 0) {
      chargeBudget(state_, static_cast<std::int64_t>(balance.scanned));
    }
    return balance.end != nullptr ? proceed(balance.end, pattern + 4) : finish(nullptr);
  }
  if (kind == 'f') {
    const char* end = syntax_.frontierEnd(state_, subject, pattern + 2);
    return end != nullptr ? proceed(subject, end) : finish(nullptr);
  }
  if (std::isdigit(static_cast<unsigned char>(kind)) != 0) {
    const char* end = captures_.matchBack(state_, subject, syntax_.subjectEnd(), kind);
    return end != nullptr ? proceed(end, pattern + 2) : finish(nullptr);
  }
  return matchClass(subject, pattern);
}

// A single character class with an optional repetition suffix.
PatternStep PatternMatcher::matchClass(const char* subject, const char* pattern) {
  const char* end = syntax_.classEnd(state_, pattern);
  if (!syntax_.singleMatch(subject, pattern, end)) {
    if (*end == '*' || *end == '?' || *end == '-') {
      return proceed(subject, end + 1);
    }
    return finish(nullptr);
  }
  return matchRepetition(subject, pattern, end);
}

PatternStep PatternMatcher::matchRepetition(const char* subject, const char* pattern,
                                            const char* end) {
  switch (*end) {
  case '?': {
    const char* result = match(subject + 1, end + 1);
    return result != nullptr ? finish(result) : proceed(subject, end + 1);
  }
  case '+':
    return finish(maxExpand(subject + 1, pattern, end));
  case '*':
    return finish(maxExpand(subject, pattern, end));
  case '-':
    return finish(minExpand(subject, pattern, end));
  default:
    return proceed(subject + 1, end);
  }
}

// The longest run of the class, then shorter ones until the rest of the pattern matches.
const char* PatternMatcher::maxExpand(const char* subject, const char* pattern, const char* end) {
  std::ptrdiff_t count = 0;
  while (syntax_.singleMatch(subject + count, pattern, end)) {
    ++count;
  }
  chargeBudget(state_, static_cast<std::int64_t>(count));
  for (; count >= 0; --count) {
    if (const char* result = match(subject + count, end + 1); result != nullptr) {
      return result;
    }
  }
  return nullptr;
}

// The shortest run of the class that lets the rest of the pattern match.
const char* PatternMatcher::minExpand(const char* subject, const char* pattern, const char* end) {
  while (true) {
    if (const char* result = match(subject, end + 1); result != nullptr) {
      return result;
    }
    if (!syntax_.singleMatch(subject, pattern, end)) {
      return nullptr;
    }
    ++subject;
  }
}

const char* PatternMatcher::startCapture(const char* subject, const char* pattern,
                                         CaptureKind kind) {
  captures_.open(state_, subject, kind);
  const char* result = match(subject, pattern);
  if (result == nullptr) {
    captures_.cancelOpen();
  }
  return result;
}

const char* PatternMatcher::endCapture(const char* subject, const char* pattern) {
  const int index = captures_.close(state_, subject);
  const char* result = match(subject, pattern);
  if (result == nullptr) {
    captures_.reopen(index);
  }
  return result;
}

} // namespace dwe::script::detail
