#include <CardDuelFigures.hpp>
#include <YamlReader.hpp>

#include <format>

#include "figures/NoteReader.hpp"
#include "load/OptionalDocument.hpp"

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ActsContext = "duel/figure_acts.yaml";

std::vector<FigureCue> readCues(YamlReader& reader, const YamlNode& node) {
  std::vector<FigureCue> cues;
  for (const YamlNode& each : reader.sequence(node, "an event")) {
    FigureCue cue;
    if (each.isMapping() && each.find("play") != nullptr) {
      reader.expectKeys(each, "a cue", {"play"}, {"at", "until"});
      cue.play = reader.text(reader.field(each, "play"));
      cue.at = static_cast<double>(readNumberOr(reader, each, "at", 0.0F));
      if (const YamlNode* until = each.find("until")) {
        cue.until = static_cast<double>(reader.number(*until));
      }
    } else {
      cue.note = readNote(reader, each);
    }
    cues.push_back(std::move(cue));
  }
  return cues;
}

FigureAim readAim(YamlReader& reader, const YamlNode& node) {
  FigureAim aim;
  if (!reader.expectKeys(
          node, "an aim", {},
          {"point", "from_head", "nod", "nod_at_least", "turn_times", "turn", "tilt"})) {
    return aim;
  }
  if (const YamlNode* point = node.find("point")) {
    aim.point = readVec3(reader, *point);
  }
  if (const YamlNode* offset = node.find("from_head")) {
    aim.fromHead = readVec3(reader, *offset);
  }
  if (const YamlNode* nod = node.find("nod")) {
    aim.nod = reader.number(*nod);
  }
  aim.nodAtLeast = readNumberOr(reader, node, "nod_at_least", aim.nodAtLeast);
  aim.turnTimes = readNumberOr(reader, node, "turn_times", aim.turnTimes);
  aim.turn = readNumberOr(reader, node, "turn", aim.turn);
  aim.tilt = readNumberOr(reader, node, "tilt", aim.tilt);
  return aim;
}

void readRest(YamlReader& reader, const YamlNode& node, FigureActs& acts) {
  reader.expectKeys(node, "rest", {"between", "same_side_after", "clear_before"});
  const auto between = reader.sequence(reader.field(node, "between"), "between", 2);
  if (reader.ok()) {
    acts.restBetween = {reader.number(between[0]), reader.number(between[1])};
  }
  acts.sameSideAfter = static_cast<double>(reader.number(reader.field(node, "same_side_after")));
  acts.clearBefore = static_cast<double>(reader.number(reader.field(node, "clear_before")));
  if (reader.ok() && (acts.restBetween.x < 0.0F || acts.restBetween.y < acts.restBetween.x)) {
    reader.fail(node, "between runs backwards");
  }
}

void checkAims(YamlReader& reader, const YamlNode& at, const FigureActs& acts,
               const std::vector<FigureCue>& cues) {
  for (const FigureCue& cue : cues) {
    if (reader.ok() && !cue.note.aim.empty() && !acts.aims.contains(cue.note.aim)) {
      reader.fail(at, std::format("no aim is called {}", cue.note.aim));
    }
  }
}

} // namespace

core::Result<FigureActs> parseFigureActs(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, ActsContext, "the figures' acts",
                                           {"events", "moments", "aims", "rest"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  FigureActs acts;
  for (const auto& [name, aim] : reader.field(root, "aims").entries()) {
    acts.aims.insert_or_assign(name, readAim(reader, aim));
  }
  for (const auto& [name, node] : reader.field(root, "events").entries()) {
    FigureEvent event;
    if (!reader.expectKeys(node, "an event", {}, {"own", "other"})) {
      continue;
    }
    if (const YamlNode* own = node.find("own")) {
      event.own = readCues(reader, *own);
    }
    if (const YamlNode* other = node.find("other")) {
      event.other = readCues(reader, *other);
    }
    checkAims(reader, node, acts, event.own);
    checkAims(reader, node, acts, event.other);
    acts.events.insert_or_assign(name, std::move(event));
  }
  acts.moments = readMoments(reader, reader.field(root, "moments"));
  readRest(reader, reader.field(root, "rest"), acts);
  return reader.finish(std::move(acts), ActsContext);
}

core::Result<FigureActs> loadFigureActs(const assets::VirtualFileSystem& vfs) {
  return readOptional(vfs, FigureActsAssetId, parseFigureActs);
}

} // namespace dwe::game::card_duel
