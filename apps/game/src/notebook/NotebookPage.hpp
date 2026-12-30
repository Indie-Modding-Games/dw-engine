#pragma once

#include <CommandId.hpp>
#include <Notebook.hpp>
#include <RouteTable.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {
class StoryScenes;
struct StoryScreenRequest;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

inline constexpr std::string_view NotebookDocument = "notebook";

struct NotebookPageDesc {
  // Without one the story's screen closes at once.
  session::Notebook* notebook = nullptr;
  ui::Ui* ui = nullptr;
};

// The island notebook's screen (ui/notebook): the open goal's entries with what the player knows of
// each, published each time they change. The pause menu shows it, and the story as it hands the
// notebook over.
class NotebookPage {
public:
  static constexpr std::string_view Name = "notebook_page";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::NotebookAction>(&NotebookPage::onAction));
  }

  explicit NotebookPage(NotebookPageDesc desc) : desc_(desc) {}

  core::Result<void> addRoutes(auto& router) { return router.add(*this); }
  // Takes the story's Notebook screen; false for any other screen.
  bool take(const session::StoryScreenRequest& request);
  // One notebook_action of the document.
  void act(std::string_view action);
  // Once per frame.
  void update();
  // Tells the story once the player closed the notebook it opened.
  void update(session::StoryScenes& scenes);
  // The story waits for the player to close it.
  [[nodiscard]] bool active() const { return waiting_; }

private:
  struct Shown {
    bool owned = false;
    std::size_t goals = 0;
    std::string goal;
    bool finished = false;
    std::vector<std::int32_t> marks;
    std::vector<std::int32_t> counts;

    friend bool operator==(const Shown&, const Shown&) = default;
  };

  void onAction(const ui::UiValue& value);
  void turn(int step);
  [[nodiscard]] Shown now() const;
  void publish(const Shown& shown) const;

  NotebookPageDesc desc_;
  std::optional<Shown> shown_;
  std::int32_t revision_ = 0;
  bool waiting_ = false;
};

} // namespace dwe::app
