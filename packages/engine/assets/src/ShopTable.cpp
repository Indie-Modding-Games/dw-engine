#include <AssetsReadById.hpp>
#include <CoreYaml.hpp>
#include <ShopTable.hpp>
#include <YamlReader.hpp>

#include <format>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view ShopsId = "data/shops";
constexpr std::string_view ShopContext = "shop table";

std::vector<std::string> readNames(YamlReader& reader, const YamlNode& root, std::string_view key) {
  std::vector<std::string> names;
  for (const YamlNode& item : reader.sequence(reader.field(root, key), key)) {
    names.push_back(reader.text(item));
  }
  return names;
}

} // namespace

core::Result<ShopTable> parseShopTable(std::string_view yaml) {
  auto document =
      readYamlDocument(yaml, ShopContext, "the shop table", {"shop_maps", "shopkeeper_digimon"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  ShopTable table{.shopMaps = readNames(reader, root, "shop_maps"),
                  .shopkeepers = readNames(reader, root, "shopkeeper_digimon")};
  return reader.finish(std::move(table), ShopContext);
}

core::Result<ShopTable> loadShopTable(const VirtualFileSystem& vfs) {
  auto text = readDocumentText(vfs, ShopsId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseShopTable(*text);
}

} // namespace dwe::assets
