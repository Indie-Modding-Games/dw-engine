#include "MapFigures.hpp"

#include <AssetId.hpp>
#include <AssetsMessages.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <string>
#include <utility>

#include "map_document_reader.hpp"

namespace dwe::assets {

using core::YamlNode;

namespace {

constexpr std::string_view IdKey = "id";
constexpr std::string_view ModelKey = "model";
constexpr std::string_view PositionKey = "position";
constexpr std::string_view RotationKey = "rotation";
constexpr std::string_view FigureRadiusKey = "radius";
constexpr std::string_view SectionKey = "section";
constexpr std::string_view PaceKey = "pace";
constexpr std::string_view StaysKey = "stays";
constexpr std::string_view PushKey = "push";
constexpr std::string_view StepsKey = "steps";
constexpr std::string_view HopKey = "hop";
constexpr std::string_view RideKey = "ride";
constexpr std::string_view SeatKey = "seat";
constexpr std::string_view ClipKey = "clip";
constexpr std::string_view MarkKey = "mark";
constexpr std::string_view ChosenKey = "chosen";
constexpr std::string_view FigureXKey = "x";
constexpr std::string_view FigureZKey = "z";

// A map script's sections are numbered with a byte (script_interp.c).
constexpr std::int32_t LastSection = 255;

std::vector<glm::ivec2> readSteps(YamlReader& reader, const YamlNode& node) {
  std::vector<glm::ivec2> steps;
  for (const YamlNode& step : reader.sequence(reader.field(node, StepsKey), StepsKey)) {
    if (!reader.expectKeys(step, "a figure's step", {FigureXKey, FigureZKey})) {
      break;
    }
    steps.emplace_back(reader.integer<std::int32_t>(reader.field(step, FigureXKey)),
                       reader.integer<std::int32_t>(reader.field(step, FigureZKey)));
  }
  return steps;
}

MapFigurePush readPush(YamlReader& reader, const YamlNode& node) {
  MapFigurePush push;
  if (!reader.expectKeys(node, "a figure's push", {StepsKey}, {SectionKey})) {
    return push;
  }
  push.section = reader.optionalInteger<std::int32_t>(node, SectionKey).value_or(0);
  push.steps = readSteps(reader, node);
  return push;
}

MapFigureRide readRide(YamlReader& reader, const YamlNode& node) {
  MapFigureRide ride;
  if (!reader.expectKeys(node, "a figure's ride", {SeatKey, StepsKey, MarkKey, ChosenKey},
                         {ClipKey, SectionKey})) {
    return ride;
  }
  ride.seat = readMapVector(reader, reader.field(node, SeatKey));
  ride.clip = reader.optionalInteger<std::uint32_t>(node, ClipKey);
  ride.steps = readSteps(reader, node);
  ride.mark = reader.text(reader.field(node, MarkKey));
  ride.chosen = reader.text(reader.field(node, ChosenKey));
  ride.section = reader.optionalInteger<std::int32_t>(node, SectionKey).value_or(0);
  return ride;
}

MapFigure readFigure(YamlReader& reader, const YamlNode& node) {
  MapFigure figure;
  figure.id = reader.text(reader.field(node, IdKey));
  figure.model = reader.text(reader.field(node, ModelKey));
  figure.position = readMapVector(reader, reader.field(node, PositionKey));
  figure.radius = reader.integer<std::int32_t>(reader.field(node, FigureRadiusKey));
  figure.rotation = reader.optionalInteger<std::int32_t>(node, RotationKey).value_or(0);
  figure.section = reader.optionalInteger<std::int32_t>(node, SectionKey).value_or(0);
  figure.pace = reader.optionalInteger<std::int32_t>(node, PaceKey).value_or(figure.pace);
  const YamlNode* stays = node.find(StaysKey);
  figure.stays = stays != nullptr && reader.boolean(*stays);
  figure.hop = reader.optionalInteger<std::int32_t>(node, HopKey).value_or(0);
  if (const YamlNode* push = node.find(PushKey)) {
    figure.push = readPush(reader, *push);
  }
  if (const YamlNode* ride = node.find(RideKey)) {
    figure.ride = readRide(reader, *ride);
  }
  return figure;
}

// What is wrong with a figure on its own, or nothing.
std::string problemOf(const MapFigure& figure) {
  if (figure.id.empty() || !AssetId::parse(figure.model)) {
    return messages::formatMessage(messages::MapFigureModel, figure.id, figure.model);
  }
  if (figure.radius < 1 || figure.pace < 1 || figure.hop < 0) {
    return messages::formatMessage(messages::MapFigureSize, figure.id);
  }
  const auto outside = [](std::int32_t section) { return section < 0 || section > LastSection; };
  const MapFigureRide ride = figure.ride.value_or(MapFigureRide{});
  if (outside(figure.section) || outside(figure.push.section) || outside(ride.section)) {
    return messages::formatMessage(messages::MapFigureSection, figure.id, LastSection);
  }
  if (std::ranges::contains(figure.push.steps, glm::ivec2{}) ||
      std::ranges::contains(ride.steps, glm::ivec2{})) {
    return messages::formatMessage(messages::MapFigureStep, figure.id);
  }
  if (figure.ride && (!AssetId::parse(ride.mark) || !AssetId::parse(ride.chosen))) {
    return messages::formatMessage(messages::MapFigureRideMarks, figure.id, ride.mark, ride.chosen);
  }
  return {};
}

} // namespace

std::int32_t figureKeyOf(std::string_view id) {
  constexpr std::uint32_t FnvBasis = 2166136261U;
  constexpr std::uint32_t FnvPrime = 16777619U;
  std::uint32_t hash = FnvBasis;
  for (const char letter : id) {
    hash = (hash ^ static_cast<std::uint8_t>(letter)) * FnvPrime;
  }
  return std::bit_cast<std::int32_t>(hash);
}

std::vector<MapFigure> readMapFigures(YamlReader& reader, const YamlNode& map) {
  std::vector<MapFigure> figures;
  const YamlNode* list = map.isMapping() ? map.find(FiguresKey) : nullptr;
  if (list == nullptr) {
    return figures;
  }
  for (const YamlNode& item : reader.sequence(*list, FiguresKey)) {
    if (!reader.expectKeys(
            item, "a figure", {IdKey, ModelKey, PositionKey, FigureRadiusKey},
            {RotationKey, SectionKey, PaceKey, StaysKey, HopKey, PushKey, RideKey})) {
      break;
    }
    MapFigure figure = readFigure(reader, item);
    if (!reader.ok()) {
      break;
    }
    if (const std::string problem = problemOf(figure); !problem.empty()) {
      reader.fail(item, problem);
      break;
    }
    if (std::ranges::contains(figures, figureKeyOf(figure.id),
                              [](const MapFigure& known) { return figureKeyOf(known.id); })) {
      reader.fail(item, messages::formatMessage(messages::MapFigureTwice, figure.id));
      break;
    }
    figures.push_back(std::move(figure));
  }
  return figures;
}

} // namespace dwe::assets
