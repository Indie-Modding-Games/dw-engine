#pragma once

#include <ScriptLuaEmitter.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// The text of a Lua module the emitter writes (ScriptLuaEmitter.hpp): its lines with the offsets
// they come from, its texts, its indentation and the first error met on the way.
namespace dwe::formats::script::lua_emit {

std::string hex4(std::uint32_t value);
std::string routineName(std::uint32_t offset);

// A Lua string literal: printable ASCII as is, the rest as decimal escapes, so the module is plain
// ASCII.
std::string luaString(std::string_view text);

bool isIdentifier(std::string_view name);

// The id `ids` gives a number as a Lua string, or the number when it gives none.
std::string idOrNumber(std::span<const std::string> ids, std::int64_t number);

class LuaEmitText {
public:
  void line(std::string_view text, std::optional<std::uint32_t> offset = std::nullopt);

  // A return or a call that ends the routine: Lua takes a return only as the last statement of a
  // block. A trailing comment, if any, goes after the whole line.
  void finalLine(std::string_view text, std::uint32_t offset, bool last);

  void indent() { ++depth_; }
  void outdent() { --depth_; }

  // Keeps the text of an instruction; gives its key as a Lua string.
  std::string textKey(std::string_view textSource, const ListingInstruction& instruction);

  // Keeps the first error; the module fails with it.
  void setError(std::string message);

  // The module, its texts sorted by offset; the first error if there was one.
  core::Result<LuaModule> finish();

private:
  LuaModule module_;
  std::size_t lineNumber_ = 0;
  int depth_ = 0;
  std::optional<std::string> error_;
};

} // namespace dwe::formats::script::lua_emit
