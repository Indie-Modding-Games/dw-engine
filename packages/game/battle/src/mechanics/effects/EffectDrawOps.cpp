#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// The sub-ops that draw with the slot's texture and model, and their state; the arguments come in
// push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t ByteMask = 0xFF;
constexpr std::int32_t Int32Bytes = 4;
// BTL_renderCenteredSprite: no turn, semi-transparent with rate 1 (add), the first palette row.
constexpr std::int32_t CenteredAttribute = 5;
// GsSPRITE attribute bits 28 to 31 as the scripts give them (attribute << 28): the rate, the
// semi-transparency switch and the display-off bit.
constexpr std::int32_t RateMask = 3;
constexpr std::int32_t SemiTransparentBit = 4;
constexpr std::int32_t HiddenBit = 8;
// The scripts' -1 for "no keyframes" (BTL_initializeUVAnim).
constexpr std::int32_t NoKeyframes = -1;
// EfeUvKeyframe: s16 frames, s8 du, s8 dv, after an s32 count.
constexpr std::int32_t KeyframeBytes = 4;

EffectBlend blendOf(std::int32_t attribute) {
  if ((attribute & SemiTransparentBit) == 0) {
    return EffectBlend::Opaque;
  }
  return static_cast<EffectBlend>(attribute & RateMask);
}

EffectVector colorBytes(const EffectVector& color) {
  return {.x = color.x & ByteMask, .y = color.y & ByteMask, .z = color.z & ByteMask};
}

// An object of the slot's model, or none past it.
std::optional<std::size_t> modelObject(const EffectSlot& slot, std::int32_t value) {
  if (value < 0 || std::cmp_greater_equal(value, slot.script.modelObjects)) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(value);
}

// BTL_renderProjectedSprite, and BTL_renderCenteredSprite, which pushes width + 1, height + 1, its
// centre as the pivot, no turn, attribute 5 and the first palette row.
void sprite(const EffectOp& op, const EffectArgs& args, bool centred) {
  EffectSprite sprite;
  sprite.position = op.slot.vectorAt(args[0]);
  sprite.color = colorBytes(op.slot.vectorAt(args[1]));
  sprite.scaleX = args[2];
  sprite.scaleY = args[3];
  sprite.u = args[4];
  sprite.v = args[5];
  sprite.width = centred ? args[6] + 1 : args[6];
  sprite.height = centred ? args[7] + 1 : args[7];
  sprite.pivotX = centred ? args[6] / 2 : args[8];
  sprite.pivotY = centred ? args[7] / 2 : args[9];
  sprite.rotate = centred ? 0 : args[10];
  const std::int32_t attribute = centred ? CenteredAttribute : args[11];
  sprite.blend = blendOf(attribute);
  sprite.clutRow = centred ? 0 : args[12];
  if ((attribute & HiddenBit) == 0) {
    op.draw(sprite);
  }
}

// The object's model with the colour and texels its scripts gave it.
EffectModel modelOf(const EffectSlot& slot, std::int32_t object, std::size_t which) {
  EffectModel model;
  model.object = object;
  model.color = slot.objectColors[which];
  model.uOffset = slot.uvAnims[which].u;
  model.vOffset = slot.uvAnims[which].v;
  return model;
}

// BTL_drawTMD (RotMatrix) and BTL_drawTMDYXZ (RotMatrixYXZ): the instance's rotation scaled by the
// vector, at its position.
void drawTmd(const EffectOp& op, const EffectArgs& args, bool yxz) {
  const std::optional<std::size_t> which = modelObject(op.slot, args[0]);
  if (!which) {
    return;
  }
  const EffectVector turn = fx::toShort(op.instanceRotation());
  EffectModel model = modelOf(op.slot, args[0], *which);
  model.transform =
      fx::scaled(yxz ? fx::rotYXZ(turn) : fx::rotXYZ(turn), op.slot.vectorAt(args[1]));
  model.transform.t = op.instancePosition();
  op.draw(model);
}

// BTL_drawTMDScreenSpace: as draw_tmd_yxz, but the instance's place is in front of the camera (its
// view space, moved by the drawing offset's distance from the screen's centre); drawn here at the
// world place the camera sees there.
void drawTmdOnScreen(const EffectOp& op, const EffectArgs& args) {
  const std::optional<std::size_t> which = modelObject(op.slot, args[0]);
  if (!which) {
    return;
  }
  const EffectVector turn = fx::toShort(op.instanceRotation());
  const EffectMatrix seen = fx::scaled(fx::rotYXZ(turn), op.slot.vectorAt(args[1]));
  const EffectVector at = op.instancePosition();
  const EffectCamera& camera = op.engine.camera;
  const EffectMatrix view = camera.worldToScreen();
  const EffectMatrix back = fx::transposed(view);
  const EffectVector away{.x = at.x - camera.view().centre.x - view.t.x,
                          .y = at.y - camera.view().centre.y - view.t.y,
                          .z = at.z - view.t.z};
  EffectModel model = modelOf(op.slot, args[0], *which);
  model.transform = fx::multiply(back, seen);
  model.transform.t = fx::apply(back, away);
  op.draw(model);
}

