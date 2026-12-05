#include "patterns/PatternCaptures.hpp"

#include <cstring>
#include <utility>

#include "budget.hpp"
#include "lua_errors.hpp"
#include "messages.hpp"
#include "number_text.hpp"

namespace dwe::script::detail {
namespace {

// The length of a capture still open, and of a position capture `()`.
constexpr std::ptrdiff_t UnfinishedCapture = -1;
constexpr std::ptrdiff_t PositionCapture = -2;

} // namespace

void PatternCaptures::open(lua_State* state, const char* start, CaptureKind kind) {
  if (level_ >= MaxCaptures) {
    raiseError(state, {messages::TooManyCaptures});
  }
  captures_[static_cast<std::size_t>(level_)] = Capture{
      .start = start,
      .length = kind == CaptureKind::Position ? PositionCapture : UnfinishedCapture,
  };
  ++level_;
}

int PatternCaptures::close(lua_State* state, const char* end) {
  const int index = toClose(state);
  Capture& capture = captures_[static_cast<std::size_t>(index)];
  capture.length = end - capture.start;
  return index;
}

void PatternCaptures::reopen(int index) {
  captures_[static_cast<std::size_t>(index)].length = UnfinishedCapture;
}

const char* PatternCaptures::matchBack(lua_State* state, const char* subject,
                                       const char* subjectEnd, char index) const {
  const Capture& capture = captures_[static_cast<std::size_t>(referenced(state, index))];
  const auto length = static_cast<std::size_t>(capture.length);
  chargeBudget(state, static_cast<std::int64_t>(1 + (length / BytesPerStep)));
  if (std::cmp_greater_equal(subjectEnd - subject, length) &&
      std::memcmp(capture.start, subject, length) == 0) {
    return subject + length;
  }
  return nullptr;
}

int PatternCaptures::referenced(lua_State* state, char index) const {
  const int level = index - '1';
  if (level < 0 || level >= level_ ||
      captures_[static_cast<std::size_t>(level)].length == UnfinishedCapture) {
    const NumberText number{level + 1};
    raiseError(state, {messages::InvalidCaptureIndex, number.text()});
  }
  return level;
}

int PatternCaptures::toClose(lua_State* state) const {
  for (int level = level_ - 1; level >= 0; --level) {
    if (captures_[static_cast<std::size_t>(level)].length == UnfinishedCapture) {
      return level;
    }
  }
  return raiseError(state, {messages::InvalidPatternCapture});
}

const char* PatternCaptures::text(lua_State* state, int index, const char* start, const char* end,
                                  std::size_t& length) const {
  if (index >= level_) {
    if (index != 0) {
      const NumberText number{index + 1};
      raiseError(state, {messages::InvalidCaptureIndex, number.text()});
    }
    length = static_cast<std::size_t>(end - start);
    return start;
  }
  const Capture& capture = captures_[static_cast<std::size_t>(index)];
  if (capture.length == UnfinishedCapture) {
    raiseError(state, {messages::UnfinishedCapture});
  }
  if (capture.length == PositionCapture) {
    lua_pushinteger(state, static_cast<lua_Integer>(capture.start - subjectBegin_) + 1);
    return nullptr;
  }
  length = static_cast<std::size_t>(capture.length);
  return capture.start;
}

void PatternCaptures::push(lua_State* state, int index, const char* start, const char* end) const {
  std::size_t length = 0;
  if (const char* captured = text(state, index, start, end, length); captured != nullptr) {
    lua_pushlstring(state, captured, length);
  }
}

void PatternCaptures::add(lua_State* state, luaL_Buffer& buffer, int index, const char* start,
                          const char* end) const {
  std::size_t length = 0;
  if (const char* captured = text(state, index, start, end, length); captured != nullptr) {
    luaL_addlstring(&buffer, captured, length);
  } else {
    luaL_addvalue(&buffer);
  }
}

int PatternCaptures::pushAll(lua_State* state, const char* start, const char* end) const {
  const int count = level_ == 0 && start != nullptr ? 1 : level_;
  luaL_checkstack(state, count, messages::TooManyCaptures);
  for (int index = 0; index < count; ++index) {
    push(state, index, start, end);
  }
  return count;
}

} // namespace dwe::script::detail
