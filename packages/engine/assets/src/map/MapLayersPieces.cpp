#include "MapLayersPieces.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "MapJetsReader.hpp"
#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view FromKey = "from";
constexpr std::string_view DepthKey = "depth";
constexpr std::string_view FootKey = "foot";
constexpr std::string_view MoveKey = "move";
constexpr std::string_view PivotKey = "pivot";
constexpr std::string_view PieceAmountKey = "amount";
constexpr std::string_view FramesKey = "frames";
constexpr std::string_view ColumnsKey = "columns";
constexpr std::string_view FacesKey = "faces";
constexpr std::string_view RestKey = "rest";
constexpr std::string_view RoamKey = "roam";
constexpr std::string_view GlowKey = "glow";
constexpr std::string_view ShyKey = "shy";
constexpr std::string_view PartKey = "part";
constexpr std::string_view FactorKey = "factor";
constexpr std::string_view ScaleKey = "scale";
constexpr std::string_view OffsetKey = "offset";
constexpr std::string_view DriftKey = "drift";
constexpr std::string_view RepeatKey = "repeat";
constexpr std::string_view OpacityKey = "opacity";
constexpr std::string_view HorizonKey = "horizon";
constexpr std::string_view BreatheKey = "breathe";

constexpr std::array<std::pair<std::string_view, MapPieceMove>, 7> Moves{
    {{"still", MapPieceMove::Still},
     {"swing", MapPieceMove::Swing},
     {"sway", MapPieceMove::Sway},
     {"spin", MapPieceMove::Spin},
     {"bob", MapPieceMove::Bob},
     {"drift", MapPieceMove::Drift},
     {"turn", MapPieceMove::Turn}}};

constexpr std::array<std::pair<std::string_view, MapPointKind>, 3> PointKinds{
    {{"fireflies", MapPointKind::Fireflies},
     {"dust", MapPointKind::Dust},
     {"leaves", MapPointKind::Leaves}}};

// What a piece does when it names only its move.
struct QuietMove {
  float amount;
  float speed;
};
QuietMove quietMove(MapPieceMove move) {
  switch (move) {
  case MapPieceMove::Swing:
    return {.amount = 2.0F, .speed = 0.35F};
  case MapPieceMove::Sway:
    return {.amount = 2.0F, .speed = 0.3F};
  case MapPieceMove::Bob:
    return {.amount = 1.5F, .speed = 0.3F};
  case MapPieceMove::Spin:
  case MapPieceMove::Turn:
    return {.amount = 0.0F, .speed = 0.1F};
  case MapPieceMove::Drift:
    return {.amount = 8.0F, .speed = 0.05F};
  case MapPieceMove::Still:
    break;
  }
  return {.amount = 0.0F, .speed = 0.0F};
}

bool turnsRoundPivot(MapPieceMove move) {
  return move == MapPieceMove::Swing || move == MapPieceMove::Sway || move == MapPieceMove::Spin;
}

void readMove(YamlReader& reader, const YamlNode& node, MapPiece& piece) {
  if (const YamlNode* move = optionalField(node, MoveKey)) {
    piece.move = named(reader, *move, Moves);
  }
  const QuietMove quiet = quietMove(piece.move);
  // One way only, across for a sway and up and down for a bob, unless both are given.
  const float across = piece.move == MapPieceMove::Bob ? 0.0F : quiet.amount;
  piece.amount = {across, piece.move == MapPieceMove::Bob ? quiet.amount : 0.0F};
  if (const YamlNode* amount = optionalField(node, PieceAmountKey)) {
    if (amount->isSequence()) {
      piece.amount = pair(reader, *amount, PieceAmountKey);
    } else {
      const float value = reader.number(*amount);
      piece.amount =
          piece.move == MapPieceMove::Bob ? glm::vec2{0.0F, value} : glm::vec2{value, 0.0F};
    }
  }
  piece.speed = numberIn(reader, node, SpeedKey, quiet.speed, {0.0F, 20.0F});
  piece.phase = numberIn(reader, node, PhaseKey, 0.0F, {0.0F, 1.0F});
  if (const YamlNode* pivot = optionalField(node, PivotKey)) {
    piece.pivot = pair(reader, *pivot, PivotKey);
  } else if (turnsRoundPivot(piece.move)) {
    reader.fail(node, "this move needs a pivot");
  }
}

std::optional<float> readScale(YamlReader& reader, const YamlNode& node) {
  if (optionalField(node, ScaleKey) == nullptr) {
    return std::nullopt;
  }
  return numberIn(reader, node, ScaleKey, 1.0F, {0.25F, 4.0F});
}

