#include <AssetsReadById.hpp>
#include <CoreYaml.hpp>
#include <MedalTable.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <span>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view MedalsId = "data/medals";
constexpr std::string_view MedalContext = "medal table";
constexpr std::string_view MedalsKey = "medals";
constexpr std::string_view MedalIdKey = "id";
constexpr std::string_view MedalIndexKey = "index";
constexpr std::string_view MedalNameKey = "name";
constexpr std::string_view DescriptionKey = "description";
constexpr std::string_view PictureKey = "picture";
constexpr std::string_view AwardKey = "award";
constexpr std::string_view HiddenKey = "hidden";
constexpr std::string_view HintKey = "hint";
constexpr std::string_view OptionKey = "option";
constexpr std::string_view TiersKey = "tiers";
constexpr std::string_view TierAtKey = "at";
constexpr std::string_view TintKey = "tint";

std::vector<MedalTier> readTiers(YamlReader& reader, const YamlNode& node) {
  std::vector<MedalTier> tiers;
  const std::span<const YamlNode> items = reader.sequence(node, TiersKey);
  if (items.empty() || items.size() > MaxMedalTiers) {
    reader.fail(node, std::format("a medal has 1 to {} tiers", MaxMedalTiers));
    return tiers;
  }
  for (const YamlNode& item : items) {
    if (!reader.expectKeys(item, "a medal tier", {MedalIdKey, TierAtKey}, {TintKey})) {
      return tiers;
    }
    MedalTier tier{.id = reader.text(reader.field(item, MedalIdKey)),
                   .at = reader.integer<std::int64_t>(reader.field(item, TierAtKey)),
                   .tint = {}};
    if (const YamlNode* tint = item.find(TintKey)) {
      tier.tint = reader.text(*tint);
    }
    if (tier.at <= 0 || (!tiers.empty() && tier.at <= tiers.back().at)) {
      reader.fail(item, std::format("medal tier {} must count past 0 and past the tier before it",
                                    tier.id));
      return tiers;
    }
    tiers.push_back(std::move(tier));
  }
  return tiers;
}

MedalEntry readMedal(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a medal", {MedalIdKey, MedalIndexKey, MedalNameKey, DescriptionKey},
                         {PictureKey, AwardKey, HiddenKey, HintKey, OptionKey, TiersKey})) {
    return {};
  }
  MedalEntry medal{.id = reader.text(reader.field(node, MedalIdKey)),
                   .index = reader.integer<std::int32_t>(reader.field(node, MedalIndexKey)),
                   .name = reader.text(reader.field(node, MedalNameKey)),
                   .description = {},
                   .picture = {},
                   .award = std::nullopt,
                   .added = false,
                   .hidden = false,
                   .hint = {},
                   .option = {},
                   .tiers = {}};
  const YamlNode& lines = reader.field(node, DescriptionKey);
  const std::span<const YamlNode> sequence = reader.sequence(lines, DescriptionKey);
  if (sequence.size() > medal.description.size()) {
    reader.fail(lines, std::format("medal {} has more than {} description lines", medal.index,
                                   medal.description.size()));
    return medal;
  }
  for (std::size_t i = 0; i < sequence.size(); ++i) {
    medal.description[i] = reader.text(sequence[i]);
  }
  if (const YamlNode* picture = node.find(PictureKey)) {
    medal.picture = reader.text(*picture);
  }
  if (const YamlNode* award = node.find(AwardKey)) {
    medal.award = *award;
  }
  if (const YamlNode* hidden = node.find(HiddenKey)) {
    medal.hidden = reader.boolean(*hidden);
  }
  if (const YamlNode* hint = node.find(HintKey)) {
    medal.hint = reader.text(*hint);
  }
  if (const YamlNode* option = node.find(OptionKey)) {
    medal.option = reader.text(*option);
  }
  if (const YamlNode* tiers = node.find(TiersKey)) {
    medal.tiers = readTiers(reader, *tiers);
  }
  return medal;
}

} // namespace

const MedalEntry* MedalTable::find(std::int32_t index) const {
  const auto found = std::ranges::find(medals, index, &MedalEntry::index);
  return found == medals.end() ? nullptr : &*found;
}

core::Result<MedalTable> parseMedalTable(std::string_view yaml,
                                         const std::set<std::string, std::less<>>& added) {
  auto document = readYamlDocument(yaml, MedalContext, "the medal table", {MedalsKey});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  MedalTable table;
  const std::span<const YamlNode> medals =
      reader.sequence(reader.field(root, MedalsKey), MedalsKey);
  for (const YamlNode& medal : medals) {
    table.medals.push_back(readMedal(reader, medal));
    table.medals.back().added = added.contains(table.medals.back().id);
  }
  for (std::size_t i = 0; reader.ok() && i < table.medals.size(); ++i) {
    for (std::size_t j = 0; j < i; ++j) {
      if (table.medals[i].index == table.medals[j].index) {
        reader.fail(medals[i], std::format("medal {} is listed twice", table.medals[i].index));
        break;
      }
    }
  }
  return reader.finish(std::move(table), MedalContext);
}

core::Result<std::optional<MedalTable>> loadMedalTable(const VirtualFileSystem& vfs) {
  auto id = AssetId::parse(MedalsId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return std::optional<MedalTable>{};
  }
  auto text = readComposedTableText(vfs, *id, MedalComposition);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto table = parseMedalTable(text->text, text->engineNumbered);
  if (!table) {
    return std::unexpected{table.error()};
  }
  return std::optional<MedalTable>{std::move(*table)};
}

} // namespace dwe::assets
