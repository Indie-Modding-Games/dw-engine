#include <StatusBuffs.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "mechanics/effects/effect_math.hpp"

namespace dwe::game::battle {

namespace {

namespace math = effect_math;

using BuffDisk = StatusBuffs::BuffDisk;
using BuffRings = StatusBuffs::BuffRings;
using BuffTrail = StatusBuffs::BuffTrail;
using BuffTrails = StatusBuffs::BuffTrails;
using TrailOffsets = std::array<std::array<std::int32_t, 4>, status_pools::BuffTrailCount>;

constexpr std::uint32_t RandMask = 0x7FFF;
constexpr std::int32_t One = 4096;
constexpr std::int32_t BodyScale = 200;
constexpr std::int32_t Percent = 100;

// BTL_initializeBuffTrails: eight directions an eighth of a turn apart (shuffled) plus up to 0x200,
// each a 0x3C-wide streak (30 either side) at 160 to 198 out, for a radius of 200; a streak is
// left every frame for 0x3B frames and lives 8.
constexpr std::int32_t TrailDirections = 8;
constexpr std::int32_t TrailSpread = 0x14;
constexpr std::int32_t TrailBase = 0x50;
constexpr std::int32_t TrailWiden = 200;
constexpr std::int32_t TrailJitter = 0x200;
constexpr std::int32_t TrailHalfWidth = 0x1E;
constexpr std::int32_t TrailRadius = 200;
constexpr std::int32_t TrailLife = 8;
constexpr std::int32_t TrailRiseTop = 100;
constexpr std::int32_t TrailRiseBottom = 0x25;
constexpr std::int32_t BuffTrailSpawnFrames = 0x3B;

// BTL_tickBuffDisk: grows from a third over 0xF frames, holds until 0x37 and shrinks to a tenth
// by 0x43, turning 0x32 a frame; BTL_addBuffDiskEffect: radius * 0xBB8 / 200 wide and
// height * 0xB22 / 200 tall.
constexpr std::int32_t BuffDiskFrames = 0x43;
constexpr std::int32_t DiskGrowFrames = 0xF;
constexpr std::int32_t DiskShrinkFrom = 0x37;
constexpr std::int32_t DiskTurn = 0x32;
constexpr std::int32_t DiskWidth = 0xBB8;
constexpr std::int32_t DiskHeight = 0xB22;
constexpr std::int32_t DiskShrinkPercent = 10;

// BTL_tickBuffRings: the same growth, held until 0x2D and down to 70 % by 0x39; ring j turns by
// 8 - 20 j about x and (8 - 4 j) * 5 about z each frame. BTL_addBuffRingsEffect: every ring starts
// at 0x258 on both, the scale 4096 less (200 - radius) * 2.
constexpr std::int32_t RingGrowFrames = 0xF;
constexpr std::int32_t RingShrinkFrom = 0x2D;
constexpr std::int32_t RingShrinkPercent = 70;
constexpr std::int32_t RingStartAngle = 0x258;
constexpr std::int32_t RingTurnX = 8;
constexpr std::int32_t RingTurnXStep = 20;
constexpr std::int32_t RingTurnZStep = 4;
constexpr std::int32_t RingTurnZScale = 5;
constexpr std::int32_t RingBodyRadius = 0xC8;
constexpr std::int32_t RingBodyScale = 400;

constexpr std::array<StatusVec3, 4> RingColors{{
    {180, 20, 255},
    {100, 20, 255},
    {235, 150, 220},
    {180, 180, 180},
}};

std::int32_t rand15(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

const Fighter* fighterAt(std::span<const Fighter> fighters, FighterId id) {
  return id < fighters.size() ? &fighters[id] : nullptr;
}

// A scale that grows from a third over `grow` frames, holds until `shrinkFrom` and shrinks to
// `percent` of the target by `end`.
std::int32_t pulse(std::int32_t target, std::int32_t frame, std::int32_t grow,
                   std::int32_t shrinkFrom, std::int32_t end, std::int32_t percent) {
  if (frame < grow) {
    return math::lerp(target / 3, target, 0, grow, frame);
  }
  if (frame < shrinkFrom) {
    return target;
  }
  return math::lerp(target, target * percent / Percent, shrinkFrom, end, frame);
}

// BTL_tickBuffDisk; the trails end with it.
void tickDisk(std::optional<BuffDisk>& slot, std::optional<BuffTrails>& trails) {
  BuffDisk& disk = *slot;
  if (disk.frame >= BuffDiskFrames) {
    slot.reset();
    trails.reset();
    return;
  }
  disk.scaleXZ = pulse(disk.targetXZ, disk.frame, DiskGrowFrames, DiskShrinkFrom, BuffDiskFrames,
                       DiskShrinkPercent);
  disk.scaleY = pulse(disk.targetY, disk.frame, DiskGrowFrames, DiskShrinkFrom, BuffDiskFrames,
                      DiskShrinkPercent);
  disk.rotationY += DiskTurn;
  ++disk.frame;
}

// BTL_tickBuffTrails: a new streak at the fighter's feet where it stands now.
void tickTrails(BuffTrails& trails, const TrailOffsets& offsets, const Fighter* body) {
  if (trails.frame >= 0 && trails.frame < BuffTrailSpawnFrames && body != nullptr) {
    const auto k = static_cast<std::size_t>(trails.frame % TrailDirections);
    const std::int32_t radius = body->combatant.radius;
    const std::array<std::int32_t, 4>& offset = offsets.at(k);
    // The battle's z is the console's the other way.
    const StatusVec3 a{body->position.x + (radius * offset[0] / TrailRadius), 0,
                       body->position.z - (radius * offset[1] / TrailRadius)};
    const StatusVec3 b{body->position.x + (radius * offset[2] / TrailRadius), 0,
                       body->position.z - (radius * offset[3] / TrailRadius)};
    trails.trails.at(k) = BuffTrail{.life = TrailLife, .corners = {a, b, a, b}};
  }
  for (BuffTrail& trail : trails.trails) {
    --trail.life;
    trail.corners[0][1] += TrailRiseTop;
    trail.corners[1][1] += TrailRiseTop;
    trail.corners[2][1] += TrailRiseBottom;
    trail.corners[3][1] += TrailRiseBottom;
  }
  ++trails.frame;
}

// BTL_tickBuffRings while the rings show: their scale and turns.
void turnRings(BuffRings& rings) {
  rings.scale = pulse(rings.target, rings.frame, RingGrowFrames, RingShrinkFrom,
                      StatusBuffs::BuffRingsShownFrames, RingShrinkPercent);
  for (std::size_t j = 0; j < StatusBuffs::BuffRingCount; ++j) {
    const auto ring = static_cast<std::int32_t>(j);
    // The console keeps 16 bits of each angle.
    rings.rotations.at(j)[0] =
        math::toShort(rings.rotations.at(j)[0] - (RingTurnX - (ring * RingTurnXStep)));
    rings.rotations.at(j)[1] = math::toShort(
        rings.rotations.at(j)[1] + ((RingTurnX - (ring * RingTurnZStep)) * RingTurnZScale));
  }
}

void tickRings(std::optional<BuffRings>& slot) {
  BuffRings& rings = *slot;
  if (rings.frame >= StatusBuffs::BuffRingsFrames) {
    slot.reset();
    return;
  }
  if (rings.frame < StatusBuffs::BuffRingsShownFrames) {
    turnRings(rings);
  }
  ++rings.frame;
}

} // namespace

// BTL_initializeBuffTrails: the directions drawn without repeating.
void StatusBuffs::rollTrails(ruleset::Random& random) {
  std::array<std::int32_t, TrailDirections> pool{};
  for (std::int32_t i = 0; i < TrailDirections; ++i) {
    pool.at(static_cast<std::size_t>(i)) = i;
  }
  for (std::int32_t i = 0; i < TrailDirections; ++i) {
    const std::int32_t left = TrailDirections - i;
    const std::int32_t r = rand15(random) % left;
    const std::int32_t k = pool.at(static_cast<std::size_t>(r));
    std::shift_left(pool.begin() + r, pool.begin() + left, 1);
    const std::int32_t reach = ((rand15(random) % TrailSpread) + TrailBase) * TrailWiden / Percent;
    const std::int32_t turn = (k * One / TrailDirections) + (rand15(random) % TrailJitter);
    const math::Matrix m = math::rotZYX({.x = 0, .y = turn, .z = 0});
    const math::Vector a = math::toShort(math::apply(m, {.x = TrailHalfWidth, .y = 0, .z = reach}));
    const math::Vector b =
        math::toShort(math::apply(m, {.x = -TrailHalfWidth, .y = 0, .z = reach}));
    trailOffsets_.at(static_cast<std::size_t>(i)) = {a.x, a.z, b.x, b.z};
  }
}

void StatusBuffs::addBuffDisk(FighterId fighter, const Fighter& body) {
  if (buffDisk_) {
    return;
  }
  buffDisk_ = BuffDisk{.fighter = fighter,
                       .frame = 0,
                       .rotationY = 0,
                       .scaleXZ = 0,
                       .scaleY = 0,
                       .targetXZ = body.combatant.radius * DiskWidth / BodyScale,
                       .targetY = body.combatant.height * DiskHeight / BodyScale};
  buffTrails_ = BuffTrails{.fighter = fighter, .frame = 0, .trails = {}};
}

void StatusBuffs::addBuffRings(FighterId fighter, const Fighter& body, CureKind kind) {
  if (buffRings_) {
    return;
  }
  BuffRings rings{.fighter = fighter,
                  .frame = 0,
                  .kind = static_cast<std::int32_t>(kind),
                  .scale = 0,
                  .target =
                      One - ((RingBodyRadius - body.combatant.radius) * RingBodyScale / BodyScale),
                  .rotations = {}};
  rings.rotations.fill({RingStartAngle, RingStartAngle});
  buffRings_ = rings;
}

StatusVec3 StatusBuffs::ringColor(std::int32_t kind) {
  return RingColors.at(static_cast<std::size_t>(std::clamp(kind, 0, 3)));
}

void StatusBuffs::tick(std::span<const Fighter> fighters) {
  if (buffDisk_) {
    tickDisk(buffDisk_, buffTrails_);
  }
  if (buffTrails_) {
    tickTrails(*buffTrails_, trailOffsets_, fighterAt(fighters, buffTrails_->fighter));
  }
  if (buffRings_) {
    tickRings(buffRings_);
  }
}

void StatusBuffs::clear() {
  buffDisk_.reset();
  buffTrails_.reset();
  buffRings_.reset();
}

} // namespace dwe::game::battle
