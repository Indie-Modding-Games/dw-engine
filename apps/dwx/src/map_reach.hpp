#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/core/error.hpp>

#include <glm/vec3.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::dwx {

inline constexpr std::int32_t ReachStep = 10;
inline constexpr std::int32_t DeadStepLength = 50;
inline constexpr std::int32_t DeadStepDirections = 32;

struct ReachArrival {
  std::int32_t exit = 0;
  glm::vec3 position{};
};

struct ReachNpc {
  std::size_t slot = 0;
  glm::vec3 position{};
  float radius = 0.0F;
};

struct ReachMap {
  std::string id;
  assets::MapCollision collision;
  std::vector<ReachArrival> arrivals;
  std::vector<glm::vec3> fallbackStarts;
  std::vector<std::int32_t> exits;
  std::vector<std::uint8_t> scriptExits;
  std::vector<ReachNpc> npcs;
};

enum class ReachProblem : std::uint8_t {
  TrapCell,
  ArrivalBlocked,
  ArrivalInNpc,
  ArrivalStuck,
  ArrivalIsolated,
  ExitUnreachable,
};

struct ReachFinding {
  ReachProblem problem = ReachProblem::TrapCell;
  assets::CollisionCell cell{};
  std::int32_t exit = 0;
  std::size_t npc = 0;

  friend bool operator==(const ReachFinding&, const ReachFinding&) = default;
};

[[nodiscard]] std::vector<ReachFinding> auditReach(const ReachMap& map, float radius);

class ReachProbe {
public:
  ReachProbe(const assets::MapCollision& collision, float radius);

  [[nodiscard]] bool collides(std::int32_t x, std::int32_t z, std::int32_t dx,
                              std::int32_t dz) const;

  // Point (i, j) stands at (i, j) * ReachStep - 5000.
  [[nodiscard]] bool collidesOnLattice(std::int32_t i, std::int32_t j, std::int32_t di,
                                       std::int32_t dj) const;

private:
  [[nodiscard]] bool lineBlocked(const std::vector<std::int32_t>& counts, std::int32_t along,
                                 std::int32_t from, std::int32_t to) const;

  float radius_ = 0.0F;
  std::vector<std::int32_t> columns_;
  std::vector<std::int32_t> rows_;
  std::vector<std::int32_t> ahead_;
  std::vector<std::int32_t> behind_;
  std::vector<std::int32_t> low_;
  std::vector<std::int32_t> high_;
};

[[nodiscard]] bool deadPoint(const assets::MapCollision& collision, glm::vec3 position,
                             float radius);

struct MapReach {
  std::string map;
  std::string file;
  std::vector<ReachFinding> findings;
};

[[nodiscard]] core::Result<std::vector<MapReach>>
auditStackReach(const assets::VirtualFileSystem& vfs);

[[nodiscard]] std::string reachMessage(std::string_view map, const ReachFinding& finding);

struct AllowedReach {
  std::string_view map;
  ReachProblem problem;
  std::int32_t exit = 0;
  std::string_view reason;
};
[[nodiscard]] bool allowedReach(std::string_view map, const ReachFinding& finding);

} // namespace dwe::dwx
