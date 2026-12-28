#include <AssetId.hpp>
#include <AssetsReadById.hpp>
#include <CoreYaml.hpp>
#include <FieldExtraToilets.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace dwe::game::field {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ExtraToiletsId = "field/extra_toilets";
constexpr std::string_view ToiletsContext = "extra toilets";
// A cell to ten.
constexpr std::int32_t ExtraToiletSmallestSide = 100;
constexpr std::int32_t ExtraToiletLargestSide = 1000;

// The booths of a document, the smallest first.
using Booths = std::vector<ToiletBooth>;

glm::ivec2 readPlace(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const auto place = reader.sequence(node, what, 2);
  return place.size() == 2 ? glm::ivec2{reader.integer<std::int32_t>(place[0]),
                                        reader.integer<std::int32_t>(place[1])}
                           : glm::ivec2{0};
}

ToiletBooth readBooth(YamlReader& reader, const YamlNode& node, std::int32_t smallest) {
  ToiletBooth booth{.model = reader.text(reader.field(node, "model"))};
  if (const YamlNode* size = node.find("size")) {
    booth.side = reader.integer<std::int32_t>(*size);
    if (booth.side < smallest || booth.side > ExtraToiletLargestSide) {
      reader.fail(*size, std::format("size is a booth's side, {} to {} here", smallest,
                                     ExtraToiletLargestSide));
    }
  }
  if (const YamlNode* clear = node.find("clear")) {
    booth.clear = reader.integer<std::int32_t>(*clear);
  }
  return booth;
}

Booths readBooths(YamlReader& reader, const YamlNode& root) {
  Booths booths{readBooth(reader, root, ExtraToiletSmallestSide)};
  if (const YamlNode* larger = root.find("larger")) {
    for (const YamlNode& node : reader.sequence(*larger, "larger")) {
      if (reader.expectKeys(node, "a larger booth", {"model", "size", "clear"}, {})) {
        booths.push_back(readBooth(reader, node, booths.back().side + 1));
      }
    }
  }
  return booths;
}

ExtraToilet readToilet(YamlReader& reader, const YamlNode& node, const Booths& booths) {
  ExtraToilet toilet;
  if (!reader.expectKeys(node, "an extra toilet", {"map", "position", "facing"},
                         {"model", "largest"})) {
    return toilet;
  }
  toilet.map = reader.text(reader.field(node, "map"));
  toilet.position = readPlace(reader, reader.field(node, "position"), "position");
  const YamlNode& facing = reader.field(node, "facing");
  toilet.facing = reader.integer<std::int32_t>(facing);
  if (toilet.facing < 0 || toilet.facing >= core::OriginalAnglePerTurn) {
    reader.fail(facing, "facing is an original rotation, 0 to 4095");
  }
  if (const YamlNode* own = node.find("model")) {
    toilet.booth.model = reader.text(*own);
    return toilet;
  }
  toilet.booth = booths.front();
  toilet.larger.assign(booths.begin() + 1, booths.end());
  if (const YamlNode* largest = node.find("largest")) {
    toilet.largestPosition = readPlace(reader, *largest, "largest");
  }
  return toilet;
}

// The cells around the booth whose middles fall in a rectangle of its own axes: from `near` to
// `far` along its front (exclusive, inclusive) and up to `half` to either side.
std::vector<assets::CollisionCell> cellsIn(const ExtraToilet& toilet, float near, float far,
                                           float half) {
  const glm::vec3 middle = toilet.worldPosition();
  const glm::vec3 forward = assets::forwardOfYaw(toilet.yaw());
  const glm::vec3 right{forward.z, 0.0F, -forward.x};
  const assets::CollisionCell centre = assets::collisionCellAt(middle);
  // The strip's far corner, turned any way.
  const auto reach = static_cast<std::int32_t>(
      std::ceil(std::hypot(far, half) / assets::CollisionCellSize) + 1.0F);
  std::vector<assets::CollisionCell> cells;
  for (std::int32_t row = centre.row - reach; row <= centre.row + reach; ++row) {
    for (std::int32_t column = centre.column - reach; column <= centre.column + reach; ++column) {
      const assets::CollisionCell cell{.column = column, .row = row};
      glm::vec3 offset = assets::collisionCellCenter(cell) - middle;
      offset.y = 0.0F;
      const float along = glm::dot(offset, forward);
      if (along > near && along <= far && std::abs(glm::dot(offset, right)) <= half) {
        cells.push_back(cell);
      }
    }
  }
  return cells;
}

} // namespace

