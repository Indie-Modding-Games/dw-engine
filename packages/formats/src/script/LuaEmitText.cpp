#include "script/LuaEmitText.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::formats::script::lua_emit {

namespace {

constexpr std::size_t IndentWidth = 2;

} // namespace

std::string hex4(std::uint32_t value) {
  return std::format("{:04x}", value);
}

std::string routineName(std::uint32_t offset) {
  return "routines.at_" + hex4(offset);
}

std::string luaString(std::string_view text) {
  std::string out = "\"";
  for (const char c : text) {
    const auto byte = static_cast<unsigned char>(c);
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (byte >= 0x20 && byte < 0x7F) {
      out += c;
    } else {
      out += std::format("\\{:03d}", byte);
    }
  }
  return out + "\"";
}

bool isIdentifier(std::string_view name) {
  if (name.empty() || (name.front() >= '0' && name.front() <= '9')) {
    return false;
  }
  return std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
  });
}

std::string idOrNumber(std::span<const std::string> ids, std::int64_t number) {
  if (number < 0 || std::cmp_greater_equal(number, ids.size()) ||
      ids[static_cast<std::size_t>(number)].empty()) {
    return std::to_string(number);
  }
  return luaString(ids[static_cast<std::size_t>(number)]);
}

void LuaEmitText::line(std::string_view text, std::optional<std::uint32_t> offset) {
  if (!text.empty()) {
    module_.code.append(static_cast<std::size_t>(depth_) * IndentWidth, ' ');
    module_.code += text;
  }
  module_.code += '\n';
  ++lineNumber_;
  if (offset) {
    module_.lines.push_back({.line = lineNumber_, .offset = *offset});
  }
}

void LuaEmitText::finalLine(std::string_view text, std::uint32_t offset, bool last) {
  const std::size_t comment = text.find(" -- ");
  const std::string_view statement = text.substr(0, comment);
  const std::string_view rest =
      comment == std::string_view::npos ? std::string_view{} : text.substr(comment);
  if (last) {
    line(text, offset);
  } else {
    line(std::format("do {} end{}", statement, rest), offset);
  }
}

std::string LuaEmitText::textKey(std::string_view textSource,
                                 const ListingInstruction& instruction) {
  const std::string key = luaTextKey(textSource, instruction.offset);
  module_.texts.push_back(
      {.offset = instruction.offset, .key = key, .text = instruction.text.value_or("")});
  return luaString(key);
}

void LuaEmitText::setError(std::string message) {
  if (!error_) {
    error_ = std::move(message);
  }
}

core::Result<LuaModule> LuaEmitText::finish() {
  if (error_) {
    return core::fail(*error_);
  }
  std::ranges::sort(module_.texts, {}, &LuaText::offset);
  const auto [first, last] = std::ranges::unique(module_.texts, {}, &LuaText::offset);
  module_.texts.erase(first, last);
  return std::move(module_);
}

} // namespace dwe::formats::script::lua_emit
