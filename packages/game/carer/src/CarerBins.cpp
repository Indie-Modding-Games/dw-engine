#include <AssetId.hpp>
#include <AssetsReadById.hpp>
#include <CarerBins.hpp>
#include <CoreMath.hpp>
#include <CoreYaml.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <set>
#include <utility>

namespace dwe::game::carer {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view TrashBinsId = "field/trash_bins";
constexpr std::string_view Context = "trash bins";

TrashBin readBin(YamlReader& reader, const YamlNode& node, const std::string& model) {
  TrashBin bin;
  if (!reader.expectKeys(node, "a trash bin", {"id", "maps", "position"},
                         {"facing", "city", "model"})) {
    return bin;
  }
  bin.id = reader.text(reader.field(node, "id"));
  for (const YamlNode& map : reader.sequence(reader.field(node, "maps"), "maps")) {
    bin.maps.push_back(reader.text(map));
  }
  if (bin.maps.empty()) {
    reader.fail(node, "a trash bin stands on one map at least");
  }
  const auto position = reader.sequence(reader.field(node, "position"), "position", 2);
  if (position.size() == 2) {
    bin.x = reader.integer<std::int32_t>(position[0]);
    bin.z = reader.integer<std::int32_t>(position[1]);
  }
  if (const YamlNode* facing = node.find("facing")) {
    bin.facing = reader.integer<std::int32_t>(*facing);
    if (bin.facing < 0 || bin.facing >= core::OriginalAnglePerTurn) {
      reader.fail(*facing, "facing is an original rotation, 0 to 4095");
    }
  }
  if (const YamlNode* city = node.find("city")) {
    bin.city = reader.boolean(*city);
  }
  const YamlNode* own = node.find("model");
  bin.model = own != nullptr ? reader.text(*own) : model;
  return bin;
}

} // namespace

bool TrashBin::on(std::string_view map) const {
  return std::ranges::find(maps, map) != maps.end();
}

core::Result<std::vector<TrashBin>> parseTrashBins(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, Context, Context, {"model", "bins"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  std::vector<TrashBin> bins;
  const std::string model = reader.text(reader.field(root, "model"));
  std::set<std::string, std::less<>> ids;
  for (const YamlNode& node : reader.sequence(reader.field(root, "bins"), "bins")) {
    bins.push_back(readBin(reader, node, model));
    if (!ids.insert(bins.back().id).second) {
      reader.fail(node, std::format("the bin id '{}' is used twice", bins.back().id));
    }
  }
  return reader.finish(std::move(bins), Context);
}

core::Result<std::vector<TrashBin>> loadTrashBins(const assets::VirtualFileSystem& vfs) {
  auto text = assets::readDocumentText(vfs, TrashBinsId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseTrashBins(*text);
}

std::vector<std::string> cityBins(const std::vector<TrashBin>& bins) {
  std::vector<std::string> ids;
  for (const TrashBin& bin : bins) {
    if (bin.city) {
      ids.push_back(bin.id);
    }
  }
  return ids;
}

} // namespace dwe::game::carer
