#include "autotest/StepReaders.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "autotest/StepNames.hpp"
#include "autotest/StepParser.hpp"
#include "device_names.hpp"

namespace dwe::app {
namespace {

using ReaderStepKind = AutotestStep::Kind;
using assets::YamlReader;
using core::YamlNode;

// The key of a step's mapping that is its timeout, beside the setting it names.
constexpr std::string_view TimeoutKey = "timeout";

glm::vec2 readPoint(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const auto items = reader.sequence(node, what, 2);
  if (items.size() != 2) {
    return glm::vec2{0.0F};
  }
  return {reader.number(items[0]), reader.number(items[1])};
}

// A step's {name: value} mapping, with an optional timeout key: the setting it names and its value.
std::optional<std::pair<std::string, std::string>>
readSetting(YamlReader& reader, const YamlNode& node, AutotestStep& step, std::string_view what) {
  std::optional<std::pair<std::string, std::string>> setting;
  if (node.isMapping()) {
    for (const core::YamlEntry& entry : node.entries()) {
      if (entry.key == TimeoutKey) {
        step.timeout = reader.number(entry.value);
      } else if (!setting) {
        setting.emplace(entry.key, reader.text(entry.value));
      } else {
        setting.reset();
        break;
      }
    }
  }
  if (!setting) {
    reader.fail(node, std::format("{} is {{name: value}}, with an optional timeout", what));
  }
  return setting;
}

// expect_range: {name: [low, high]}, with an optional timeout.
void readRange(YamlReader& reader, const YamlNode& node, AutotestStep& step) {
  step.timeout = 2.0;
  bool read = false;
  if (node.isMapping()) {
    for (const core::YamlEntry& entry : node.entries()) {
      if (entry.key == TimeoutKey) {
        step.timeout = reader.number(entry.value);
        continue;
      }
      const auto bounds = reader.sequence(entry.value, "expect_range", 2);
      if (read || bounds.size() != 2) {
        read = false;
        break;
      }
      step.name = entry.key;
      step.range = {.low = reader.number(bounds[0]), .high = reader.number(bounds[1])};
      read = true;
    }
  }
  if (!read || step.range.low > step.range.high) {
    reader.fail(node, "expect_range is {name: [low, high]}, with an optional timeout");
  }
}

} // namespace

void readStepCondition(YamlReader& reader, const YamlNode& node, AutotestStep& step) {
  AutotestCondition& until = step.until;
  const auto text = [&](std::string_view key, std::optional<std::string>& into) {
    if (const YamlNode* found = node.find(key)) {
      into = reader.text(*found);
    }
  };
  text("map", until.map);
  if (const YamlNode* within = node.find("partner_within")) {
    until.partnerWithin = reader.number(*within);
  }
  if (const YamlNode* near = node.find("player_near")) {
    until.playerNear = readPoint(reader, *near, "player_near");
  }
  if (const YamlNode* radius = node.find("radius")) {
    until.playerRadius = reader.number(*radius);
  }
  if (const YamlNode* open = node.find("menu_open")) {
    until.menuOpen = reader.boolean(*open);
  }
  text("map_name", until.mapNameShown);
  text("shown", until.shown);
  text("hidden", until.hidden);
  text("partner_has", until.partnerHas);
  if (const YamlNode* setting = node.find("setting")) {
    until.setting = readSetting(reader, *setting, step, "setting");
  }
  text("partner_model", until.partnerModel);
  if (const YamlNode* seconds = node.find("seconds")) {
    step.wait.seconds = reader.number(*seconds);
  }
}

namespace {

void readCommon(YamlReader& reader, const YamlNode& node, AutotestStep& step) {
  if (const YamlNode* timeout = node.find("timeout")) {
    step.timeout = reader.number(*timeout);
  }
  if (const YamlNode* device = node.find("device")) {
    const std::string name = reader.text(*device);
    step.device = autotestDeviceNamed(name);
    if (!step.device) {
      reader.fail(*device, "the device must be keyboard, gamepad or mouse");
    }
  }
}

void readFlag(YamlReader& reader, const YamlNode* node, bool& flag) {
  if (node != nullptr) {
    flag = reader.boolean(*node);
  }
}

void readWait(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, "wait", {},
                         {"seconds", "ticks", "map", "partner_within", "player_near", "radius",
                          "menu_open", "map_name", "shown", "hidden", "partner_has", "setting",
                          "partner_model", "confirm", "answer", "win_after", "timeout"})) {
    return;
  }
  if (const YamlNode* ticks = value.find("ticks")) {
    step.ticks = reader.integer<std::uint64_t>(*ticks);
  }
  readFlag(reader, value.find("confirm"), step.wait.confirm);
  readFlag(reader, value.find("answer"), step.wait.answer);
  if (const YamlNode* win = value.find("win_after")) {
    step.wait.winAfter = reader.number(*win);
  }
  readStepCondition(reader, value, step);
  readCommon(reader, value, step);
}

