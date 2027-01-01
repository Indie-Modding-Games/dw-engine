#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <MapVisits.hpp>
#include <Notebook.hpp>
#include <StoryAdapter.hpp>
#include <StoryPackState.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SaveName = "notebook";

std::string markKey(const NotebookGoal& goal, const NotebookEntry& entry) {
  return goal.id + "/" + entry.id;
}

bool holds(const NotebookDesc& desc, const NotebookSign& sign) {
  const auto& story = desc.story->state();
  if (sign.trigger) {
    return story.trigger(*sign.trigger).value_or(false);
  }
  if (sign.variable) {
    return story.variable(*sign.variable).value_or(0) >= sign.atLeast;
  }
  if (sign.visited) {
    return desc.visits != nullptr && desc.visits->visited(*sign.visited);
  }
  if (sign.wide && desc.packState != nullptr) {
    return ((desc.packState->wide(*sign.wide).value_or(0) >> sign.bit) & 1) != 0;
  }
  return false;
}

} // namespace

core::Result<YamlNode> NotebookLog::write() const {
  YamlNode entries = YamlNode::mapping();
  for (const auto& [key, mark] : record_.marks) {
    YamlNode node = YamlNode::mapping();
    node.set("level", YamlNode::scalar(std::to_string(mark.level)));
    node.set("seen", YamlNode::scalar(std::to_string(mark.seen)));
    entries.set(key, std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("goal", YamlNode::scalar(record_.goal, YamlNode::ScalarStyle::Quoted));
  root.set("entries", std::move(entries));
  return root;
}

core::Result<void> NotebookLog::read(const YamlNode& state) {
  YamlReader reader;
  NotebookRecord record;
  if (reader.expectKeys(state, SaveName, {"goal", "entries"})) {
    record.goal = reader.text(reader.field(state, "goal"));
    const YamlNode& entries = reader.field(state, "entries");
    if (!entries.isMapping()) {
      reader.fail(entries, "the entries are a mapping");
    } else {
      for (const core::YamlEntry& entry : entries.entries()) {
        if (reader.expectKeys(entry.value, "an entry", {"level", "seen"})) {
          const auto level = [&](std::string_view key) {
            return std::clamp(reader.integer<std::int32_t>(reader.field(entry.value, key)), 0,
                              NotebookDone);
          };
          record.marks[entry.key] = {.level = level("level"), .seen = level("seen")};
        }
      }
    }
  }
  auto read = reader.finish(std::move(record), std::string{SaveName});
  if (!read) {
    return std::unexpected{read.error()};
  }
  record_ = std::move(*read);
  return {};
}

core::Result<void> NotebookLog::readMissing() {
  record_ = {};
  return {};
}

NotebookMark NotebookLog::mark(const NotebookGoal& goal, const NotebookEntry& entry) const {
  const auto found = record_.marks.find(markKey(goal, entry));
  return found == record_.marks.end() ? NotebookMark{} : found->second;
}

void NotebookLog::set(const NotebookGoal& goal, const NotebookEntry& entry, std::int32_t level) {
  NotebookMark& mark = record_.marks[markKey(goal, entry)];
  mark.level = level;
  mark.seen = std::min(mark.seen, level);
}

void NotebookLog::see(const NotebookGoal& goal) {
  for (const NotebookEntry& entry : goal.entries) {
    if (const auto found = record_.marks.find(markKey(goal, entry)); found != record_.marks.end()) {
      found->second.seen = found->second.level;
    }
  }
}

Notebook::Notebook(NotebookDesc desc) : desc_(desc) {
  DWE_ASSERT(desc_.files != nullptr && desc_.story != nullptr);
  auto table = loadNotebook(*desc_.files);
  if (!table) {
    core::logWarning("notebook: {}; there is none", table.error().message);
    return;
  }
  tables_.all = std::move(*table);
  tables_.open = tables_.all;
}

void Notebook::setOptions(const NotebookOptions& options) {
  options_ = options;
  tables_.open = tables_.all;
  if (!tables_.open || options_.additions) {
    return;
  }
  const auto closed = [](const auto& one) { return one.additions; };
  std::erase_if(tables_.open->goals, closed);
  for (NotebookGoal& goal : tables_.open->goals) {
    std::erase_if(goal.entries, closed);
  }
}

core::Result<void> Notebook::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, log_, game::save::MigrationChain{});
}

