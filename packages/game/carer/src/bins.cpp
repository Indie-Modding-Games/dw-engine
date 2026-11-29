#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/math.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/carer/bins.hpp>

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
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("{}: {}", Context, tree.error().message)}};
  }
  YamlReader reader;
  std::vector<TrashBin> bins;
  if (reader.expectKeys(*tree, Context, {"model", "bins"})) {
    const std::string model = reader.text(reader.field(*tree, "model"));
    std::set<std::string, std::less<>> ids;
    for (const YamlNode& node : reader.sequence(reader.field(*tree, "bins"), "bins")) {
      bins.push_back(readBin(reader, node, model));
      if (!ids.insert(bins.back().id).second) {
        reader.fail(node, std::format("the bin id '{}' is used twice", bins.back().id));
      }
    }
  }
  return reader.finish(std::move(bins), Context);
}

core::Result<std::vector<TrashBin>> loadTrashBins(const assets::VirtualFileSystem& vfs) {
  auto id = assets::AssetId::parse(TrashBinsId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto bytes = vfs.read(*id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseTrashBins(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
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
