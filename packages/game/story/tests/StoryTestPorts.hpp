#pragma once

#include <CoreError.hpp>
#include <StoryDialogue.hpp>
#include <StoryPorts.hpp>

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

// The story ports the dialogue, battle and order tests share.
namespace dwe::game::story::tests {

// The original's base set: 800 triggers, 256 variables.
inline constexpr std::int64_t OriginalTriggerCount = 800;
inline constexpr std::int64_t OriginalVariableCount = 256;

// A state of any size that keeps every trigger and variable; the orders check the ranges before
// they reach it.
class SizedStoryState final : public StoryStatePort {
public:
  explicit SizedStoryState(std::int64_t triggers = OriginalTriggerCount,
                           std::int64_t variables = OriginalVariableCount)
      : triggers_(static_cast<std::size_t>(triggers)),
        variables_(static_cast<std::size_t>(variables)) {}

  [[nodiscard]] std::int64_t triggerCount() const override { return std::ssize(triggers_); }
  [[nodiscard]] std::int64_t variableCount() const override { return std::ssize(variables_); }
  [[nodiscard]] core::Result<bool> trigger(std::int64_t trigger) const override {
    return triggers_.at(static_cast<std::size_t>(trigger));
  }
  core::Result<void> setTrigger(std::int64_t trigger, bool set) override {
    triggers_.at(static_cast<std::size_t>(trigger)) = set;
    return {};
  }
  [[nodiscard]] core::Result<std::int64_t> variable(std::int64_t variable) const override {
    return variables_.at(static_cast<std::size_t>(variable));
  }
  core::Result<void> setVariable(std::int64_t variable, std::int64_t value) override {
    variables_.at(static_cast<std::size_t>(variable)) = value;
    return {};
  }

private:
  std::vector<bool> triggers_;
  std::vector<std::int64_t> variables_;
};

// A scene with no speaker on the map, where freezing one does nothing.
class EmptyDialogueScene final : public DialogueScenePort {
public:
  void freeze(std::int64_t /*speaker*/) override {}
  [[nodiscard]] bool onMap(std::int64_t /*speaker*/) const override { return false; }
};

} // namespace dwe::game::story::tests
