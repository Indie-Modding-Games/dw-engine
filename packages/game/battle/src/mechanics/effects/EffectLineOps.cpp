#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// What the technique effects draw as lines: the lines and wireframes (battle_effect.c:
// BTL_renderEFELine, BTL_renderWireframeGrid, BTL_renderWireframeBox), the ribbons of light
// (BTL_initializeRibbonPoints, BTL_tickRibbonPoints, BTL_renderRibbonStrip) and the camera the
// scripts project with (BTL_projectPositionToScreen, BTL_setupFixedCamera, BTL_restoreCameraView,
// BTL_getViewportDistance, BTL_getCameraRotation); the arguments come in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t ByteMask = 0xFF;
constexpr std::int32_t Int16Bytes = 2;
constexpr std::int32_t OrderingTableEntries = 0x1000;
// The ordering-table entry of a projected point is SZ / 16 (BTL_projectPositionToScreen:
// otz << 2 >> 4).
constexpr std::int32_t OrderShift = 4;

// battle_effect.c: the ribbons: 10 points (SVECTOR: x, y, z, pad), first x -0x708 and 0x190
// apart, y from -0x96 to 0x96 and a drift (pad) from -0x1e to 0x1e; each frame a point whose turn
// it is ((frame + 8 i) % 10 == 0) takes a new drift from -0xf to 0xf, and y and z drift by it
// within -0x96 and 0x96. The strip runs 0x1f4 above and 0xc8 below the points.
constexpr std::int32_t RibbonPoints = static_cast<std::int32_t>(EffectRibbon::Points);
constexpr std::int32_t RibbonPointBytes = 8;
constexpr std::int32_t RibbonFirstX = -0x708;
constexpr std::int32_t RibbonStepX = 0x190;
constexpr std::int32_t RibbonSway = 0x96;
constexpr std::int32_t RibbonFirstDrift = 0x1E;
constexpr std::int32_t RibbonDrift = 0xF;
constexpr std::int32_t RibbonTurns = 10;
constexpr std::int32_t RibbonTurnStep = 8;
constexpr std::int32_t RibbonAbove = 0x1F4;
constexpr std::int32_t RibbonBelow = 0xC8;
// BTL_RIBBON_COLORS: the colour goes from one to the next over 10 frames, round the three.
constexpr std::array<EffectVector, 3> RibbonColors = {
    EffectVector{.x = 0x7C, .y = 0x7C, .z = 0x7C}, EffectVector{.x = 0x00, .y = 0x7C, .z = 0x7C},
    EffectVector{.x = 0x3C, .y = 0x7C, .z = 0x3C}};
constexpr std::int32_t RibbonColorFrames = 10;
// It fades in over frames 1 to 7 and out over 0x17 to 0x1e (4096 is full).
constexpr std::int32_t RibbonFadeInStart = 1;
constexpr std::int32_t RibbonFadeInEnd = 7;
constexpr std::int32_t RibbonFadeOutStart = 0x17;
constexpr std::int32_t RibbonFadeOutEnd = 0x1E;
constexpr std::int32_t RibbonFadeSwitch = 0xF;
constexpr std::int32_t FixedOne = 4096;
constexpr std::int32_t FixedShift = 12;
// BTL_renderEFELine: drawn between entries 0x20 and 0x1000 (both out); flag 0x20 draws it four
// times a pixel round (BTL_LINE_OFFSET_X/Y) at half the colour, added (mode 5).
constexpr std::int32_t LineNearest = 0x20;
constexpr std::int32_t LineGlowFlag = 0x20;
constexpr std::array<EffectScreenPoint, 4> LineGlowOffsets = {
    EffectScreenPoint{.x = 1, .y = 0}, EffectScreenPoint{.x = 0, .y = 1},
    EffectScreenPoint{.x = -1, .y = 0}, EffectScreenPoint{.x = 0, .y = -1}};
constexpr std::int32_t Percent = 100;
constexpr std::int32_t LineGlowPercent = 50;
// BTL_renderParallelLines: a line is drawn when both ends are between 0x200 and 0x10000 of view
// depth (worldPosToScreenPos: otz << 2), at entry 0xffd.
constexpr std::int32_t GridNearest = 0x200;
constexpr std::int32_t GridFarthest = 0x10000;
constexpr std::int32_t GridOrder = 0xFFD;
constexpr std::int32_t OtzMask = ~3;
// BTL_renderWireframeBox: the box's corners (BTL_WIREFRAME_BOX_SIGN_X/Y/Z) and its four LINE_F4
// (BTL_WIREFRAME_BOX_LINES), at entry 0x22.
constexpr std::array<EffectVector, 8> BoxSigns = {
    EffectVector{.x = -1, .y = -1, .z = -1}, EffectVector{.x = 1, .y = -1, .z = -1},
    EffectVector{.x = 1, .y = 1, .z = -1},   EffectVector{.x = -1, .y = 1, .z = -1},
    EffectVector{.x = -1, .y = -1, .z = 1},  EffectVector{.x = 1, .y = -1, .z = 1},
    EffectVector{.x = 1, .y = 1, .z = 1},    EffectVector{.x = -1, .y = 1, .z = 1}};
