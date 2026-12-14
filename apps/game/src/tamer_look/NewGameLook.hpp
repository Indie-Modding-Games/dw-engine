#pragma once

#include <SessionRecords.hpp>
#include <Ui.hpp>

#include <optional>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

// The look a new game's tamer starts with, picked on the look page after the opening's questions
// when the packs offer parts.
class NewGameLook {
public:
  NewGameLook(ui::Ui& ui, const assets::VirtualFileSystem& files) : ui_{&ui}, files_{&files} {}

  // Whether the new game waits for the look page; the first call opens it when there are parts.
  [[nodiscard]] bool waiting();
  // The look being picked while the page is open.
  [[nodiscard]] session::TamerLook* choice() { return choice_ && !done_ ? &*choice_ : nullptr; }
  void finish() { done_ = choice_.has_value(); }
  [[nodiscard]] const std::optional<session::TamerLook>& picked() const { return choice_; }
  void reset();

private:
  ui::Ui* ui_;
  const assets::VirtualFileSystem* files_;
  bool asked_ = false;
  bool done_ = false;
  std::optional<session::TamerLook> choice_;
};

} // namespace dwe::app
