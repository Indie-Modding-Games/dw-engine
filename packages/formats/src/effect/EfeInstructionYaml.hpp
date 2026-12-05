#pragma once

#include <CoreYaml.hpp>
#include <EfeAnalysis.hpp>
#include <EffectEfeFile.hpp>
#include <EffectEfeScript.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::formats::effect {

// An offset as the YAML writes it: hex with four digits, and a sign when negative.
std::string efeOffsetText(std::int64_t offset);

// Writes each instruction of the scripts as YAML, with its labels and the values it pops.
class EfeInstructionYaml {
public:
  EfeInstructionYaml(const EfeHeader& header, const EfeScripts& scripts,
                     const EfeAnalysis& analysis)
      : header_(&header), scripts_(&scripts), analysis_(&analysis) {}

  [[nodiscard]] core::YamlNode instruction(std::size_t index) const;

private:
  [[nodiscard]] bool isLabel(std::uint32_t offset) const;
  [[nodiscard]] std::string labelName(std::int32_t offset) const;
  [[nodiscard]] core::YamlNode pushed(std::optional<std::size_t> push, EfeArgKind kind) const;
  void setOperands(core::YamlNode& node, std::size_t index) const;
  void setSubOp(core::YamlNode& node, std::size_t index) const;

  const EfeHeader* header_;
  const EfeScripts* scripts_;
  const EfeAnalysis* analysis_;
};

} // namespace dwe::formats::effect
