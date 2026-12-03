#include "core/input/InputShell.hpp"

#include <dwe/core/log.hpp>

#include <cstdlib>

namespace dwe::app {

std::expected<void, int> InputShell::open(bool touchScreen, const localization::Catalog& texts) {
  input_.setTouchScreen(touchScreen);
  auto scripts = script::ScriptVm::create();
  if (!scripts) {
    core::logError("{}", scripts.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  scripts_ = std::move(*scripts);
  scripts_->bindInput(input_);
  scripts_->bindTexts(texts);
  commands_.bind(*scripts_);
  return {};
}

} // namespace dwe::app
