#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EffectScript.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace dwe::assets::effect {

// The offsets of the script's labels, by name.
using Labels = std::map<std::string, std::uint32_t, std::less<>>;

// Reads the instructions of start_script and init_script, with the operands each op's YAML gives
// (dwx: efeScriptToYaml); jump and table targets may name a label.
class InstructionReader {
public:
  explicit InstructionReader(const Labels& labels) : labels_(&labels) {}

  [[nodiscard]] core::Result<EffectInstruction> instruction(const core::YamlNode& node) const;

private:
  [[nodiscard]] core::Result<void> fill(const core::YamlNode& node, EffectInstruction& in) const;
  [[nodiscard]] core::Result<void> variableOperands(const core::YamlNode& node,
                                                    EffectInstruction& in) const;
  [[nodiscard]] core::Result<void> branchOperands(const core::YamlNode& node,
                                                  EffectInstruction& in) const;
  [[nodiscard]] core::Result<void> loadIndexedOperands(const core::YamlNode& node,
                                                       EffectInstruction& in) const;
  [[nodiscard]] core::Result<void> jumpOperands(const core::YamlNode& node,
                                                EffectInstruction& in) const;
  [[nodiscard]] core::Result<void> spawnOperands(const core::YamlNode& node,
                                                 EffectInstruction& in) const;
  [[nodiscard]] core::Result<std::int32_t> target(const core::YamlNode& node,
                                                  std::string_view key) const;

  const Labels* labels_;
};

} // namespace dwe::assets::effect