// BTL_setEFEModelObjectColor: each primitive's colour bytes.
void setModelObjectColor(const EffectOp& op, const EffectArgs& args) {
  if (const std::optional<std::size_t> which = modelObject(op.slot, args[0])) {
    op.slot.objectColors[*which] = colorBytes(op.slot.vectorAt(args[1]));
  }
}

// BTL_initializeUVAnim: an object outside the model ends the script and fails a loading slot.
void initUvAnim(const EffectOp& op, const EffectArgs& args) {
  EffectSlot& slot = op.slot;
  const std::optional<std::size_t> which = modelObject(slot, args[0]);
  if (!which) {
    slot.failed = slot.failed || !op.registers().current;
    op.abort();
    return;
  }
  if (args[2] == NoKeyframes) {
    return;
  }
  EffectUvAnim& anim = slot.uvAnims[*which];
  anim.keyframes = static_cast<std::uint32_t>(args[2]);
  anim.count = slot.read(args[2], EffectWidth::Int32);
  anim.keyframe = 0;
  anim.keyframeFrame = 0;
  anim.frame = 1;
  anim.loopFrames = 0;
  for (std::int32_t k = 0; k < anim.count; ++k) {
    anim.loopFrames += slot.read(args[2] + Int32Bytes + (k * KeyframeBytes), EffectWidth::Int16);
  }
}

void uvAnimFrame(const EffectOp& op, const EffectArgs& args) {
  if (const std::optional<std::size_t> which = modelObject(op.slot, args[1])) {
    op.slot.write(args[0], EffectWidth::Int32, op.slot.uvAnims[*which].frame);
  }
}

constexpr auto DrawOps = std::to_array<EffectOpEntry>({
    {.name = "render_projected_sprite",
     .run = [](const EffectOp& op, const EffectArgs& args) { sprite(op, args, false); }},
    {.name = "render_centered_sprite",
     .run = [](const EffectOp& op, const EffectArgs& args) { sprite(op, args, true); }},
    {.name = "draw_tmd",
     .run = [](const EffectOp& op, const EffectArgs& args) { drawTmd(op, args, false); }},
    {.name = "draw_tmd_yxz",
     .run = [](const EffectOp& op, const EffectArgs& args) { drawTmd(op, args, true); }},
    {.name = "draw_tmd_on_screen", .run = drawTmdOnScreen},
    {.name = "set_model_object_color", .run = setModelObjectColor},
    {.name = "init_uv_anim", .run = initUvAnim},
    {.name = "get_uv_anim_frame", .run = uvAnimFrame},
});

// One frame of an object's UV animation.
void tickUvAnim(const EffectSlot& slot, EffectUvAnim& anim) {
  const auto keyframeAt = [&](std::int32_t k) {
    return static_cast<std::int32_t>(*anim.keyframes) + Int32Bytes + (k * KeyframeBytes);
  };
  ++anim.keyframeFrame;
  if (anim.keyframeFrame >= slot.read(keyframeAt(anim.keyframe), EffectWidth::Int16)) {
    anim.keyframeFrame = 0;
    anim.keyframe = anim.keyframe + 1 >= anim.count ? 0 : anim.keyframe + 1;
    anim.u += slot.read(keyframeAt(anim.keyframe) + 2, EffectWidth::Int8);
    anim.v += slot.read(keyframeAt(anim.keyframe) + 3, EffectWidth::Int8);
  }
  ++anim.frame;
  if (anim.loopFrames > 0) {
    anim.frame %= anim.loopFrames;
  }
}

} // namespace

bool drawOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(DrawOps, op, name, args);
}

// battle_effect.c: BTL_tickEFEUVAnimation: each keyframe moves the object's texels by its du, dv
// once its frames have passed; after the last the first comes again.
void tickUvAnims(EffectSlot& slot) {
  for (EffectUvAnim& anim : slot.uvAnims) {
    if (anim.count != 0 && anim.keyframes) {
      tickUvAnim(slot, anim);
    }
  }
}

} // namespace dwe::game::battle
