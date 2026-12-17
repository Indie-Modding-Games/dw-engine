#include "autotest/StepParser.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "autotest/StepNames.hpp"
#include "autotest/StepReaders.hpp"

namespace dwe::app {
namespace {

using ParserStepKind = AutotestStep::Kind;
using assets::YamlReader;
using core::YamlNode;

// The key of a block of steps repeated in place (repeat: {times, steps}).
constexpr std::string_view RepeatKey = "repeat";
// The key of a block of steps run only if its conditions hold (when: {conditions, steps}).
constexpr std::string_view WhenKey = "when";

// One step: a mapping with a single key, the kind of step, whose value says the rest.
AutotestStep readStep(YamlReader& reader, const YamlNode& node) {
  AutotestStep step;
  if (!node.isMapping() || node.entries().size() != 1) {
    reader.fail(node, "a step is a mapping with one key, its kind");
    return step;
  }
  const core::YamlEntry& entry = node.entries().front();
  const std::optional<ParserStepKind> kind = autotestStepKind(entry.key);
  if (!kind || *kind == ParserStepKind::When) {
    reader.fail(node, std::format("unknown step '{}'", entry.key));
    return step;
  }
  step.kind = *kind;
  readStepValue(reader, entry.value, step);
  return step;
}

void readWhen(YamlReader& reader, const YamlNode& when, std::vector<AutotestStep>& steps) {
  AutotestStep guard;
  guard.kind = ParserStepKind::When;
  if (!reader.expectKeys(when, WhenKey, {"steps"},
                         {"map", "partner_within", "player_near", "radius", "menu_open", "shown",
                          "hidden", "partner_has", "setting"})) {
    return;
  }
  readStepCondition(reader, when, guard);
  std::vector<AutotestStep> block;
  readAutotestSteps(reader, reader.field(when, "steps"), block);
  guard.block = block.size();
  steps.push_back(std::move(guard));
  steps.insert(steps.end(), block.begin(), block.end());
}

void readRepeat(YamlReader& reader, const YamlNode& repeat, std::vector<AutotestStep>& steps) {
  if (!reader.expectKeys(repeat, RepeatKey, {"times", "steps"}, {})) {
    return;
  }
  const auto times = reader.integer<std::int32_t>(reader.field(repeat, "times"));
  if (times <= 0) {
    reader.fail(repeat, "repeat takes a positive times");
  }
  std::vector<AutotestStep> block;
  readAutotestSteps(reader, reader.field(repeat, "steps"), block);
  for (std::int32_t round = 0; round < times; ++round) {
    steps.insert(steps.end(), block.begin(), block.end());
  }
}

} // namespace

void readAutotestSteps(YamlReader& reader, const YamlNode& node, std::vector<AutotestStep>& steps) {
  for (const YamlNode& step : reader.sequence(node, "steps")) {
    if (const YamlNode* when = step.isMapping() ? step.find(WhenKey) : nullptr) {
      readWhen(reader, *when, steps);
    } else if (const YamlNode* repeat = step.isMapping() ? step.find(RepeatKey) : nullptr) {
      readRepeat(reader, *repeat, steps);
    } else {
      steps.push_back(readStep(reader, step));
    }
  }
}

std::optional<AutotestDevice> autotestDeviceNamed(std::string_view name) {
  if (name == "keyboard") {
    return AutotestDevice::Keyboard;
  }
  if (name == "gamepad") {
    return AutotestDevice::Gamepad;
  }
  if (name == "mouse") {
    return AutotestDevice::Mouse;
  }
  return std::nullopt;
}

} // namespace dwe::app
