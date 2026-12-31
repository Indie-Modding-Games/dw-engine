#include "figures/NoteReader.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace dwe::game::card_duel {

namespace {

using animation::ActingKind;
using assets::YamlReader;
using core::YamlNode;

constexpr std::array<std::pair<std::string_view, ActingKind>, 8> Kinds{{
    {"clip", ActingKind::Clip},
    {"look", ActingKind::Look},
    {"lean", ActingKind::Lean},
    {"sink", ActingKind::Sink},
    {"shift", ActingKind::Shift},
    {"hop", ActingKind::Hop},
    {"lie", ActingKind::Lie},
    {"eyes", ActingKind::Eyes},
}};

ActingKind readKind(YamlReader& reader, const YamlNode& node) {
  const std::string name = reader.text(node);
  const auto found =
      std::ranges::find(Kinds, name, &std::pair<std::string_view, ActingKind>::first);
  if (found == Kinds.end()) {
    reader.fail(node, std::format("a figure cannot {}", name));
    return ActingKind::Look;
  }
  return found->second;
}

animation::ActingClip readClip(YamlReader& reader, const YamlNode& node) {
  animation::ActingClip clip;
  clip.id = reader.integer<std::uint32_t>(reader.field(node, "clip"));
  clip.from = readNumberOr(reader, node, "from", clip.from);
  clip.to = readNumberOr(reader, node, "to", clip.to);
  clip.speed = readNumberOr(reader, node, "speed", clip.speed);
  clip.weight = readNumberOr(reader, node, "weight", clip.weight);
  clip.fadeIn = readNumberOr(reader, node, "fade_in", clip.fadeIn);
  clip.fadeOut = readNumberOr(reader, node, "fade_out", clip.fadeOut);
  if (const YamlNode* travel = node.find("travel")) {
    clip.travel = readVec3(reader, *travel);
  }
  if (node.find("joints") != nullptr) {
    clip.joints = assets::integers<std::uint32_t>(reader, node, "joints");
  }
  if (reader.ok() && (clip.speed <= 0.0F || clip.fadeIn <= 0.0F || clip.fadeOut <= 0.0F)) {
    reader.fail(node, "speed and fades must be more than 0");
  }
  return clip;
}

double readSeconds(YamlReader& reader, const YamlNode& node, ActingKind kind) {
  const YamlNode* seconds = node.find("for");
  if (seconds == nullptr) {
    return kind == ActingKind::Clip ? 0.0 : 1.0;
  }
  return seconds->isScalar() && seconds->text() == "end"
             ? animation::EndlessNote
             : static_cast<double>(reader.number(*seconds));
}

std::vector<FigureNote> readNotes(YamlReader& reader, const YamlNode& node) {
  std::vector<FigureNote> notes;
  for (const YamlNode& each : reader.sequence(node, "notes")) {
    notes.push_back(readNote(reader, each));
  }
  return notes;
}

std::vector<FigureMoment> readMoment(YamlReader& reader, const YamlNode& node) {
  if (node.isMapping()) {
    reader.expectKeys(node, "a moment", {"lead", "notes"});
    return {{.lead = static_cast<double>(reader.number(reader.field(node, "lead"))),
             .notes = readNotes(reader, reader.field(node, "notes"))}};
  }
  const auto lines = reader.sequence(node, "a moment");
  if (lines.empty() || !lines.front().isSequence()) {
    return {{.lead = 0.0, .notes = readNotes(reader, node)}};
  }
  std::vector<FigureMoment> ways;
  for (const YamlNode& way : lines) {
    ways.push_back({.lead = 0.0, .notes = readNotes(reader, way)});
  }
  return ways;
}

} // namespace

glm::vec3 readVec3(YamlReader& reader, const YamlNode& node) {
  glm::vec3 value{0.0F};
  const auto numbers = reader.sequence(node, "three numbers", 3);
  for (std::size_t i = 0; i < numbers.size(); ++i) {
    value[static_cast<glm::length_t>(i)] = reader.number(numbers[i]);
  }
  return value;
}

float readNumberOr(YamlReader& reader, const YamlNode& mapping, std::string_view key,
                   float otherwise) {
  const YamlNode* node = mapping.find(key);
  return node == nullptr ? otherwise : reader.number(*node);
}

FigureNote readNote(YamlReader& reader, const YamlNode& node) {
  FigureNote read;
  if (!reader.expectKeys(node, "a note", {"do"},
                         {"at", "for", "by", "to", "clip", "from", "speed", "weight", "fade_in",
                          "fade_out", "travel", "joints", "height", "closed"})) {
    return read;
  }
  animation::ActingNote& note = read.note;
  note.kind = readKind(reader, reader.field(node, "do"));
  note.at = static_cast<double>(readNumberOr(reader, node, "at", 0.0F));
  note.seconds = readSeconds(reader, node, note.kind);
  switch (note.kind) {
  case ActingKind::Clip:
    note.clip = readClip(reader, node);
    break;
  case ActingKind::Look:
    read.aim = reader.text(reader.field(node, "to"));
    break;
  case ActingKind::Lean:
  case ActingKind::Shift:
    note.amount = readVec3(reader, reader.field(node, "by"));
    break;
  case ActingKind::Sink:
  case ActingKind::Hop:
    note.amount.x = reader.number(reader.field(node, "height"));
    break;
  case ActingKind::Eyes:
    note.amount.x = node.find("closed") != nullptr && reader.boolean(*node.find("closed")) ? 1 : 0;
    break;
  case ActingKind::Lie:
    break;
  }
  return read;
}

FigureMoments readMoments(YamlReader& reader, const YamlNode& node) {
  FigureMoments moments;
  if (!node.isMapping()) {
    reader.fail(node, "the moments are not a mapping");
    return moments;
  }
  for (const auto& [name, moment] : node.entries()) {
    moments.insert_or_assign(name, readMoment(reader, moment));
  }
  return moments;
}

} // namespace dwe::game::card_duel
