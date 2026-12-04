#include "ControlRequestFields.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <ranges>
#include <utility>
#include <vector>

#include "device_names.hpp"

namespace dwe::app {

core::Result<std::string> textField(const JsonValue& request, std::string_view key) {
  const JsonValue* value = request.find(key);
  if (value == nullptr || value->text() == nullptr || value->text()->empty()) {
    return core::fail(std::format("'{}' must be a non-empty string", key));
  }
  return *value->text();
}

core::Result<std::uint64_t> ticksField(const JsonValue& request, std::uint64_t fallback) {
  const JsonValue* value = request.find("ticks");
  if (value == nullptr) {
    return fallback;
  }
  const double* number = value->number();
  if (number == nullptr || *number < 0.0 || *number != std::trunc(*number) ||
      *number > static_cast<double>(MaxControlTicks)) {
    return core::fail(std::format("'ticks' must be a whole number from 0 to {}", MaxControlTicks));
  }
  return static_cast<std::uint64_t>(*number);
}

// "exit": a map's exit, 0 to 9 (the warp triggers 110-119 lead to exits 0-9).
core::Result<std::optional<std::int32_t>> exitField(const JsonValue& request) {
  constexpr double LastExit = 9.0;
  const JsonValue* value = request.find("exit");
  if (value == nullptr || value->isNull()) {
    return std::nullopt;
  }
  const double* number = value->number();
  if (number == nullptr || *number < 0.0 || *number > LastExit || *number != std::trunc(*number)) {
    return core::fail("'exit' must be a whole number from 0 to 9");
  }
  return static_cast<std::int32_t>(*number);
}

// A whole number from 0 to `last` at `key`.
core::Result<std::uint64_t> wholeField(const JsonValue& value, std::string_view key, double last) {
  const double* number = value.number();
  if (number == nullptr || *number < 0.0 || *number > last || *number != std::trunc(*number)) {
    return core::fail(std::format("'{}' must be a whole number from 0 to {}", key, last));
  }
  return static_cast<std::uint64_t>(*number);
}

// story_run: {"script": 12, "section": 81, "code": "...", "pack": "my_mod"}; code and pack may be
// missing or null.
core::Result<StoryRun> storyRunField(const JsonValue& request) {
  constexpr double LastNumber = 65535.0;
  StoryRun run;
  for (const auto& [key, value] :
       {std::pair<std::string_view, std::uint16_t*>{"script", &run.script},
        std::pair<std::string_view, std::uint16_t*>{"section", &run.section}}) {
    const JsonValue* field = request.find(key);
    if (field == nullptr) {
      return core::fail(std::format("'{}' is missing", key));
    }
    auto number = wholeField(*field, key, LastNumber);
    if (!number) {
      return std::unexpected{number.error()};
    }
    *value = static_cast<std::uint16_t>(*number);
  }
  for (const auto& [key, value] :
       {std::pair<std::string_view, std::optional<std::string>*>{"code", &run.code},
        std::pair<std::string_view, std::optional<std::string>*>{"pack", &run.pack}}) {
    if (const JsonValue* field = request.find(key); field != nullptr && !field->isNull()) {
      auto text = textField(request, key);
      if (!text) {
        return std::unexpected{text.error()};
      }
      *value = std::move(*text);
    }
  }
  return run;
}

// story_set: {"kind": "trigger", "number": 12, "value": true} or {"kind": "var", "number": 3,
// "value": 7}. The story's state says whether the number is one it has.
core::Result<StoryWrite> storyWriteField(const JsonValue& request) {
  constexpr double LastNumber = 65535.0;
  constexpr double LastValue = 255.0;
  const JsonValue* kind = request.find("kind");
  const std::string* kindName = kind != nullptr ? kind->text() : nullptr;
  if (kindName == nullptr || (*kindName != "trigger" && *kindName != "var")) {
    return core::fail(R"('kind' must be "trigger" or "var")");
  }
  const JsonValue* number = request.find("number");
  if (number == nullptr) {
    return core::fail("'number' is missing");
  }
  auto which = wholeField(*number, "number", LastNumber);
  if (!which) {
    return std::unexpected{which.error()};
  }
  const JsonValue* value = request.find("value");
  if (value == nullptr) {
    return core::fail("'value' is missing");
  }
  StoryWrite write{
      .kind = StoryWrite::Kind::Variable, .number = static_cast<std::int32_t>(*which), .value = 0};
  if (*kindName == "trigger") {
    write.kind = StoryWrite::Kind::Trigger;
    if (const bool* on = value->boolean()) {
      write.value = *on ? 1 : 0;
      return write;
    }
    auto bit = wholeField(*value, "value", 1.0);
    if (!bit) {
      return core::fail("a trigger's 'value' must be true, false, 1 or 0");
    }
    write.value = static_cast<std::int32_t>(*bit);
    return write;
  }
  auto byte = wholeField(*value, "value", LastValue);
  if (!byte) {
    return std::unexpected{byte.error()};
  }
  write.value = static_cast<std::int32_t>(*byte);
  return write;
}

// "keys": ["right", "return"] or "right+return".
core::Result<void> readKeys(const JsonValue& request, ControlRequest& out, bool required) {
  const JsonValue* value = request.find("keys");
  std::vector<std::string> names;
  if (value == nullptr || value->isNull()) {
    if (required) {
      return core::fail("'keys' is missing");
    }
    return {};
  }
  if (const std::string* text = value->text()) {
    for (const auto part : std::views::split(*text, '+')) {
      if (!std::ranges::empty(part)) {
        names.emplace_back(std::string_view{part});
      }
    }
  } else if (const JsonArray* items = value->array()) {
    for (const JsonValue& item : *items) {
      if (item.text() == nullptr) {
        return core::fail("'keys' must be key names");
      }
      names.push_back(*item.text());
    }
  } else {
    return core::fail("'keys' must be a list of key names or 'a+b'");
  }
  if (required && names.empty()) {
    return core::fail("'keys' is empty");
  }
  for (std::string& name : names) {
    const auto code = keyNamed(name);
    if (!code) {
      return core::fail(std::format("unknown key '{}' (a-z, 0-9, return, escape, backspace, tab, "
                                    "space, left, right, up, down, left_shift, right_shift)",
                                    name));
    }
    out.keys.push_back(*code);
    out.keyNames.push_back(std::move(name));
  }
  return {};
}

core::Result<std::string> scriptArgument(std::string_view text) {
  if (std::ranges::any_of(text, [](char c) { return c == '"' || c == '\\' || c == '\n'; })) {
    return core::fail(
        std::format("'{}': quotes, backslashes and line breaks are not allowed", text));
  }
  return std::format("\"{}\"", text);
}

} // namespace dwe::app
