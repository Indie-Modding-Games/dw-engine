#include <CurlingPromptBox.hpp>

namespace dwe::game::curling {

namespace {

// The menu bank's sounds.
constexpr std::int32_t MenuBank = 0;
constexpr std::int32_t CursorSound = 2;
constexpr std::int32_t PageSound = 3;

} // namespace

void PromptBox::advance() {
  if (state_ == State::Opening) {
    state_ = State::Open;
  } else if (state_ == State::Closing) {
    state_ = State::Closed;
  }
}

std::int8_t PromptBox::tickYesNo(const CurlingButtons& buttons, EventLog& events) {
  // The two lines are drawn one a frame, then the box opens.
  if (page_ < 2) {
    ++page_;
  }
  if (state_ == State::Closed) {
    if (page_ == 2) {
      state_ = State::Opening;
      page_ = 3;
      events.emit(CurlingEvent::Kind::Prompt, 0);
    } else if (page_ == 3 || page_ == 4) {
      return static_cast<std::int8_t>(page_ - 2);
    }
  }
  if (state_ == State::Open) {
    if (buttons.confirmPressed) {
      state_ = State::Closing;
    } else if (buttons.upPressed || buttons.downPressed) {
      page_ = page_ == 3 ? 4 : 3;
      events.sound(MenuBank, CursorSound);
      events.emit(CurlingEvent::Kind::Prompt, page_ - 3);
    }
  }
  return 0;
}

bool PromptBox::tickHint(std::int32_t group, const CurlingButtons& buttons, EventLog& events) {
  if (page_ == 0) {
    return false;
  }
  if (state_ == State::Closed) {
    if (page_ == 1) {
      state_ = State::Opening;
      group_ = group;
      events.emit(CurlingEvent::Kind::Hint, group, 1);
      return true;
    }
    return false;
  }
  group_ = group;
  const std::int32_t pages = HintPages.at(static_cast<std::size_t>(group));
  if (state_ == State::Open && buttons.confirmPressed) {
    ++page_;
    events.sound(MenuBank, PageSound);
    if (pages < page_) {
      state_ = State::Closing;
      page_ = -1;
      events.emit(CurlingEvent::Kind::Hint, group, 0);
    } else {
      events.emit(CurlingEvent::Kind::Hint, group, page_);
    }
  }
  return true;
}

std::optional<std::int32_t> PromptBox::promptOption(bool prompting) const {
  if (!prompting || page_ < 3) {
    return std::nullopt;
  }
  return page_ - 3;
}

std::optional<std::pair<std::int32_t, std::int32_t>> PromptBox::hint(bool prompting) const {
  if (prompting || group_ < 0 || page_ < 1 || (state_ != State::Open && state_ != State::Opening)) {
    return std::nullopt;
  }
  return std::pair{group_, page_};
}

} // namespace dwe::game::curling
