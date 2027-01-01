#include <AssetId.hpp>
#include <NotebookTable.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <game_table_document.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view NotebookContext = NotebookId;
constexpr std::array NotebookSections{
    assets::EntrySection{.section = "goals", .entryKey = "id", .numbered = false}};
constexpr assets::TableComposition NotebookComposition{.sections = NotebookSections};

std::vector<std::string> texts(YamlReader& reader, const YamlNode& node, std::string_view key) {
  std::vector<std::string> values;
  if (const YamlNode* list = node.find(key); list != nullptr) {
    for (const YamlNode& value : reader.sequence(*list, key)) {
      values.push_back(reader.text(value));
    }
  }
  return values;
}

NotebookSign readSign(YamlReader& reader, const YamlNode& node) {
  NotebookSign sign;
  if (!reader.expectKeys(node, "a sign", {},
                         {"trigger", "wide", "bit", "variable", "at_least", "visited"})) {
    return sign;
  }
  sign.trigger = reader.optionalInteger<std::int32_t>(node, "trigger");
  sign.wide = reader.optionalInteger<std::int32_t>(node, "wide");
  sign.bit = reader.optionalInteger<std::int32_t>(node, "bit").value_or(0);
  sign.variable = reader.optionalInteger<std::int32_t>(node, "variable");
  sign.atLeast = reader.optionalInteger<std::int32_t>(node, "at_least").value_or(1);
  if (const YamlNode* map = node.find("visited"); map != nullptr) {
    sign.visited = reader.text(*map);
  }
  const int kinds =
      static_cast<int>(sign.trigger.has_value()) + static_cast<int>(sign.wide.has_value()) +
      static_cast<int>(sign.variable.has_value()) + static_cast<int>(sign.visited.has_value());
  constexpr std::int32_t LastBit = 30;
  if (reader.ok() && (kinds != 1 || sign.bit < 0 || sign.bit > LastBit)) {
    reader.fail(node, "a sign has one of trigger, wide, variable and visited");
  }
  return sign;
}

bool flag(YamlReader& reader, const YamlNode& node, std::string_view name) {
  const YamlNode* value = node.find(name);
  return value != nullptr && reader.boolean(*value);
}

NotebookEntry readEntry(YamlReader& reader, const YamlNode& node) {
  NotebookEntry entry;
  if (!reader.expectKeys(node, "an entry", {"id", "place", "at", "drawing", "done"},
                         {"packs", "lost", "additions"})) {
    return entry;
  }
  entry.id = reader.text(reader.field(node, "id"));
  entry.place = reader.text(reader.field(node, "place"));
  entry.drawing = reader.text(reader.field(node, "drawing"));
  const YamlNode& at = reader.field(node, "at");
  if (const auto spot = reader.sequence(at, "at"); spot.size() == 2) {
    entry.x = reader.number(spot[0]);
    entry.y = reader.number(spot[1]);
  } else if (reader.ok()) {
    reader.fail(at, "at is the entry's place on the map: [x, y]");
  }
  for (const YamlNode& sign : reader.sequence(reader.field(node, "done"), "done")) {
    entry.done.push_back(readSign(reader, sign));
  }
  entry.lost = flag(reader, node, "lost");
  entry.packs = texts(reader, node, "packs");
  entry.additions = flag(reader, node, "additions");
  return entry;
}

NotebookTally readTally(YamlReader& reader, const YamlNode& node) {
  NotebookTally tally;
  if (!reader.expectKeys(node, "a tally", {"id", "goal"}, {"variable", "points", "partner_not"})) {
    return tally;
  }
  tally.id = reader.text(reader.field(node, "id"));
  tally.goal = reader.integer<std::int32_t>(reader.field(node, "goal"));
  tally.variable = reader.optionalInteger<std::int32_t>(node, "variable");
  if (const YamlNode* points = node.find("points"); points != nullptr) {
    for (const YamlNode& group : reader.sequence(*points, "points")) {
      if (reader.expectKeys(group, "points", {"points", "triggers"})) {
        tally.points.push_back(
            {.points = reader.integer<std::int32_t>(reader.field(group, "points")),
             .triggers = assets::integers<std::int32_t>(reader, group, "triggers")});
      }
    }
  }
  tally.partnerNot = texts(reader, node, "partner_not");
  return tally;
}

