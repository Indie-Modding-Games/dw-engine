#pragma once

#include <dwe/ui/ui.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace dwe::app {

inline constexpr std::string_view FishingNoticeDocument = "fishing_notice";

struct FishingNotice {
  std::string text;
  std::string item;
  std::int32_t size = 0;
  // Where the view scrolls while it shows (FISH_showTextBox's point).
  glm::vec3 target{0.0F};
};

// The fishing's notices (FISH_showTextBox): one on screen at a time, the rest waiting in order.
class FishingNotices {
public:
  explicit FishingNotices(ui::Ui& ui) : ui_(&ui) {}

  void push(FishingNotice notice) { waiting_.push_back(std::move(notice)); }
  // Shows the next waiting notice unless one is on screen.
  void showNext();
  // The notice's answer: closes it and shows the next.
  void answer();
  // FISH_shutdownTextBox: the notices go, shown or waiting.
  void clear();
  [[nodiscard]] bool shown() const { return shown_; }
  [[nodiscard]] glm::vec3 target() const { return target_; }

private:
  ui::Ui* ui_;
  std::deque<FishingNotice> waiting_;
  bool shown_ = false;
  glm::vec3 target_{0.0F};
};

} // namespace dwe::app
