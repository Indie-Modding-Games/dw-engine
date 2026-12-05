#include "EffectScreenSupport.hpp"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "EffectTestSupport.hpp"

namespace dwe::game::battle::effect_tests {

// A made-up technique whose one sub-effect runs `render` (instructions from 0x0122 on) as its
// render script every frame, over `data` (data items after the instance table).
EffectScript renderingScript(std::string_view render, std::string_view data) {
  constexpr std::string_view ScreenEffectYaml = R"(move: "made_up_screen"
header:
  sub_effect_count: 1
)";
  const std::string scriptYaml = oneInstanceStartYaml() + R"(- at: "0x0108"
  op: return
- label: "l_0120"
  at: "0x0120"
  op: return
- label: "l_0122"
)" + std::string{render} + R"(
init_script:
- label: "init"
  at: "0x01f0"
  op: stop
data:
- at: "0x0010"
  kind: instances
  count: 1
  stride: 28
  free: true
)" + std::string{data};
  return readScript(ScreenEffectYaml, scriptYaml);
}

std::vector<EffectScreenQuad> screenQuads(EffectRunner& runner) {
  std::vector<EffectScreenQuad> quads;
  for (const auto& draw : runner.draws()) {
    if (const auto* quad = std::get_if<EffectScreenQuad>(&draw.shape)) {
      quads.push_back(*quad);
    }
  }
  return quads;
}

std::vector<EffectScreenQuad> firstFrame(EffectRunner& runner, const EffectScript& script) {
  const std::size_t slot = runner.load(script);
  REQUIRE(runner.start(slot, 0, 1).has_value());
  runner.tick();
  runner.render();
  return screenQuads(runner);
}

std::vector<EffectScreenQuad> firstFrameUnder(const EffectView& view, const EffectScript& script) {
  SilentEffectSounds sounds;
  EffectRunner runner{sounds};
  runner.setView(view);
  return firstFrame(runner, script);
}

EffectView cameraAt(std::int32_t distance) {
  EffectView view;
  view.camera.t = {.x = 0, .y = 0, .z = distance};
  view.projection = 512;
  return view;
}

std::vector<EffectScreenLine> screenLines(const EffectRunner& runner) {
  std::vector<EffectScreenLine> lines;
  for (const auto& draw : runner.draws()) {
    if (const auto* line = std::get_if<EffectScreenLine>(&draw.shape)) {
      lines.push_back(*line);
    }
  }
  return lines;
}

std::string instruction(std::int32_t& address, std::string_view body) {
  std::string out = std::format("- at: \"0x{:04x}\"\n{}\n", address, body);
  address += 2;
  return out;
}

std::string pushes(std::int32_t& at, std::initializer_list<std::string_view> values) {
  std::string out;
  for (const std::string_view value : values) {
    out += instruction(at, value.starts_with("base")
                               ? std::format("  op: push_address\n  address: \"{}\"", value)
                               : std::format("  op: push_immediate\n  value: {}", value));
  }
  return out;
}

std::string subOf(std::int32_t& at, std::string_view name, std::size_t count) {
  std::string out = std::format("  op: sub\n  sub: {}\n  args:", name);
  for (std::size_t i = 0; i < count; ++i) {
    out += std::format("\n    a{}: 0", i);
  }
  return instruction(at, out);
}

std::string zeroInstance(std::int32_t& at) {
  std::string out;
  for (const std::string_view offset : {"instance+0x0004", "instance+0x0010"}) {
    out += instruction(at, std::format("  op: push_address\n  address: \"{}\"", offset));
    out += pushes(at, {"base+0x00f0"});
    out += subOf(at, "copy_vector", 2);
  }
  return out;
}

std::string screenSprite(std::int32_t& address, SpriteArgument x, SpriteArgument y,
                         std::int32_t turn, SpriteArgument entry, std::int32_t scaleX,
                         std::int32_t row) {
  std::string out;
  for (const SpriteArgument& value :
       std::array<SpriteArgument, 13>{x, y, 96, 0, 16, 32, 8, 31, turn, entry, scaleX, 4096, row}) {
    if (const auto* variable = std::get_if<std::string_view>(&value)) {
      out += instruction(
          address, std::format("  op: push_variable\n  variable: \"{}\"\n  width: 4", *variable));
    } else {
      out += instruction(
          address, std::format("  op: push_immediate\n  value: {}", std::get<std::int32_t>(value)));
    }
  }
  return out + instruction(address, "  op: sub\n  sub: render_screen_sprite\n  args:\n"
                                    "    x: 0\n    y: 0\n    u_offset: 0\n    v_offset: 0\n"
                                    "    width: 0\n    height: 0\n    pivot_x: 0\n    pivot_y: 0\n"
                                    "    rotate: 0\n    depth: 0\n    scale_x: 0\n    scale_y: 0\n"
                                    "    clut_row: 0");
}

} // namespace dwe::game::battle::effect_tests
