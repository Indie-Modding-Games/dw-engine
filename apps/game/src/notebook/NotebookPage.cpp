#include "notebook/NotebookPage.hpp"

#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <utility>

namespace dwe::app {
namespace {

using session::NotebookEntry;
using session::NotebookGoal;
using session::NotebookState;
using session::NotebookTable;

constexpr std::string_view NotebookRevision = "notebook.revision";
constexpr std::string_view OwnedSetting = "notebook.owned";
constexpr std::string_view GoalAction = "goal:";
constexpr std::int32_t PlaceLevel = 2;
constexpr std::int32_t NameLevel = 3;

std::string assetPath(const std::string& asset) {
  return asset.empty() ? std::string{} : "/" + asset;
}

void publishEntry(ui::Ui& ui, std::size_t at, const std::string& texts, const NotebookEntry& entry,
                  session::NotebookMark mark) {
  const auto put = [&](std::string_view field, ui::UiValue value) {
    ui.setSetting(std::format("notebook.entry.{}.{}", at, field), std::move(value));
  };
  const auto textFrom = [&](std::int32_t level, std::string_view field) {
    return mark.level >= level ? std::format("{}.{}.{}", texts, entry.id, field) : std::string{};
  };
  put("id", entry.id);
  put("level", static_cast<double>(mark.level));
  put("seen", static_cast<double>(mark.seen));
  put("name", textFrom(NameLevel, "name"));
  put("place", textFrom(PlaceLevel, "place"));
  for (std::int32_t note = 1; note <= session::NotebookHints; ++note) {
    put(std::format("note.{}", note), textFrom(note, std::format("hint_{}", note)));
  }
  put("drawing", assetPath(entry.drawing));
  put("x", static_cast<double>(entry.x));
  put("y", static_cast<double>(entry.y));
}

} // namespace

bool NotebookPage::take(const session::StoryScreenRequest& request) {
  if (request.screen != session::StoryScreen::Notebook || desc_.notebook == nullptr ||
      desc_.notebook->state() != NotebookState::Owned) {
    return false;
  }
  update();
  desc_.ui->show(NotebookDocument, true);
  waiting_ = request.waits;
  return true;
}

void NotebookPage::act(std::string_view action) {
  if (desc_.notebook == nullptr || desc_.notebook->state() != NotebookState::Owned) {
    return;
  }
  if (action == "next" || action == "previous") {
    turn(action == "next" ? 1 : -1);
  } else if (action == "seen") {
    desc_.notebook->log().see(*desc_.notebook->goal());
  } else if (action.starts_with(GoalAction)) {
    action.remove_prefix(GoalAction.size());
    std::size_t number = 0;
    std::from_chars(action.data(), action.data() + action.size(), number);
    if (const auto goals = desc_.notebook->goals(); number >= 1 && number <= goals.size()) {
      desc_.notebook->log().openAt(goals.at(number - 1)->id);
    }
  }
}

void NotebookPage::turn(int step) {
  const auto goals = desc_.notebook->goals();
  const auto count = std::ssize(goals);
  const auto open = std::ranges::find(goals, desc_.notebook->goal()) - goals.begin();
  desc_.notebook->log().openAt(
      goals.at(static_cast<std::size_t>((open + step + count) % count))->id);
}

void NotebookPage::update() {
  if (desc_.notebook == nullptr) {
    return;
  }
  Shown shown = now();
  if (shown_ == shown) {
    return;
  }
  publish(shown);
  shown_ = std::move(shown);
  desc_.ui->setSetting(NotebookRevision, static_cast<double>(++revision_));
}

void NotebookPage::update(session::StoryScenes& scenes) {
  if (waiting_ && !desc_.ui->isVisible(NotebookDocument)) {
    waiting_ = false;
    scenes.screenClosed();
  }
}

void NotebookPage::onAction(const ui::UiValue& value) {
  if (const auto* action = std::get_if<std::string>(&value)) {
    act(*action);
  }
}

NotebookPage::Shown NotebookPage::now() const {
  session::Notebook& notebook = *desc_.notebook;
  Shown shown;
  shown.owned = notebook.state() == NotebookState::Owned;
  const NotebookGoal* goal = notebook.goal();
  if (!shown.owned || goal == nullptr) {
    return shown;
  }
  shown.goals = notebook.goals().size();
  shown.goal = goal->id;
  shown.finished = notebook.finished(*goal);
  for (const NotebookEntry& entry : goal->entries) {
    const auto mark = notebook.log().mark(*goal, entry);
    shown.marks.push_back(mark.level);
    shown.marks.push_back(mark.seen);
  }
  for (const session::NotebookTally& tally : goal->tallies) {
    shown.counts.push_back(notebook.count(tally));
  }
  return shown;
}

void NotebookPage::publish(const Shown& shown) const {
  ui::Ui& ui = *desc_.ui;
  ui.setSetting(OwnedSetting, shown.owned);
  if (!shown.owned) {
    return;
  }
  const NotebookTable& table = *desc_.notebook->table();
  const NotebookGoal& goal = *desc_.notebook->goal();
  const auto goals = desc_.notebook->goals();
  const std::string& texts = goal.texts;
  const auto count = [&ui](std::string_view name, auto number) {
    ui.setSetting(name, static_cast<double>(number));
  };
  ui.setSetting("notebook.title", table.texts + ".title");
  ui.setSetting("notebook.ask", table.texts + ".ask");
  ui.setSetting("notebook.map", assetPath(table.map));
  ui.setSetting("notebook.map_title", table.texts + ".map");
  count("notebook.goals", goals.size());
  count("notebook.goal", std::ranges::find(goals, &goal) - goals.begin() + 1);
  for (std::size_t at = 0; at < goals.size(); ++at) {
    ui.setSetting(std::format("notebook.tab.{}.icon", at + 1), assetPath(goals.at(at)->icon));
  }
  ui.setSetting("notebook.goal.title", texts + ".title");
  ui.setSetting("notebook.goal.stamp", texts + ".stamp");
  ui.setSetting("notebook.goal.picture", assetPath(goal.picture));
  ui.setSetting("notebook.goal.finished", shown.finished);
  count("notebook.done", std::ranges::count_if(goal.entries, [&](const NotebookEntry& entry) {
          return desc_.notebook->log().mark(goal, entry).level == session::NotebookDone;
        }));
  count("notebook.tallies", goal.tallies.size());
  for (std::size_t at = 0; at < goal.tallies.size(); ++at) {
    const std::string tally = std::format("notebook.tally.{}.", at + 1);
    ui.setSetting(tally + "label", texts + "." + goal.tallies.at(at).id);
    count(tally + "count", shown.counts.at(at));
    count(tally + "goal", goal.tallies.at(at).goal);
  }
  count("notebook.entries", goal.entries.size());
  for (std::size_t at = 0; at < goal.entries.size(); ++at) {
    const NotebookEntry& entry = goal.entries.at(at);
    publishEntry(ui, at + 1, texts, entry, desc_.notebook->log().mark(goal, entry));
  }
}

} // namespace dwe::app