void readWalkTo(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  step.timeout = 90.0;
  if (!reader.expectKeys(value, "walk_to", {},
                         {"trigger", "point", "radius", "walk", "stop_on_warp", "stop_on_scene",
                          "stop_on_closed", "encounters", "device", "timeout"})) {
    return;
  }
  AutotestWalk& walk = step.walkTo;
  if (const YamlNode* trigger = value.find("trigger")) {
    walk.trigger = reader.integer<std::int32_t>(*trigger);
  }
  if (const YamlNode* point = value.find("point")) {
    step.point = readPoint(reader, *point, "point");
  }
  if (walk.trigger.has_value() == step.point.has_value()) {
    reader.fail(value, "walk_to takes a trigger or a point");
  }
  if (const YamlNode* radius = value.find("radius")) {
    walk.radius = reader.number(*radius);
  }
  readFlag(reader, value.find("walk"), walk.walk);
  readFlag(reader, value.find("stop_on_warp"), walk.stopOnWarp);
  readFlag(reader, value.find("stop_on_scene"), walk.stopOnScene);
  readFlag(reader, value.find("stop_on_closed"), walk.stopOnClosed);
  if (const YamlNode* encounters = value.find("encounters")) {
    walk.winEncounters = encounters->isScalar() && encounters->text() == "win";
    walk.encounters = walk.winEncounters || reader.boolean(*encounters);
  }
  readCommon(reader, value, step);
}

void readMenu(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  const std::string action = reader.text(value);
  if (action != "open" && action != "close") {
    reader.fail(value, "menu is open or close");
  }
  step.flag = action == "open";
}

void readScriptIf(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, "script_if", {"script"},
                         {"map", "partner_within", "player_near", "radius", "menu_open", "shown",
                          "hidden", "partner_has", "setting"})) {
    return;
  }
  readStepCondition(reader, value, step);
  if (const YamlNode* script = value.find("script")) {
    step.text = reader.text(*script);
  }
}

void readExpectSetting(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  step.timeout = 2.0;
  if (const auto setting = readSetting(reader, value, step, autotestStepName(step.kind))) {
    step.name = setting->first;
    step.text = setting->second;
  }
  if (step.kind == ReaderStepKind::ExpectChange && step.text != ChangedUp &&
      step.text != ChangedDown && step.text != ChangedAtAll) {
    reader.fail(value, "expect_change is {name: up | down | changed}");
  }
}

void readExpectFrame(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, "expect_frame", {"like"}, {"layout", "detail", "timeout"})) {
    return;
  }
  step.text = reader.text(reader.field(value, "like"));
  if (const YamlNode* layout = value.find("layout")) {
    step.frameLimits.layout = reader.number(*layout);
  }
  if (const YamlNode* detail = value.find("detail")) {
    step.frameLimits.detail = reader.number(*detail);
  }
  readCommon(reader, value, step);
}

void readResize(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  const auto items = reader.sequence(value, "resize", 2);
  if (items.size() == 2) {
    step.size = {.width = reader.integer<int>(items[0]), .height = reader.integer<int>(items[1])};
  }
  if (step.size.width <= 0 || step.size.height <= 0) {
    reader.fail(value, "resize takes [width, height]");
  }
}