PartnerRoom PartnerRoom::with(const PartnerRoom& other) const {
  return {.width = std::max(width, other.width),
          .height = std::max(height, other.height),
          .ahead = std::max(ahead, other.ahead),
          .behind = std::max(behind, other.behind)};
}

bool ToiletBooth::holds(const PartnerRoom& partner) const {
  // Half of what is behind it may stay out of the open front: a tail, not its body.
  const float room = static_cast<float>(side) - ExtraToiletWalls;
  return partner.width <= room && partner.ahead + (partner.behind / 2.0F) <= room &&
         partner.height <= static_cast<float>(clear);
}

ExtraToilet ExtraToilet::fitted(const PartnerRoom& partner) const {
  ExtraToilet fitted = *this;
  if (!booth.holds(partner) && !larger.empty()) {
    const auto holding = std::ranges::find_if(
        larger, [&partner](const ToiletBooth& each) { return each.holds(partner); });
    fitted.booth = holding != larger.end() ? *holding : larger.back();
    const float grown = static_cast<float>(fitted.booth.side - booth.side) /
                        static_cast<float>(larger.back().side - booth.side);
    fitted.position = glm::ivec2{glm::round(
        glm::mix(glm::vec2{position}, glm::vec2{largestPosition.value_or(position)}, grown))};
  }
  // It walks in facing the back wall: in the middle, or as far in as its front lets it.
  const float half = static_cast<float>(fitted.booth.side) / 2.0F;
  fitted.standing = std::clamp(
      std::max((partner.ahead - partner.behind) / 2.0F, partner.ahead + ExtraToiletWalls - half),
      0.0F, half);
  return fitted;
}

bool ExtraToilet::covers(const glm::vec3& point, float near) const {
  const glm::vec3 offset = point - worldPosition();
  const glm::vec3 forward = assets::forwardOfYaw(yaw());
  const float reach = (static_cast<float>(booth.side) / 2.0F) + near;
  return std::abs(glm::dot(offset, forward)) < reach &&
         std::abs((offset.x * forward.z) - (offset.z * forward.x)) < reach;
}

glm::vec3 ExtraToilet::worldPosition() const {
  return assets::toWorldPosition({position.x, 0, position.y});
}

float ExtraToilet::yaw() const {
  return assets::yawFromOriginal(facing);
}

assets::MapToilet ExtraToilet::points() const {
  // The world's forward of the rotation, back on the original's axes (its z the other way).
  const glm::vec3 forward = assets::forwardOfYaw(yaw());
  const auto ahead = [this, &forward](float distance) {
    return position +
           glm::ivec2{std::lround(forward.x * distance), std::lround(-forward.z * distance)};
  };
  const glm::ivec2 first = ahead((static_cast<float>(booth.side) / 2.0F) + ExtraToiletApproach);
  const glm::ivec2 second = ahead(standing);
  return {.index = 0, .x1 = first.x, .z1 = first.y, .x2 = second.x, .z2 = second.y};
}

std::vector<assets::CollisionCell> ExtraToilet::footprint() const {
  const float half = static_cast<float>(booth.side) / 2.0F;
  return cellsIn(*this, -half - 1.0F, half, half);
}

std::vector<assets::CollisionCell> ExtraToilet::frontCells() const {
  const float half = static_cast<float>(booth.side) / 2.0F;
  return cellsIn(*this, half, half + ExtraToiletStrip, half);
}

core::Result<std::vector<ExtraToilet>> parseExtraToilets(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, ToiletsContext, ToiletsContext,
                                           {"model", "toilets"}, {"size", "clear", "larger"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  std::vector<ExtraToilet> toilets;
  const Booths booths = readBooths(reader, root);
  for (const YamlNode& node : reader.sequence(reader.field(root, "toilets"), "toilets")) {
    toilets.push_back(readToilet(reader, node, booths));
  }
  return reader.finish(std::move(toilets), ToiletsContext);
}

core::Result<std::vector<ExtraToilet>> loadExtraToilets(const assets::VirtualFileSystem& vfs) {
  auto text = assets::readDocumentText(vfs, ExtraToiletsId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseExtraToilets(*text);
}

} // namespace dwe::game::field
