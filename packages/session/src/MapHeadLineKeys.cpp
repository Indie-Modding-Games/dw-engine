#include <CoreLog.hpp>
#include <MapHeadLineKeys.hpp>

#include <cstddef>
#include <utility>

namespace dwe::session {

void MapHeadLineKeys::load(std::string_view port) {
  if (auto loaded = tryLoad(); !loaded) {
    core::logWarning("[port:{}] resolveMapHeadEntry: {}", port, loaded.error().message);
  }
}

core::Result<void> MapHeadLineKeys::tryLoad() {
  if (tables_ || files_ == nullptr) {
    return {};
  }
  auto tables = readMapHeadLineTables(*files_, cache_.get());
  if (!tables) {
    return std::unexpected{tables.error()};
  }
  tables_ = std::move(*tables);
  return {};
}

std::string MapHeadLineKeys::keyOf(std::int32_t section, std::int32_t line) const {
  if (!tables_ || line < 0) {
    return {};
  }
  const auto table = tables_->find(section);
  const auto at = static_cast<std::size_t>(line);
  if (table == tables_->end() || at >= table->second.size()) {
    return {};
  }
  return table->second[at];
}

} // namespace dwe::session