void readFrames(YamlReader& reader, const YamlNode& node, MapPiece& piece) {
  const YamlNode* frames = optionalField(node, FramesKey);
  if ((frames != nullptr) != (piece.move == MapPieceMove::Turn)) {
    reader.fail(node, "frames go with move: turn, and it needs them");
    return;
  }
  if (frames == nullptr) {
    return;
  }
  piece.frames = reader.integer<std::int32_t>(*frames);
  if (reader.ok() && (piece.frames < 2 || piece.frames > MaxPieceFrames)) {
    reader.fail(*frames,
                std::format("frames is {}, not from 2 to {}", piece.frames, MaxPieceFrames));
  }
  piece.columns = piece.frames;
  if (const YamlNode* columns = optionalField(node, ColumnsKey)) {
    piece.columns = reader.integer<std::int32_t>(*columns);
    if (reader.ok() && (piece.columns < 1 || piece.columns > piece.frames)) {
      reader.fail(*columns, std::format("columns is {}, not from 1 to its {} frames", piece.columns,
                                        piece.frames));
    }
  }
}

void readFaces(YamlReader& reader, const YamlNode& node, MapPiece& piece) {
  const YamlNode* faces = optionalField(node, FacesKey);
  if (faces == nullptr) {
    return;
  }
  piece.faces = reader.text(*faces);
  if (reader.ok() && (piece.faces.empty() || piece.move != MapPieceMove::Turn)) {
    reader.fail(*faces, "faces is a name, and goes with move: turn");
  }
}

PerHour<bool> readHourList(YamlReader& reader, const YamlNode& node) {
  PerHour<bool> hours{};
  for (const YamlNode& item : reader.sequence(node, HoursKey)) {
    const std::string name = reader.text(item);
    const auto found = std::ranges::find(MapHours, name);
    if (found == MapHours.end()) {
      reader.fail(item, std::format("'{}' is not an hour: day, dusk or night", name));
      break;
    }
    hours[static_cast<std::size_t>(found - MapHours.begin())] = true;
  }
  return hours;
}

// When it is there, and where it comes back.
void readVisits(YamlReader& reader, const YamlNode& node, MapPiece& piece) {
  constexpr float LongestRest = 600.0F;
  if (const YamlNode* hours = optionalField(node, HoursKey)) {
    piece.hours = readHourList(reader, *hours);
  }
  if (const YamlNode* rest = optionalField(node, RestKey)) {
    piece.rest = pair(reader, *rest, RestKey);
    if (reader.ok() &&
        (piece.rest.x < 0.0F || piece.rest.y < piece.rest.x || piece.rest.y > LongestRest)) {
      reader.fail(*rest, std::format("rest is from and to, in seconds, up to {}", LongestRest));
    }
  }
  if (const YamlNode* roam = optionalField(node, RoamKey)) {
    piece.roam = pair(reader, *roam, RoamKey);
  }
  const bool comesBack = piece.rest != glm::vec2{0.0F} || piece.roam != glm::vec2{0.0F};
  if (reader.ok() && comesBack && (piece.move != MapPieceMove::Turn || piece.speed <= 0.0F)) {
    reader.fail(node, "rest and roam go with move: turn, and a speed");
  }
}

void readPart(YamlReader& reader, const YamlNode& node, MapPiece& piece) {
  const YamlNode* part = optionalField(node, PartKey);
  if (part == nullptr) {
    return;
  }
  piece.part = reader.integer<std::int32_t>(*part);
  if (reader.ok() && (piece.part < 1 || !piece.tie.object)) {
    reader.fail(*part, "a part is 1 or more, of the object the piece goes with");
  }
}

MapPiece readPiece(YamlReader& reader, const YamlNode& node) {
  MapPiece piece;
  if (!reader.expectKeys(node, "a piece", {PictureKey, "box"},
                         {FromKey,   DepthKey,  FootKey,   MoveKey,    PivotKey, PieceAmountKey,
                          SpeedKey,  PhaseKey,  FramesKey, ColumnsKey, FacesKey, TriggerKey,
                          ObjectKey, UnlessKey, AfterKey,  BeforeKey,  ShyKey,   JetsKey,
                          ScaleKey,  RestKey,   RoamKey,   HoursKey,   GlowKey,   PartKey})) {
    return piece;
  }
  piece.picture = hourNames(reader, node);
  readBox(reader, node, piece.position, piece.size);
  if (const YamlNode* from = optionalField(node, FromKey)) {
    piece.from = pair(reader, *from, FromKey);
  }
  if (const YamlNode* depth = optionalField(node, DepthKey)) {
    piece.depth = reader.number(*depth);
  }
  if (const YamlNode* foot = optionalField(node, FootKey)) {
    piece.foot = pair(reader, *foot, FootKey);
  }
  if (reader.ok() && piece.depth.has_value() == piece.foot.has_value()) {
    reader.fail(node, "a piece has either a depth or a foot");
  }
  readMove(reader, node, piece);
  readFrames(reader, node, piece);
  readFaces(reader, node, piece);
  readVisits(reader, node, piece);
  piece.trigger = triggerOf(reader, node);
  piece.tie = tieOf(reader, node, "a piece");
  readPart(reader, node, piece);
  piece.shy = numberIn(reader, node, ShyKey, 0.0F, {0.0F, 200.0F});
  piece.scale = readScale(reader, node);
  if (const YamlNode* glow = optionalField(node, GlowKey)) {
    piece.glow = reader.boolean(*glow);
  }
  if (const YamlNode* jets = optionalField(node, JetsKey)) {
    piece.jets = readJets(reader, *jets);
  }
  return piece;
}