constexpr std::array<std::array<std::size_t, 4>, 4> BoxLines = {
    std::array<std::size_t, 4>{0, 1, 2, 3}, std::array<std::size_t, 4>{5, 4, 7, 6},
    std::array<std::size_t, 4>{1, 5, 6, 2}, std::array<std::size_t, 4>{4, 0, 3, 7}};
constexpr std::int32_t BoxOrder = 0x22;

using fx::interpolateClamped;

std::int32_t int16(std::int32_t value) {
  return static_cast<std::int16_t>(value);
}

// A CVECTOR from a colour of three int32.
EffectVector byteColor(const EffectVector& color) {
  return {.x = color.x & ByteMask, .y = color.y & ByteMask, .z = color.z & ByteMask};
}

EffectVector sum(const EffectVector& a, const EffectVector& b) {
  return {.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

// battle_effect.c: BTL_renderEFELine: x0, y0, x1, y1 (from the projection's centre, as drawLine2P
// takes them), colour, entry, flags.
void line(const EffectOp& op, const EffectArgs& args) {
  const std::int32_t order = args[5];
  if (order <= LineNearest || order >= OrderingTableEntries) {
    return;
  }
  const EffectVector color = op.slot.vectorAt(args[4]);
  const EffectScreenPoint centre = op.engine.camera.view().centre;
  const auto at = [&](std::int32_t x, std::int32_t y, EffectScreenPoint offset) {
    return EffectScreenPoint{.x = x + offset.x + centre.x, .y = y + offset.y + centre.y};
  };
  if ((args[6] & LineGlowFlag) == 0) {
    op.draw(EffectScreenLine{.from = at(args[0], args[1], {}),
                             .to = at(args[2], args[3], {}),
                             .color = byteColor(color),
                             .order = order});
    return;
  }
  const auto half = [](std::int32_t channel) {
    return (channel * LineGlowPercent / Percent) & ByteMask;
  };
  for (const EffectScreenPoint& offset : LineGlowOffsets) {
    op.draw(EffectScreenLine{.from = at(args[0], args[1], offset),
                             .to = at(args[2], args[3], offset),
                             .color = {.x = half(color.x), .y = half(color.y), .z = half(color.z)},
                             .blend = EffectBlend::Add,
                             .order = order});
  }
}

// battle_effect.c: BTL_renderParallelLines: count + 1 lines from a to b, both moving by the step,
// placed from the screen's centre whatever the drawing offset, opaque at entry 0xffd.
void parallelLines(const EffectOp& op, EffectVector a, EffectVector b, std::int32_t count,
                   const EffectVector& step, const EffectVector& color) {
  const auto near = [](std::int32_t depth) {
    depth &= OtzMask;
    return depth > GridNearest && depth < GridFarthest;
  };
  for (std::int32_t i = 0; i <= count; ++i) {
    const auto [from, fromDepth] = op.engine.camera.project(a);
    const auto [to, toDepth] = op.engine.camera.project(b);
    if (near(fromDepth) && near(toDepth)) {
      op.draw(
          EffectScreenLine{.from = from, .to = to, .color = byteColor(color), .order = GridOrder});
    }
    a = fx::toShort(sum(a, step));
    b = fx::toShort(sum(b, step));
  }
}

// battle_effect.c: BTL_renderWireframeGrid: origin, angles, colour, x1, x2, count across, z1, z2,
// count along, y. The rectangle (x1..x2, y, z1..z2), turned by the angles (RotMatrixZYX) and moved
// to the origin, is crossed by count + 1 lines each way.
void wireframeGrid(const EffectOp& op, const EffectArgs& args) {
  const EffectVector origin = fx::toShort(op.slot.vectorAt(args[0]));
  const EffectMatrix turn = fx::rotZYX(fx::toShort(op.slot.vectorAt(args[1])));
  // An array of three int32 (BTL_renderParallelLines: setRGB0 of col[0..2]).
  const EffectVector color = op.slot.vectorAt(args[2]);
  const auto corner = [&](std::int32_t x, std::int32_t z) {
    return fx::toShort(fx::apply(turn, {.x = int16(x), .y = int16(args[9]), .z = int16(z)}));
  };
  const EffectVector p0 = corner(args[3], args[6]);
  const EffectVector p1 = corner(args[4], args[6]);
  const EffectVector p2 = corner(args[3], args[7]);
  const auto step = [](const EffectVector& from, const EffectVector& to, std::int32_t count) {
    return EffectVector{.x = int16((to.x - from.x) / count),
                        .y = int16((to.y - from.y) / count),
                        .z = int16((to.z - from.z) / count)};
  };
  const std::int32_t across = int16(args[5]);
  const std::int32_t along = int16(args[8]);
  if (across != 0) {
    parallelLines(op, sum(origin, p0), sum(origin, p2), across, step(p0, p1, across), color);
  }
  if (along != 0) {
    parallelLines(op, sum(origin, p0), sum(origin, p1), along, step(p0, p2, along), color);
  }
}

// battle_effect.c: BTL_renderWireframeBox: centre, half extents, colour. The box's eight corners,
// turned by the instance's angles (RotMatrixZYX), its twelve edges as four LINE_F4 (three segments
// each) placed from the screen's centre whatever the drawing offset, opaque at entry 0x22.
void wireframeBox(const EffectOp& op, const EffectArgs& args) {
  const EffectMatrix turn = fx::rotZYX(fx::toShort(op.instanceRotation()));
  const EffectVector centre = fx::toShort(op.slot.vectorAt(args[0]));
  const EffectVector extent = fx::toShort(op.slot.vectorAt(args[1]));
  const EffectVector color = byteColor(op.slot.vectorAt(args[2]));
  std::array<EffectScreenPoint, BoxSigns.size()> corners{};
  for (std::size_t i = 0; i < BoxSigns.size(); ++i) {
    const EffectVector& sign = BoxSigns.at(i);
    const EffectVector turned = fx::toShort(fx::apply(turn, {.x = int16(extent.x * sign.x),
                                                             .y = int16(extent.y * sign.y),
                                                             .z = int16(extent.z * sign.z)}));
    corners.at(i) = op.engine.camera.project(fx::toShort(sum(turned, centre))).first;
  }
  for (const auto& strip : BoxLines) {
    for (std::size_t k = 1; k < strip.size(); ++k) {
      op.draw(EffectScreenLine{.from = corners.at(strip.at(k - 1)),
                               .to = corners.at(strip.at(k)),
                               .color = color,
                               .order = BoxOrder});
    }
  }
}

// battle_effect.c: BTL_initializeRibbonPoints.
void initRibbon(const EffectOp& op, const EffectArgs& args) {
  for (std::int32_t i = 0; i < RibbonPoints; ++i) {
    const std::int32_t at = args[0] + (i * RibbonPointBytes);
    op.slot.write(at, EffectWidth::Int16, (i * RibbonStepX) + RibbonFirstX);
    op.slot.write(at + Int16Bytes, EffectWidth::Int16,
                  op.engine.rolls.inRange(-RibbonSway, RibbonSway));
    op.slot.write(at + (3 * Int16Bytes), EffectWidth::Int16,
                  op.engine.rolls.inRange(-RibbonFirstDrift, RibbonFirstDrift));
    op.slot.write(at + (2 * Int16Bytes), EffectWidth::Int16, 0);
  }
}

// battle_effect.c: BTL_tickRibbonPoints, on the running instance's frame.
void tickRibbon(const EffectOp& op, const EffectArgs& args) {
  const std::int32_t frame = op.instanceFrame();
  for (std::int32_t i = 0; i < RibbonPoints; ++i) {
    const std::int32_t at = args[0] + (i * RibbonPointBytes);
    if ((frame + (i * RibbonTurnStep)) % RibbonTurns == 0) {
      op.slot.write(at + (3 * Int16Bytes), EffectWidth::Int16,
                    op.engine.rolls.inRange(-RibbonDrift, RibbonDrift));
    }
    const std::int32_t drift = op.slot.read(at + (3 * Int16Bytes), EffectWidth::Int16);
    for (const std::int32_t axis : {at + Int16Bytes, at + (2 * Int16Bytes)}) {
      const std::int32_t moved = op.slot.read(axis, EffectWidth::Int16) + drift;
      op.slot.write(axis, EffectWidth::Int16, std::clamp(moved, -RibbonSway, RibbonSway));
    }
  }
}

// The ribbon's colour on a frame: round BTL_RIBBON_COLORS, faded in and out.
EffectVector ribbonColor(std::int32_t frame) {
  const auto from = static_cast<std::size_t>(static_cast<std::uint32_t>(frame / RibbonColorFrames) %
                                             RibbonColors.size());
  const EffectVector& a = RibbonColors.at(from);
  const EffectVector& b = RibbonColors.at((from + 1) % RibbonColors.size());
  const std::int32_t step = frame % RibbonColorFrames;
  const std::int32_t fade =
      frame < RibbonFadeSwitch
          ? interpolateClamped(RibbonFadeInStart, RibbonFadeInEnd, frame, 0, FixedOne)
          : interpolateClamped(RibbonFadeOutStart, RibbonFadeOutEnd, frame, FixedOne, 0);
  const auto channel = [&](std::int32_t start, std::int32_t end) {
    // A CVECTOR byte.
    return ((interpolateClamped(0, RibbonColorFrames, step, start, end) & ByteMask) * fade >>
            FixedShift) &
           ByteMask;
  };
  return {.x = channel(a.x, b.x), .y = channel(a.y, b.y), .z = channel(a.z, b.z)};
}

// battle_effect.c: BTL_renderRibbonStrip: points, scale, width (unused). The strip is placed by the
// instance's rotation (RotMatrixYXZ), the scale and its position; its colour goes round
// BTL_RIBBON_COLORS on the instance's frame and fades in and out.
void ribbon(const EffectOp& op, const EffectArgs& args) {
  EffectRibbon ribbon;
  ribbon.color = ribbonColor(op.instanceFrame());
  const EffectMatrix place =
      fx::scaled(fx::rotYXZ(fx::toShort(op.instanceRotation())), op.slot.vectorAt(args[1]));
  const EffectVector at = op.instancePosition();
  const auto world = [&](const EffectVector& local) { return sum(fx::apply(place, local), at); };
  for (std::size_t i = 0; i < EffectRibbon::Points; ++i) {
    const std::int32_t point = args[0] + (static_cast<std::int32_t>(i) * RibbonPointBytes);
    const EffectVector local{.x = op.slot.read(point, EffectWidth::Int16),
                             .y = op.slot.read(point + Int16Bytes, EffectWidth::Int16),
                             .z = op.slot.read(point + (2 * Int16Bytes), EffectWidth::Int16)};
    ribbon.top.at(i) = world({.x = local.x, .y = local.y - RibbonAbove, .z = local.z});
    ribbon.bottom.at(i) = world({.x = local.x, .y = local.y + RibbonBelow, .z = local.z});
  }
  op.draw(ribbon);
}

// battle_effect.c: BTL_projectPositionToScreen: position, x, y and depth out.
void projectToScreen(const EffectOp& op, const EffectArgs& args) {
  const auto [pixel, depth] = op.engine.camera.project(op.slot.vectorAt(args[0]));
  op.slot.write(args[1], EffectWidth::Int32, pixel.x);
  op.slot.write(args[2], EffectWidth::Int32, pixel.y);
  op.slot.write(args[3], EffectWidth::Int32, depth >> OrderShift);
}

// battle_effect.c: BTL_getViewportDistance and BTL_getViewportDistance2: the projection distance
// now in use (Confused Storm puts its spiral that far in front of the camera).
void viewportDistance(const EffectOp& op, const EffectArgs& args) {
  op.slot.write(args[0], EffectWidth::Int32, op.engine.camera.distance());
}

constexpr auto LineOps = std::to_array<EffectOpEntry>({
    {.name = "render_line", .run = line, .minArgs = 7},
    {.name = "render_wireframe_grid", .run = wireframeGrid, .minArgs = 10},
    {.name = "render_wireframe_box", .run = wireframeBox, .minArgs = 3},
    {.name = "init_ribbon_points", .run = initRibbon, .minArgs = 1},
    {.name = "tick_ribbon_points", .run = tickRibbon, .minArgs = 1},
    {.name = "render_ribbon", .run = ribbon, .minArgs = 3},
    {.name = "project_to_screen", .run = projectToScreen, .minArgs = 4},
    {.name = "setup_fixed_camera",
     .run = [](const EffectOp& op, const EffectArgs&) { op.engine.camera.setFixed(true); }},
    {.name = "restore_camera",
     .run = [](const EffectOp& op, const EffectArgs&) { op.engine.camera.setFixed(false); }},
    {.name = "get_viewport_distance", .run = viewportDistance, .minArgs = 1},
    {.name = "get_viewport_distance_2", .run = viewportDistance, .minArgs = 1},
    // battle_effect.c: BTL_getCameraRotation: the angles (matrixToEuler2) of the camera's
    // view-to-world rotation.
    {.name = "get_camera_rotation",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.setVector(
               args[0], fx::toShort(fx::eulerYXZ(fx::transposed(op.engine.camera.view().camera))));
         },
     .minArgs = 1},
});

} // namespace

bool lineOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(LineOps, op, name, args);
}

} // namespace dwe::game::battle
