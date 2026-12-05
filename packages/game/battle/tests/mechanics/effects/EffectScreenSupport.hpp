#pragma once

#include <EffectRunner.hpp>
#include <EffectScript.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// What the screen tests of the effect runner share: a runner without sounds, made-up render
// scripts and the instructions they are written with.
namespace dwe::game::battle::effect_tests {

using dwe::assets::EffectScript;
using dwe::game::battle::EffectBlend;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::EffectScreenPoint;
using dwe::game::battle::EffectScreenQuad;
using dwe::game::battle::EffectView;
using dwe::game::battle::SilentEffectSounds;

// A made-up technique whose one sub-effect runs `render` (instructions from 0x0122 on) as its
// render script every frame, over `data` (data items after the instance table).
EffectScript renderingScript(std::string_view render, std::string_view data);
// The screen quads of one frame of a made-up technique.
std::vector<EffectScreenQuad> screenQuads(EffectRunner& runner);
std::vector<EffectScreenQuad> firstFrame(EffectRunner& runner, const EffectScript& script);
std::vector<EffectScreenLine> screenLines(const EffectRunner& runner);
// The screen quads of the first frame of a made-up technique run without sounds under `view`.
std::vector<EffectScreenQuad> firstFrameUnder(const EffectView& view, const EffectScript& script);
// A camera `distance` in front of the origin on z, projecting at 512.
EffectView cameraAt(std::int32_t distance);

// One instruction of a made-up script at `address`, then the next free address. The script runs its
// instructions in address order, so the helpers that take `address` are called one statement after
// another: as operands of one expression (a + b) any compiler may call them in either order.
std::string instruction(std::int32_t& address, std::string_view body);
std::string pushes(std::int32_t& at, std::initializer_list<std::string_view> values);
std::string subOf(std::int32_t& at, std::string_view name, std::size_t count);
// copy_vector of the zero vector at base+0x00f0 into the instance's place and angles.
std::string zeroInstance(std::int32_t& at);

// render_screen_sprite (its args only count them) of a 16 x 32 sprite at u 96 pivoting on (8, 31),
// with the given place, turn, entry, scale x and palette row; a value given as a string is a
// variable of the data.
using SpriteArgument = std::variant<std::int32_t, std::string_view>;
std::string screenSprite(std::int32_t& address, SpriteArgument x, SpriteArgument y,
                         std::int32_t turn, SpriteArgument entry, std::int32_t scaleX,
                         std::int32_t row);

// A render script (from 0x0122) of `body`'s instructions and a return.
std::string renderOf(const auto& body) {
  std::int32_t address = 0x0122;
  std::string out = body(address);
  out += instruction(address, "  op: return");
  // renderingScript gives the first line's dash.
  return "  " + out.substr(2);
}

} // namespace dwe::game::battle::effect_tests