void readHoldStep(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, "hold", {"ticks"}, {"keys"})) {
    return;
  }
  step.ticks = reader.integer<std::uint64_t>(reader.field(value, "ticks"));
  if (const YamlNode* keys = value.find("keys")) {
    for (const YamlNode& key : reader.sequence(*keys, "keys")) {
      step.keys.push_back(reader.text(key));
      if (!keyNamed(step.keys.back())) {
        reader.fail(key, "unknown key");
      }
    }
  }
}

// press, release and tap: {key} or {button}.
void readControl(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, autotestStepName(step.kind), {}, {"key", "button"})) {
    return;
  }
  if (const YamlNode* key = value.find("key")) {
    step.name = "key";
    step.text = reader.text(*key);
    if (!keyNamed(step.text)) {
      reader.fail(*key, "unknown key");
    }
  } else if (const YamlNode* button = value.find("button")) {
    step.name = "button";
    step.text = reader.text(*button);
    if (!gamepadButtonNamed(step.text)) {
      reader.fail(*button, "unknown gamepad button");
    }
  } else {
    reader.fail(value, "a key or a button");
  }
}

void readAxis(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  if (!reader.expectKeys(value, "axis", {"axis", "value"})) {
    return;
  }
  step.text = reader.text(reader.field(value, "axis"));
  step.value = reader.number(reader.field(value, "value"));
  if (!gamepadAxisNamed(step.text)) {
    reader.fail(value, "unknown gamepad axis");
  }
}

// click and hover: {element} or {window}; a click also takes a ground point.
void readPointer(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  const std::string_view kind = autotestStepName(step.kind);
  if (!value.isMapping()) {
    if (step.kind == ReaderStepKind::Hover) {
      reader.fail(value, "hover takes element or window");
    } else {
      step.point = readPoint(reader, value, "click");
    }
    return;
  }
  if (!reader.expectKeys(value, kind, {}, {"element", "window"})) {
    return;
  }
  if (const YamlNode* element = value.find("element")) {
    step.text = reader.text(*element);
  } else if (const YamlNode* window = value.find("window")) {
    step.point = readPoint(reader, *window, "window");
    step.windowPoint = true;
  } else {
    reader.fail(value, std::format("{} takes element or window", kind));
  }
}

// The steps whose value is the step's text, with the timeout they start with.
void readText(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  step.text = reader.text(value);
  switch (step.kind) {
  case ReaderStepKind::MenuSelect:
    step.timeout = 20.0;
    break;
  // A box or window that is still opening or moving fits and is clear once it is in place.
  case ReaderStepKind::ExpectTextFits:
  case ReaderStepKind::ExpectClear:
    step.timeout = 1.0;
    break;
  default:
    break;
  }
}

} // namespace

void readStepValue(YamlReader& reader, const YamlNode& value, AutotestStep& step) {
  switch (step.kind) {
  case ReaderStepKind::Wait:
    readWait(reader, value, step);
    break;
  case ReaderStepKind::WalkTo:
    readWalkTo(reader, value, step);
    break;
  case ReaderStepKind::Menu:
    readMenu(reader, value, step);
    break;
  case ReaderStepKind::ScriptIf:
    readScriptIf(reader, value, step);
    break;
  case ReaderStepKind::ExpectSetting:
  case ReaderStepKind::ExpectChange:
    readExpectSetting(reader, value, step);
    break;
  case ReaderStepKind::ExpectRange:
    readRange(reader, value, step);
    break;
  case ReaderStepKind::Remember:
    step.name = reader.text(value);
    break;
  case ReaderStepKind::ExpectFrame:
    readExpectFrame(reader, value, step);
    break;
  case ReaderStepKind::Resize:
    readResize(reader, value, step);
    break;
  case ReaderStepKind::Fullscreen:
    step.flag = reader.boolean(value);
    break;
  case ReaderStepKind::Hold:
    readHoldStep(reader, value, step);
    break;
  case ReaderStepKind::Press:
  case ReaderStepKind::Release:
  case ReaderStepKind::Tap:
    readControl(reader, value, step);
    break;
  case ReaderStepKind::Axis:
    readAxis(reader, value, step);
    break;
  case ReaderStepKind::Click:
  case ReaderStepKind::Hover:
    readPointer(reader, value, step);
    break;
  default:
    readText(reader, value, step);
    break;
  }
}

} // namespace dwe::app
