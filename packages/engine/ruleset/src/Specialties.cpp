#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <Specialties.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <utility>

namespace dwe::ruleset {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view AddedKey = "added";
constexpr std::string_view SpecialtyChartKey = "chart";
constexpr std::string_view SpecialtyText = "a specialty";
constexpr std::string_view WrongLength = "{} has {} factors where {} are needed";
constexpr std::string_view NotSquare = "chart is not {} by {}";
constexpr std::string_view RepeatedSpecialty = "specialty '{}' is listed twice";
constexpr std::string_view SparkOutOfRange = "spark must be a base specialty, 0 to {}";

std::vector<std::int32_t> factors(YamlReader& reader, const YamlNode& node, std::string_view what) {
  std::vector<std::int32_t> values;
  for (const YamlNode& item : reader.sequence(node, what)) {
    const auto value = reader.integer<std::int32_t>(item);
    if (reader.ok() && value < 0) {
      reader.fail(item, core::formatMessage("{} cannot be negative", what));
    }
    values.push_back(value);
  }
  return values;
}

AddedSpecialty readAdded(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, SpecialtyText, {"id", "name", "techniques", "attack", "defense"},
                         {"icon", "spark"})) {
    return {};
  }
  AddedSpecialty added{.id = reader.text(reader.field(node, "id")),
                       .nameKey = reader.text(reader.field(node, "name")),
                       .icon = {},
                       .spark = reader.optionalInteger<std::int32_t>(node, "spark"),
                       .techniques = {},
                       .attack = factors(reader, reader.field(node, "attack"), "attack"),
                       .defense = factors(reader, reader.field(node, "defense"), "defense")};
  if (const YamlNode* icon = node.find("icon")) {
    added.icon = reader.text(*icon);
  }
  for (const YamlNode& item : reader.sequence(reader.field(node, "techniques"), "techniques")) {
    added.techniques.push_back(reader.text(item));
  }
  return added;
}

void checkSizes(YamlReader& reader, const YamlNode& root, const SpecialtyRules& rules,
                std::size_t base) {
  const std::size_t all = base + rules.added.size();
  const std::span<const YamlNode> items = root.find(AddedKey) != nullptr
                                              ? reader.sequence(*root.find(AddedKey), AddedKey)
                                              : std::span<const YamlNode>{};
  for (std::size_t index = 0; index < rules.added.size() && reader.ok(); ++index) {
    const AddedSpecialty& added = rules.added[index];
    if (added.attack.size() != all) {
      reader.fail(items[index],
                  core::formatMessage(WrongLength, "attack", added.attack.size(), all));
    } else if (added.defense.size() != base) {
      reader.fail(items[index],
                  core::formatMessage(WrongLength, "defense", added.defense.size(), base));
    } else if (added.spark && (*added.spark < 0 || std::cmp_greater_equal(*added.spark, base))) {
      reader.fail(items[index], core::formatMessage(SparkOutOfRange, base - 1));
    }
  }
  if (reader.ok() && rules.chart &&
      (rules.chart->size() != all ||
       std::ranges::any_of(*rules.chart, [all](const auto& row) { return row.size() != all; }))) {
    reader.fail(*root.find(SpecialtyChartKey), core::formatMessage(NotSquare, all, all));
  }
}

} // namespace

core::Result<SpecialtyRules> readSpecialtyRules(const Section& section,
                                                std::optional<std::size_t> baseCount) {
  YamlReader reader;
  const YamlNode& root = section.node;
  SpecialtyRules rules;
  if (!reader.expectKeys(root, SpecialtiesSection, {}, {AddedKey, SpecialtyChartKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  if (const YamlNode* added = root.find(AddedKey)) {
    for (const YamlNode& item : reader.sequence(*added, AddedKey)) {
      AddedSpecialty specialty = readAdded(reader, item);
      if (reader.ok() && std::ranges::contains(rules.added, specialty.id, &AddedSpecialty::id)) {
        reader.fail(item, core::formatMessage(RepeatedSpecialty, specialty.id));
      }
      rules.added.push_back(std::move(specialty));
    }
  }
  if (const YamlNode* chart = root.find(SpecialtyChartKey)) {
    std::vector<std::vector<std::int32_t>> rows;
    for (const YamlNode& row : reader.sequence(*chart, SpecialtyChartKey)) {
      rows.push_back(factors(reader, row, "a row of chart"));
    }
    rules.chart = std::move(rows);
  }
  if (reader.ok() && baseCount) {
    checkSizes(reader, root, rules, *baseCount);
  }
  return reader.finish(std::move(rules), section.file);
}

core::Result<SpecialtyRules> readSpecialtyRules(const Ruleset& ruleset,
                                                std::optional<std::size_t> baseCount) {
  const Section* section = ruleset.section(SpecialtiesSection);
  if (section == nullptr) {
    return SpecialtyRules{};
  }
  return readSpecialtyRules(*section, baseCount);
}

core::Result<std::vector<std::vector<std::int32_t>>>
specialtyChart(const std::vector<std::vector<std::int32_t>>& base, const SpecialtyRules& rules) {
  const std::size_t count = base.size();
  const std::size_t all = count + rules.added.size();
  if (rules.chart) {
    if (rules.chart->size() != all ||
        std::ranges::any_of(*rules.chart, [all](const auto& row) { return row.size() != all; })) {
      return core::fail(core::formatMessage(NotSquare, all, all));
    }
    return *rules.chart;
  }
  std::vector<std::vector<std::int32_t>> chart = base;
  for (const AddedSpecialty& added : rules.added) {
    if (added.attack.size() != all || added.defense.size() != count) {
      return core::fail(core::formatMessage(WrongLength, added.id, added.attack.size(), all));
    }
  }
  for (std::size_t row = 0; row < count; ++row) {
    chart[row].resize(all);
    for (std::size_t index = 0; index < rules.added.size(); ++index) {
      chart[row][count + index] = rules.added[index].defense[row];
    }
  }
  for (const AddedSpecialty& added : rules.added) {
    chart.push_back(added.attack);
  }
  return chart;
}

} // namespace dwe::ruleset