NotebookGoal readGoal(YamlReader& reader, const YamlNode& node) {
  NotebookGoal goal;
  if (!reader.expectKeys(node, "a goal", {"id", "entries"},
                         {"packs", "without_packs", "renewed_maps", "additions", "picture", "icon",
                          "tallies", "done"})) {
    return goal;
  }
  goal.id = reader.text(reader.field(node, "id"));
  goal.packs = texts(reader, node, "packs");
  goal.withoutPacks = texts(reader, node, "without_packs");
  goal.renewedMaps = flag(reader, node, "renewed_maps");
  goal.additions = flag(reader, node, "additions");
  if (const YamlNode* picture = node.find("picture"); picture != nullptr) {
    goal.picture = reader.text(*picture);
  }
  if (const YamlNode* icon = node.find("icon"); icon != nullptr) {
    goal.icon = reader.text(*icon);
  }
  if (const YamlNode* tallies = node.find("tallies"); tallies != nullptr) {
    for (const YamlNode& tally : reader.sequence(*tallies, "tallies")) {
      goal.tallies.push_back(readTally(reader, tally));
    }
  }
  if (const YamlNode* done = node.find("done"); done != nullptr) {
    for (const YamlNode& sign : reader.sequence(*done, "done")) {
      goal.done.push_back(readSign(reader, sign));
    }
  }
  for (const YamlNode& entry : reader.sequence(reader.field(node, "entries"), "entries")) {
    goal.entries.push_back(readEntry(reader, entry));
  }
  return goal;
}

core::Result<NotebookTable> readTable(const YamlNode& root) {
  YamlReader reader;
  NotebookTable table;
  if (reader.expectKeys(root, NotebookContext, {"notebook", "goals"})) {
    const YamlNode& notebook = reader.field(root, "notebook");
    if (reader.expectKeys(notebook, "notebook", {"owned_trigger", "texts", "map"})) {
      table.ownedTrigger = reader.integer<std::int32_t>(reader.field(notebook, "owned_trigger"));
      table.texts = reader.text(reader.field(notebook, "texts"));
      table.map = reader.text(reader.field(notebook, "map"));
    }
    for (const YamlNode& goal : reader.sequence(reader.field(root, "goals"), "goals")) {
      NotebookGoal& read = table.goals.emplace_back(readGoal(reader, goal));
      read.texts = table.texts + "." + read.id.substr(read.id.find(':') + 1);
    }
  }
  return reader.finish(std::move(table), NotebookContext);
}

} // namespace

core::Result<NotebookTable> parseNotebook(std::string_view yaml) {
  auto tree = assets::parseTableDocument(yaml, NotebookContext);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  return readTable(*tree);
}

core::Result<std::optional<NotebookTable>> loadNotebook(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(NotebookId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (files.resolve(*id) == nullptr) {
    return std::optional<NotebookTable>{};
  }
  auto tree = assets::readTableDocument(files, *id, NotebookContext, NotebookComposition);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  auto table = readTable(*tree);
  if (!table) {
    return std::unexpected{table.error()};
  }
  const auto mounted = [&files](const std::string& pack) {
    return std::ranges::any_of(
        files.packs(), [&](const assets::MountedPack& one) { return one.manifest.id == pack; });
  };
  std::erase_if(table->goals, [&](NotebookGoal& goal) {
    std::erase_if(goal.entries, [&](const NotebookEntry& entry) {
      return !std::ranges::all_of(entry.packs, mounted);
    });
    return goal.entries.empty() || !std::ranges::all_of(goal.packs, mounted) ||
           std::ranges::any_of(goal.withoutPacks, mounted);
  });
  return std::optional{std::move(*table)};
}

} // namespace dwe::session
