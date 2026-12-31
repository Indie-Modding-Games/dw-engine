#include <CardDuelFigures.hpp>
#include <YamlReader.hpp>

#include "figures/NoteReader.hpp"
#include "load/OptionalDocument.hpp"

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view FiguresContext = "duel/figures.yaml";

// Four rows of four, as they are written on paper.
glm::mat4 readMatrix(YamlReader& reader, const YamlNode& node) {
  glm::mat4 matrix{1.0F};
  const auto rows = reader.sequence(node, "a matrix", 4);
  for (std::size_t row = 0; row < rows.size(); ++row) {
    const auto numbers = reader.sequence(rows[row], "a row", 4);
    for (std::size_t column = 0; column < numbers.size(); ++column) {
      matrix[static_cast<glm::length_t>(column)][static_cast<glm::length_t>(row)] =
          reader.number(numbers[column]);
    }
  }
  return matrix;
}

FigurePlace readPlace(YamlReader& reader, const YamlNode& node) {
  FigurePlace place;
  if (!reader.expectKeys(node, "a place", {"species", "world", "box", "ambient", "lights"})) {
    return place;
  }
  place.species = reader.text(reader.field(node, "species"));
  place.world = readMatrix(reader, reader.field(node, "world"));
  const auto box = reader.sequence(reader.field(node, "box"), "box", 4);
  for (std::size_t i = 0; i < box.size(); ++i) {
    place.box[static_cast<glm::length_t>(i)] = reader.number(box[i]);
  }
  if (reader.ok() && (place.box.z <= place.box.x || place.box.w <= place.box.y)) {
    reader.fail(node, "the box is empty");
  }
  place.ambient = readVec3(reader, reader.field(node, "ambient"));
  const auto lights = reader.sequence(reader.field(node, "lights"), "lights", 3);
  for (std::size_t i = 0; i < lights.size(); ++i) {
    if (reader.expectKeys(lights[i], "a light", {"direction", "color"})) {
      place.lights[i] = {readVec3(reader, reader.field(lights[i], "direction")),
                         readVec3(reader, reader.field(lights[i], "color"))};
    }
  }
  return place;
}

FigureTable readTable(YamlReader& reader, const YamlNode& node) {
  FigureTable table;
  if (!reader.expectKeys(node, "a table", {"view", "field_of_view", "player", "rival"})) {
    return table;
  }
  table.view = readMatrix(reader, reader.field(node, "view"));
  table.fieldOfViewDegrees = reader.number(reader.field(node, "field_of_view"));
  table.places = {readPlace(reader, reader.field(node, "player")),
                  readPlace(reader, reader.field(node, "rival"))};
  return table;
}

std::vector<animation::ActingJoint> readShares(YamlReader& reader, const YamlNode& node) {
  std::vector<animation::ActingJoint> joints;
  for (const YamlNode& each : reader.sequence(node, "joints")) {
    if (reader.expectKeys(each, "a joint", {"joint", "share"})) {
      joints.push_back({.joint = reader.integer<std::uint32_t>(reader.field(each, "joint")),
                        .share = reader.number(reader.field(each, "share"))});
    }
  }
  return joints;
}

std::vector<animation::LooseJoint> readLoose(YamlReader& reader, const YamlNode& node) {
  std::vector<animation::LooseJoint> joints;
  for (const YamlNode& each : reader.sequence(node, "loose")) {
    if (reader.expectKeys(each, "a loose joint", {"joint", "hertz", "damping", "push", "limit"},
                          {"bend"})) {
      joints.push_back({.joint = reader.integer<std::uint32_t>(reader.field(each, "joint")),
                        .hertz = reader.number(reader.field(each, "hertz")),
                        .damping = reader.number(reader.field(each, "damping")),
                        .push = reader.number(reader.field(each, "push")),
                        .limitDegrees = reader.number(reader.field(each, "limit"))});
      if (const YamlNode* bend = each.find("bend")) {
        joints.back().bend = readVec3(reader, *bend);
      }
    }
  }
  return joints;
}

std::array<std::uint32_t, 6> readPatch(YamlReader& reader, const YamlNode& node) {
  std::array<std::uint32_t, 6> patch{};
  const auto numbers = reader.sequence(node, "eyelids", patch.size());
  for (std::size_t i = 0; i < numbers.size(); ++i) {
    patch[i] = reader.integer<std::uint32_t>(numbers[i]);
  }
  return patch;
}

animation::ActingBody readBody(YamlReader& reader, const YamlNode& node) {
  animation::ActingBody body;
  body.idleClip = reader.integer<std::uint32_t>(reader.field(node, "idle"));
  body.idleSpeed = readNumberOr(reader, node, "idle_speed", body.idleSpeed);
  body.quickness = readNumberOr(reader, node, "quickness", body.quickness);
  if (const YamlNode* head = node.find("head")) {
    body.head = readShares(reader, *head);
  }
  if (const YamlNode* spine = node.find("spine")) {
    body.spine = readShares(reader, *spine);
  }
  if (const YamlNode* loose = node.find("loose")) {
    body.loose = readLoose(reader, *loose);
  }
  if (const YamlNode* legs = node.find("legs")) {
    for (const YamlNode& leg : reader.sequence(*legs, "legs")) {
      const auto joints = reader.sequence(leg, "a leg", 3);
      if (reader.ok()) {
        body.legs.push_back({reader.integer<std::uint32_t>(joints[0]),
                             reader.integer<std::uint32_t>(joints[1]),
                             reader.integer<std::uint32_t>(joints[2])});
      }
    }
  }
  if (const YamlNode* step = node.find("step")) {
    reader.expectKeys(*step, "step", {"beyond", "seconds", "lift"});
    body.stepBeyond = reader.number(reader.field(*step, "beyond"));
    body.stepSeconds = reader.number(reader.field(*step, "seconds"));
    body.stepLift = reader.number(reader.field(*step, "lift"));
  }
  return body;
}

FigureCreature readCreature(YamlReader& reader, const YamlNode& node) {
  FigureCreature creature;
  if (!reader.expectKeys(node, "a creature", {"idle"},
                         {"idle_speed", "quickness", "head", "spine", "legs", "step", "loose",
                          "eyelids", "moments"})) {
    return creature;
  }
  creature.body = readBody(reader, node);
  if (const YamlNode* lids = node.find("eyelids")) {
    reader.expectKeys(*lids, "eyelids", {"half", "closed"});
    creature.eyelids = {.half = readPatch(reader, reader.field(*lids, "half")),
                        .closed = readPatch(reader, reader.field(*lids, "closed"))};
  }
  if (const YamlNode* moments = node.find("moments")) {
    creature.moments = readMoments(reader, *moments);
  }
  return creature;
}

} // namespace

core::Result<DuelFigures> parseDuelFigures(std::string_view yaml) {
  auto document =
      assets::readYamlDocument(yaml, FiguresContext, "the duel figures", {"tables", "creatures"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  DuelFigures figures;
  for (const auto& [theme, table] : reader.field(root, "tables").entries()) {
    figures.tables.insert_or_assign(theme, readTable(reader, table));
  }
  for (const auto& [species, creature] : reader.field(root, "creatures").entries()) {
    figures.creatures.insert_or_assign(species, readCreature(reader, creature));
  }
  return reader.finish(std::move(figures), FiguresContext);
}

core::Result<DuelFigures> loadDuelFigures(const assets::VirtualFileSystem& vfs) {
  return readOptional(vfs, FiguresAssetId, parseDuelFigures);
}

} // namespace dwe::game::card_duel
