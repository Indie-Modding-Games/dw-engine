#include <StoryFigures.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::field::FigureStore;

constexpr std::string_view PlacesKey = "places";
constexpr std::string_view MapKey = "map";
constexpr std::string_view FigureKey = "figure";
constexpr std::string_view XKey = "x";
constexpr std::string_view ZKey = "z";

YamlNode number(std::int32_t value) {
  return YamlNode::scalar(std::to_string(value));
}

YamlNode placeNode(const std::string& map, std::int32_t figure, glm::ivec2 point) {
  YamlNode place = YamlNode::mapping();
  place.set(std::string{MapKey}, YamlNode::scalar(map, YamlNode::ScalarStyle::Quoted));
  place.set(std::string{FigureKey}, number(figure));
  place.set(std::string{XKey}, number(point.x));
  place.set(std::string{ZKey}, number(point.y));
  return place;
}

void readPlace(YamlReader& reader, const YamlNode& node, FigureStore& store) {
  if (!reader.expectKeys(node, PlacesKey, {MapKey, FigureKey, XKey, ZKey})) {
    return;
  }
  const auto integer = integerFields<std::int32_t>(reader, node);
  store.put(reader.text(reader.field(node, MapKey)), integer(FigureKey),
            {integer(XKey), integer(ZKey)});
}

} // namespace

class StoryFigures::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(FigureStore& store) : store_(&store) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode places = YamlNode::sequence();
    for (const auto& [map, figures] : store_->maps()) {
      for (const auto& [figure, point] : figures) {
        places.append(placeNode(map, figure, point));
      }
    }
    YamlNode root = YamlNode::mapping();
    root.set(std::string{PlacesKey}, std::move(places));
    return root;
  }

  core::Result<void> read(const YamlNode& node) override {
    YamlReader reader;
    FigureStore saved;
    if (reader.expectKeys(node, SaveName, {PlacesKey})) {
      for (const YamlNode& place : reader.sequence(reader.field(node, PlacesKey), PlacesKey)) {
        readPlace(reader, place, saved);
      }
    }
    auto read = reader.finish(std::move(saved), std::string{SaveName});
    if (!read) {
      return std::unexpected{read.error()};
    }
    *store_ = std::move(*read);
    return {};
  }

  core::Result<void> readMissing() override {
    store_->clear();
    return {};
  }

private:
  FigureStore* store_;
};

StoryFigures::StoryFigures() : serializer_(std::make_unique<Serializer>(store_)) {}

StoryFigures::~StoryFigures() = default;

core::Result<void> StoryFigures::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> StoryFigures::startNewGame(GameSession& /*session*/) {
  store_.clear();
  return {};
}

} // namespace dwe::session
