#pragma once

#include <NotebookTable.hpp>
#include <SaveSections.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The island notebook (docs/modding/notebook.md): what the player knows of each entry of its
// goals. A character of the story hands it over and gives its hints. Without data/notebook
// there is none.
namespace dwe::session {

class MapVisits;
class StoryAdapter;
class StoryPackState;

namespace notebook_api {
inline constexpr std::string_view State = "notebook_state";
inline constexpr std::string_view Give = "give_notebook";
inline constexpr std::string_view Hint = "notebook_hint";
inline constexpr std::string_view TellHint = "tell_notebook_hint";
} // namespace notebook_api

// Nobody offers it, it waits to be handed over, or the player has it.
enum class NotebookState { Off, Waiting, Owned };

// The game options that change it.
struct NotebookOptions {
  bool hints = true;
  // The goals about what the packs add to the original's maps, and about the renewed drawings.
  bool additions = true;
  bool renewedMaps = true;
};

// What is known of an entry: 0 nothing, 1 to 3 its hints, NotebookDone finished. Only an
// entry that can be lost goes back down.
inline constexpr std::int32_t NotebookHints = 3;
inline constexpr std::int32_t NotebookDone = 4;

struct NotebookMark {
  std::int32_t level = 0;
  // The level the player last saw on the page.
  std::int32_t seen = 0;
};

struct NotebookRecord {
  std::string goal;
  // By "<goal>/<entry>"; those of a pack that is not mounted are kept.
  std::map<std::string, NotebookMark, std::less<>> marks;
};

// What the player knows, as the save keeps it.
class NotebookLog final : public game::save::SectionSerializer {
public:
  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;

  // The id of the goal it is open at.
  [[nodiscard]] const std::string& open() const { return record_.goal; }
  void openAt(std::string_view goal) { record_.goal = std::string{goal}; }
  [[nodiscard]] NotebookMark mark(const NotebookGoal& goal, const NotebookEntry& entry) const;
  void set(const NotebookGoal& goal, const NotebookEntry& entry, std::int32_t level);
  // The player saw the goal's page.
  void see(const NotebookGoal& goal);

private:
  NotebookRecord record_;
};

// The hint to tell next, and the text key of what is said.
struct NotebookHint {
  const NotebookGoal* goal = nullptr;
  const NotebookEntry* entry = nullptr;
  std::int32_t level = 1;
  std::string text;
};

struct NotebookDesc {
  const assets::VirtualFileSystem* files = nullptr;
  StoryAdapter* story = nullptr;
  const StoryPackState* packState = nullptr;
  const MapVisits* visits = nullptr;
};

struct NotebookTables {
  std::optional<NotebookTable> all;
  // Without what the options leave out.
  std::optional<NotebookTable> open;
};

class Notebook final : public SessionSystem {
public:
  explicit Notebook(NotebookDesc desc);

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  // Marks the entries finished, handed over or not.
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;

  void setOptions(const NotebookOptions& options);
  [[nodiscard]] NotebookState state() const;
  // Both players of a co-op game get it: the trigger belongs to the world.
  core::Result<void> give();

  [[nodiscard]] const NotebookTable* table() const {
    return tables_.open ? &*tables_.open : nullptr;
  }
  [[nodiscard]] std::vector<const NotebookGoal*> goals() const;
  // The goal the notebook is open at; null without any.
  [[nodiscard]] const NotebookGoal* goal() const;
  [[nodiscard]] NotebookLog& log() { return log_; }
  [[nodiscard]] std::int32_t count(const NotebookTally& tally) const;
  [[nodiscard]] bool finished(const NotebookGoal& goal) const;

  // Of the first unfinished entry that still has a hint, the open goal's first. Empty when there
  // is none or the hints are off.
  [[nodiscard]] std::optional<NotebookHint> hint() const;
  // Writes that hint down, opens the notebook at its goal and gives its text key.
  std::optional<std::string> tellHint();

private:
  NotebookDesc desc_;
  NotebookTables tables_;
  NotebookOptions options_;
  NotebookLog log_;
  std::string partner_;
};

} // namespace dwe::session