MapPlane readPlane(YamlReader& reader, const YamlNode& node) {
  MapPlane plane;
  if (!reader.expectKeys(node, "a plane", {PictureKey},
                         {FactorKey, ScaleKey, OffsetKey, DriftKey, RepeatKey, HorizonKey,
                          OpacityKey, BreatheKey})) {
    return plane;
  }
  plane.picture = hourNames(reader, node);
  plane.factor = numberIn(reader, node, FactorKey, 1.0F, {0.0F, 3.0F});
  plane.scale = readScale(reader, node);
  if (const YamlNode* offset = optionalField(node, OffsetKey)) {
    plane.offset = pair(reader, *offset, OffsetKey);
  }
  if (const YamlNode* drift = optionalField(node, DriftKey)) {
    plane.drift = pair(reader, *drift, DriftKey);
  }
  if (const YamlNode* repeat = optionalField(node, RepeatKey)) {
    plane.repeat = reader.boolean(*repeat);
  }
  if (const YamlNode* horizon = optionalField(node, HorizonKey)) {
    plane.horizon = reader.number(*horizon);
    if (!plane.repeat || plane.drift.y != 0.0F) {
      reader.fail(*horizon, "a plane with a horizon repeats and drifts only sideways");
    }
  }
  plane.opacity = hourNumbers(reader, node, OpacityKey, 1.0F, 1.0F);
  plane.breathe = numberIn(reader, node, BreatheKey, 0.0F, {0.0F, 1.0F});
  return plane;
}

MapPoints readPointGroup(YamlReader& reader, const YamlNode& node) {
  MapPoints points;
  constexpr std::string_view KindKey = "kind";
  constexpr std::string_view CountKey = "count";
  if (!reader.expectKeys(node, "a group of points", {KindKey, "box", CountKey}, {HoursKey})) {
    return points;
  }
  points.kind = named(reader, reader.field(node, KindKey), PointKinds);
  readBox(reader, node, points.position, points.size);
  points.count = positiveInteger(reader, node, CountKey, "{} must be 1 or more");
  if (reader.ok() && points.count > MaxMapPoints) {
    reader.fail(node, std::format("{} points, more than {}", points.count, MaxMapPoints));
  }
  if (const YamlNode* hours = optionalField(node, HoursKey)) {
    points.hours = readHourList(reader, *hours);
  }
  return points;
}

template <typename Read>
auto readList(YamlReader& reader, const YamlNode& list, std::string_view what, Read read) {
  std::vector<decltype(read(reader, list))> items;
  for (const YamlNode& node : reader.sequence(list, what)) {
    items.push_back(read(reader, node));
  }
  return items;
}

} // namespace

std::vector<MapPiece> readPieces(YamlReader& reader, const YamlNode& list) {
  std::vector<MapPiece> pieces = readList(reader, list, "pieces", readPiece);
  for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
    const auto moving = std::ranges::count_if(pieces, [hour](const MapPiece& piece) {
      return piece.move != MapPieceMove::Still && piece.hours[hour];
    });
    if (reader.ok() && moving > MaxMovingPieces) {
      reader.fail(list, std::format("{} moving pieces by {}, more than {}", moving, MapHours[hour],
                                    MaxMovingPieces));
    }
  }
  std::size_t jets = 0;
  for (const MapPiece& piece : pieces) {
    jets += piece.jets.size();
  }
  if (reader.ok() && jets > MaxMapJets) {
    reader.fail(list, std::format("{} jets, more than {}", jets, MaxMapJets));
  }
  return pieces;
}

std::vector<MapPlane> readPlanes(YamlReader& reader, const YamlNode& list) {
  return readList(reader, list, "planes", readPlane);
}

std::vector<MapPoints> readPoints(YamlReader& reader, const YamlNode& list) {
  return readList(reader, list, "points", readPointGroup);
}

} // namespace dwe::assets::layers
