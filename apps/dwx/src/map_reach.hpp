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

// Where the player's body can walk on a map and what keeps it from an exit or an arrival, after
// the idea of the MIT-licensed dw1horizon project's reach and trap checker. The walk is a flood
// over a lattice of ReachStep units with the field's own step test (game/field/grid.hpp:
// stepCollides, the original's checkMapCollision), on the collision as the field loads it: the
// map's patches and the game pack's collision fixes applied.
namespace dwe::dwx {

inline constexpr std::int32_t ReachStep = 10;
// A point where none of these steps is free is one the player never leaves: the field's longest
// step (running, 50 units an original frame) in 32 directions.
inline constexpr std::int32_t DeadStepLength = 50;
inline constexpr std::int32_t DeadStepDirections = 32;

// Where the player appears entering the map through an exit that something leads to.
struct ReachArrival {
  std::int32_t exit = 0;
  glm::vec3 position{};
};

// An NPC the map's scripts can put on it whose touch starts its section, where its record stands,
// with its species' radius.
struct ReachNpc {
  std::size_t slot = 0;
  glm::vec3 position{};
  float radius = 0.0F;
};

struct ReachMap {
  std::string id;
  assets::MapCollision collision;
  std::vector<ReachArrival> arrivals;
  // Where the walk starts when no arrival is known (a map only a script's teleport enters): the
  // warps' spawns.
  std::vector<glm::vec3> fallbackStarts;
  // The exits that lead somewhere: the warp triggers the walk must reach.
  std::vector<std::int32_t> exits;
  // The cell values whose step section changes the map (field/script_warps): ways out too.
  std::vector<std::uint8_t> scriptExits;
  std::vector<ReachNpc> npcs;
};

enum class ReachProblem : std::uint8_t {
  // A free cell no walk from the arrivals enters, next to a wall, with a point where the body
  // can never move again: anything that puts the player there traps it.
  TrapCell,
  // The arrival's cell is blocked.
  ArrivalBlocked,
  // The arrival lies inside an NPC's body square (map.c: entityIsInEntity): its section starts as
  // the player arrives, and again whenever the player moves back into it.
  ArrivalInNpc,
  // No step from the arrival is free.
  ArrivalStuck,
  // The walk from the arrival reaches no exit nor a script's way out.
  ArrivalIsolated,
  // No walk from the arrivals reaches a cell of the exit's trigger.
  ExitUnreachable,
};

struct ReachFinding {
  ReachProblem problem = ReachProblem::TrapCell;
  assets::CollisionCell cell{};
  // The arrival's or the unreachable exit's.
  std::int32_t exit = 0;
  // ArrivalInNpc: the NPC record.
  std::size_t npc = 0;

  friend bool operator==(const ReachFinding&, const ReachFinding&) = default;
};

// What keeps a body of this radius from walking the map, in the order of the problems, then of the
// cells and exits.
[[nodiscard]] std::vector<ReachFinding> auditReach(const ReachMap& map, float radius);

// The probe of game::field::stepCollides for whole-unit points and steps along one axis, on blocked
// cells counted once per line of the grid: a walk asks it millions of times.
class ReachProbe {
public:
  ReachProbe(const assets::MapCollision& collision, float radius);

  // Whether a step (dx, 0) or (0, dz) that ends at (x, z) collides.
  [[nodiscard]] bool collides(std::int32_t x, std::int32_t z, std::int32_t dx,
                              std::int32_t dz) const;

  // The same for a step of one point on the lattice ReachStep units apart from the grid's corner:
  // point (i, j) stands at (i, j) * ReachStep - 5000.
  [[nodiscard]] bool collidesOnLattice(std::int32_t i, std::int32_t j, std::int32_t di,
                                       std::int32_t dj) const;

private:
  [[nodiscard]] bool lineBlocked(const std::vector<std::int32_t>& counts, std::int32_t along,
                                 std::int32_t from, std::int32_t to) const;

  float radius_ = 0.0F;
  // Blocked cells before each row of a column, and before each column of a row.
  std::vector<std::int32_t> columns_;
  std::vector<std::int32_t> rows_;
  // The grid lines of a lattice coordinate's leading edges and of its body's sides.
  std::vector<std::int32_t> ahead_;
  std::vector<std::int32_t> behind_;
  std::vector<std::int32_t> low_;
  std::vector<std::int32_t> high_;
};

// Whether a body of this radius at `position` can never move again.
[[nodiscard]] bool deadPoint(const assets::MapCollision& collision, glm::vec3 position,
                             float radius);

// The findings of a map of the stack, and the file its data comes from.
struct MapReach {
  std::string map;
  std::string file;
  std::vector<ReachFinding> findings;
};

// The audit of every map of data/maps that has data, as the field loads it, with the arrivals of
// every map's warps and of the scripts' (field/script_warps; not those whose arrival section places
// the player), the NPCs of field/npc_spawns that talk on touch and the
// player's radius of field/rules. Nothing when the stack has no game pack (no collision fixes): the
// original's maps are known to fail it there.
[[nodiscard]] core::Result<std::vector<MapReach>>
auditStackReach(const assets::VirtualFileSystem& vfs);

// A finding as dwx validate prints it.
[[nodiscard]] std::string reachMessage(std::string_view map, const ReachFinding& finding);

// The findings the audit allows: what cannot be fixed without disc data dwe cannot rebuild, each
// with its reason (docs/architecture/game-variants.md, «Original bugs»).
struct AllowedReach {
  std::string_view map;
  ReachProblem problem;
  std::int32_t exit = 0;
  std::string_view reason;
};
[[nodiscard]] bool allowedReach(std::string_view map, const ReachFinding& finding);

} // namespace dwe::dwx
