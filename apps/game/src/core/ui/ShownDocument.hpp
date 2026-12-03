#pragma once

#include <dwe/ui/ui.hpp>

#include <string_view>

namespace dwe::app {

// A document a screen shows while it needs it; it hides when the screen goes.
class ShownDocument {
public:
  ShownDocument(ui::Ui& ui, std::string_view name) : ui_(&ui), name_(name) {}
  ShownDocument(const ShownDocument&) = delete;
  ShownDocument& operator=(const ShownDocument&) = delete;
  ShownDocument(ShownDocument&&) = delete;
  ShownDocument& operator=(ShownDocument&&) = delete;
  ~ShownDocument() { hide(); }

  // Shows it once; `focus` as ui::Ui::show.
  void show(bool focus) {
    if (!shown_) {
      ui_->show(name_, focus);
      shown_ = true;
    }
  }
  void hide() {
    if (shown_) {
      ui_->hide(name_);
      shown_ = false;
    }
  }
  [[nodiscard]] bool shown() const { return shown_; }
  [[nodiscard]] ui::Ui& ui() const { return *ui_; }

private:
  ui::Ui* ui_;
  std::string_view name_;
  bool shown_ = false;
};

} // namespace dwe::app
