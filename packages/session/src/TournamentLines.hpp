#pragma once

#include <SessionMapHeadLines.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class TournamentTables;

// The tournaments' texts: the cups' grade marks and the MAPHEAD lines of the registration and the
// medal, read once when first asked for.
class TournamentLines {
public:
  TournamentLines(const assets::VirtualFileSystem* files, std::shared_ptr<MapHeadLineCache> cache,
                  const TournamentTables& tables)
      : files_(files), cache_(std::move(cache)), tables_(&tables) {}

  // A cup's grade mark (TOURNAMENT_GRADES); empty when unknown.
  [[nodiscard]] std::string grade(std::int32_t cup) const;
  // The key of a MAPHEAD line of the registration's section; empty when unknown.
  [[nodiscard]] std::string lineKey(std::int32_t line);
  // The key of a line of a MAPHEAD section; empty when unknown.
  [[nodiscard]] std::string sectionLineKey(std::int32_t section, std::int32_t line);

private:
  const assets::VirtualFileSystem* files_;
  std::shared_ptr<MapHeadLineCache> cache_;
  const TournamentTables* tables_;
  std::optional<MapHeadLineTables> lineTables_;
};

} // namespace dwe::session
