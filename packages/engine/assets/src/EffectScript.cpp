#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EffectScript.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "effect/EffectDataWriter.hpp"
#include "effect/EffectInstructionReader.hpp"
#include "effect/EffectYaml.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view StartLabel = "start";
constexpr std::string_view InitLabel = "init";
constexpr std::byte Fill{0xCD};

// The two instruction lists of script.yaml.
using ScriptLists = std::array<const YamlNode*, 2>;

class ScriptReader {
public:
  core::Result<EffectScript> read(const YamlNode& effect, const YamlNode& root) {
    readHeader(effect);
    const YamlNode* start = root.find("start_script");
    const YamlNode* init = root.find("init_script");
    if (start == nullptr || !start->isSequence() || init == nullptr || !init->isSequence()) {
      return core::fail("an effect script needs start_script and init_script lists");
    }
    const ScriptLists lists{start, init};
    if (auto labelled = collectLabels(lists); !labelled) {
      return std::unexpected{labelled.error()};
    }
    if (auto instructions = readInstructions(lists); !instructions) {
      return std::unexpected{instructions.error()};
    }
    if (auto written = writeData(root); !written) {
      return std::unexpected{written.error()};
    }
    return std::move(program_);
  }

private:
  void readHeader(const YamlNode& effect) {
    if (const YamlNode* move = effect.find("move"); move != nullptr && move->isScalar()) {
      program_.move = move->text();
    }
    if (const YamlNode* header = effect.find("header"); header != nullptr) {
      if (auto count = effect::integerOf(*header, "sub_effect_count")) {
        program_.subEffectCount = static_cast<std::uint16_t>(*count);
      }
    }
    if (const YamlNode* objects = effect.find("uv_anim_count"); objects != nullptr) {
      program_.modelObjects =
          static_cast<std::uint16_t>(effect::parseInteger(objects->text()).value_or(0));
    }
  }

  core::Result<void> collectLabels(const ScriptLists& lists) {
    for (const YamlNode* list : lists) {
      for (const YamlNode& node : list->items()) {
        if (auto labelled = collectLabel(node); !labelled) {
          return labelled;
        }
      }
    }
    const auto startAt = labels_.find(StartLabel);
    const auto initAt = labels_.find(InitLabel);
    if (startAt == labels_.end() || initAt == labels_.end()) {
      return core::fail("an effect script needs the labels start and init");
    }
    program_.startScript = startAt->second;
    program_.initScript = initAt->second;
    return {};
  }

  core::Result<void> collectLabel(const YamlNode& node) {
    const YamlNode* label = node.find("label");
    if (label == nullptr) {
      return {};
    }
    auto at = effect::integerOf(node, "at");
    if (!at) {
      return std::unexpected{at.error()};
    }
    labels_[label->text()] = static_cast<std::uint32_t>(*at);
    return {};
  }

  core::Result<void> readInstructions(const ScriptLists& lists) {
    const effect::InstructionReader reader{labels_};
    for (const YamlNode* list : lists) {
      for (const YamlNode& node : list->items()) {
        auto in = reader.instruction(node);
        if (!in) {
          return std::unexpected{in.error()};
        }
        program_.instructions.push_back(std::move(*in));
      }
    }
    std::ranges::sort(program_.instructions, {}, &EffectInstruction::offset);
    return {};
  }

  core::Result<void> writeData(const YamlNode& root) {
    program_.data.assign(program_.startScript, Fill);
    const YamlNode* data = root.find("data");
    if (data == nullptr || !data->isSequence()) {
      return {};
    }
    effect::DataWriter writer{program_};
    for (const YamlNode& item : data->items()) {
      if (auto written = writer.item(item); !written) {
        return written;
      }
    }
    return {};
  }

  effect::Labels labels_;
  EffectScript program_;
};

} // namespace

std::optional<std::size_t> EffectScript::instructionAt(std::uint32_t offset) const {
  const auto found = std::ranges::lower_bound(instructions, offset, {}, &EffectInstruction::offset);
  if (found == instructions.end() || found->offset != offset) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - instructions.begin());
}

core::Result<EffectScript> readEffectScript(const YamlNode& effect, const YamlNode& script) {
  return ScriptReader{}.read(effect, script);
}

} // namespace dwe::assets
