#include "validation/LuaChecker.hpp"

#include <FileSystem.hpp>
#include <lua.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <string>

#include "messages.hpp"
#include "validate.hpp"
#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view ExtractedBasePack = "base";

// story.entity_walk_to(PLAYER, x, z, run, ...) and its _with_camera form, with literal operands.
const std::regex& playerWalkPattern() {
  static const std::regex pattern{
      R"(entity_walk_to(?:_with_camera)?\s*\(\s*PLAYER\s*,\s*(-?\d{1,6})\s*,\s*(-?\d{1,6})\s*,\s*(\d{1,6}))"};
  return pattern;
}

} // namespace

void LuaChecker::check(const assets::AssetId& id, const assets::AssetSource& source) {
  const auto bytes = stack_->read(id);
  if (!bytes) {
    return; // checkContent reports it
  }
  const std::string_view text = textOf(*bytes);
  const std::unique_ptr<lua_State, decltype(&lua_close)> state{luaL_newstate(), &lua_close};
  if (!state) {
    log_->add(assets::pathText(source.file), 0, 0, "no Lua state to compile it in");
    return;
  }
  const std::string chunk = "=" + id.str();
  if (luaL_loadbufferx(state.get(), text.data(), text.size(), chunk.c_str(), "t") != LUA_OK) {
    const char* message = lua_tostring(state.get(), -1);
    log_->add(
        assets::pathText(source.file), 0, 0,
        std::format("the Lua does not compile: {}", message == nullptr ? "no message" : message));
    return;
  }
  if (source.packId != ExtractedBasePack) {
    checkWalkTargets(source, text);
  }
}

void LuaChecker::checkWalkTargets(const assets::AssetSource& source, std::string_view text) {
  std::size_t line = 1;
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t end = std::min(text.find('\n', start), text.size());
    const std::string row{text.substr(start, end - start)};
    for (auto match = std::sregex_iterator{row.begin(), row.end(), playerWalkPattern()};
         match != std::sregex_iterator{}; ++match) {
      checkWalkTarget(source, line, *match);
    }
    start = end + 1;
    ++line;
  }
}

void LuaChecker::checkWalkTarget(const assets::AssetSource& source, std::size_t line,
                                 const std::smatch& match) {
  const std::int32_t x = std::stoi(match[1].str());
  const std::int32_t z = std::stoi(match[2].str());
  const bool running = std::stoi(match[3].str()) != 0;
  const auto close = walkTargetTooClose(x, z, running);
  if (!close) {
    return;
  }
  log_->warn(
      {.file = assets::pathText(source.file),
       .line = line,
       .column = static_cast<std::size_t>(match.position(0)) + 1,
       .message = std::format(messages::WalkTargetNearEdge, running ? "runs" : "walks", x, z,
                              close->margin, close->needed, close->centreX, close->centreZ)});
}

} // namespace dwe::dwx::validation
