#include "validation/RulesetChecks.hpp"

#include <FileSystem.hpp>
#include <Ruleset.hpp>
#include <RulesetPatches.hpp>
#include <RulesetValues.hpp>
#include <SpeciesExtra.hpp>

#include <format>
#include <string>
#include <string_view>

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view GameRuleset = "original";

core::Result<void> readTables(const assets::VirtualFileSystem& stack,
                              const ruleset::Ruleset& rules) {
  const auto done = [](const auto&) {};
  return ruleset::loadPatchedSpeciesTables(stack, rules)
      .transform(done)
      .and_then([&] { return ruleset::loadPatchedEvolutionTable(stack, rules).transform(done); })
      .and_then([&] { return ruleset::loadRulesetMoveTable(stack, rules).transform(done); })
      .and_then([&] { return ruleset::loadRulesetItemTable(stack, rules).transform(done); })
      .and_then([&] { return ruleset::loadRulesetItemEffectTable(stack, rules).transform(done); });
}

core::Result<void> readRuleset(const assets::VirtualFileSystem& stack, std::string_view id) {
  return ruleset::loadRuleset(stack, id).and_then(
      [&](const ruleset::Ruleset& rules) { return readTables(stack, rules); });
}

} // namespace

void checkRulesets(const assets::VirtualFileSystem& stack, ValidationLog& log) {
  if (!readRuleset(stack, GameRuleset)) {
    return;
  }
  for (const std::string& id : ruleset::listRulesets(stack)) {
    auto read = readRuleset(stack, id);
    if (read) {
      continue;
    }
    const auto manifest = ruleset::manifestId(id);
    const assets::AssetSource* source = manifest ? stack.resolve(*manifest) : nullptr;
    log.add(source != nullptr ? assets::pathText(source->file) : std::string{}, 0, 0,
            std::format("the game cannot play ruleset {}: {}", id, read.error().message));
  }
}

} // namespace dwe::dwx::validation
