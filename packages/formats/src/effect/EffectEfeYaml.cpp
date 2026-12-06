#include <EffectEfeYaml.hpp>

#include <yaml/yaml_values.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "EfeDataYaml.hpp"
#include "EfeInstructionYaml.hpp"

namespace dwe::formats::effect {

namespace {

using core::YamlNode;
using yaml::number;
using yaml::quoted;

} // namespace

YamlNode efeHeaderToYaml(const EfeHeader& header) {
  YamlNode node = YamlNode::mapping();
  const std::array<std::pair<std::string_view, std::int32_t>, 10> offsets = {{
      {"start_script", header.startScript},
      {"init_script", header.initScript},
      {"uv_anims", header.uvAnims},
      {"uv_anims_end", header.uvAnimsEnd},
      {"sub_effects", header.subEffects},
      {"tmd_start", header.tmdStart},
      {"tmd_end", header.tmdEnd},
      {"tim_start", header.timStart},
      {"tim_end", header.timEnd},
      {"data_end", header.dataEnd},
  }};
  for (const auto& [name, offset] : offsets) {
    node.set(std::string{name}, quoted(efeOffsetText(offset)));
  }
  node.set("spawn_count", number(header.spawnCount));
  node.set("sub_effect_count", number(header.numSubEffects));
  node.set("effect_id", quoted(std::format("{:#06x}", header.effectId)));
  return node;
}

YamlNode efeScriptToYaml(std::span<const std::byte> payload, const EfeHeader& header,
                         const EfeScripts& scripts, const EfeAnalysis& analysis,
                         const EfeYamlIds& ids) {
  const EfeInstructionYaml instructions{header, scripts, analysis};
  YamlNode root = YamlNode::mapping();
  YamlNode start = YamlNode::sequence();
  YamlNode init = YamlNode::sequence();
  for (std::size_t i = 0; i < scripts.instructions.size(); ++i) {
    const EfeInstruction& in = scripts.instructions[i];
    (std::cmp_less(in.offset, header.initScript) ? start : init)
        .append(instructions.instruction(i));
  }
  root.set("start_script", std::move(start));
  root.set("init_script", std::move(init));
  if (!scripts.padding.empty()) {
    YamlNode padding = YamlNode::sequence();
    for (const std::uint32_t at : scripts.padding) {
      padding.append(quoted(efeOffsetText(at)));
    }
    root.set("padding", std::move(padding));
  }
  const EfeDataYaml data{payload, ids};
  YamlNode items = YamlNode::sequence();
  for (const EfeDataItem& item : analysis.data) {
    items.append(data.dataItem(item));
  }
  root.set("data", std::move(items));
  return root;
}

} // namespace dwe::formats::effect