core::Result<void> Notebook::startNewGame(GameSession& /*session*/) {
  return log_.readMissing();
}

void Notebook::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  if (!tables_.open) {
    return;
  }
  partner_ = session.partner().state().species;
  for (const NotebookGoal& goal : tables_.open->goals) {
    for (const NotebookEntry& entry : goal.entries) {
      const bool done = log_.mark(goal, entry).level == NotebookDone;
      if (done && !entry.lost) {
        continue;
      }
      const bool held = std::ranges::any_of(
          entry.done, [this](const NotebookSign& sign) { return holds(desc_, sign); });
      if (held != done) {
        log_.set(goal, entry, held ? NotebookDone : NotebookHints);
      }
    }
  }
}

NotebookState Notebook::state() const {
  if (goals().empty()) {
    return NotebookState::Off;
  }
  return desc_.story->state().trigger(tables_.open->ownedTrigger).value_or(false)
             ? NotebookState::Owned
             : NotebookState::Waiting;
}

core::Result<void> Notebook::give() {
  if (state() == NotebookState::Off) {
    return core::fail("there is no notebook to give");
  }
  return desc_.story->state().setTrigger(tables_.open->ownedTrigger, true);
}

std::vector<const NotebookGoal*> Notebook::goals() const {
  std::vector<const NotebookGoal*> shown;
  if (tables_.open) {
    for (const NotebookGoal& goal : tables_.open->goals) {
      if (!goal.renewedMaps || options_.renewedMaps) {
        shown.push_back(&goal);
      }
    }
  }
  return shown;
}

const NotebookGoal* Notebook::goal() const {
  const auto shown = goals();
  const auto open = std::ranges::find(shown, log_.open(), &NotebookGoal::id);
  if (open != shown.end()) {
    return *open;
  }
  return shown.empty() ? nullptr : shown.front();
}

std::int32_t Notebook::count(const NotebookTally& tally) const {
  const auto& story = desc_.story->state();
  if (tally.variable) {
    return story.variable(*tally.variable).value_or(0);
  }
  if (!tally.partnerNot.empty()) {
    return partner_.empty() || std::ranges::contains(tally.partnerNot, partner_) ? 0 : 1;
  }
  std::int32_t sum = 0;
  for (const NotebookPoints& group : tally.points) {
    sum += group.points *
           static_cast<std::int32_t>(std::ranges::count_if(group.triggers, [&](std::int32_t one) {
             return story.trigger(one).value_or(false);
           }));
  }
  return sum;
}

bool Notebook::finished(const NotebookGoal& goal) const {
  if (goal.done.empty()) {
    return std::ranges::all_of(goal.entries, [&](const NotebookEntry& entry) {
      return log_.mark(goal, entry).level == NotebookDone;
    });
  }
  return std::ranges::any_of(goal.done,
                             [this](const NotebookSign& sign) { return holds(desc_, sign); });
}

std::optional<NotebookHint> Notebook::hint() const {
  if (!options_.hints || state() == NotebookState::Off) {
    return std::nullopt;
  }
  auto order = goals();
  std::ranges::stable_partition(order, [this](const NotebookGoal* one) { return one == goal(); });
  for (const NotebookGoal* one : order) {
    for (const NotebookEntry& entry : one->entries) {
      if (const std::int32_t level = log_.mark(*one, entry).level; level < NotebookHints) {
        return NotebookHint{.goal = one,
                            .entry = &entry,
                            .level = level + 1,
                            .text = std::format("{}.{}.say_{}", one->texts, entry.id, level + 1)};
      }
    }
  }
  return std::nullopt;
}

std::optional<std::string> Notebook::tellHint() {
  const auto told = hint();
  if (!told) {
    return std::nullopt;
  }
  log_.set(*told->goal, *told->entry, told->level);
  log_.openAt(told->goal->id);
  return told->text;
}

} // namespace dwe::session
