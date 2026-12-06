#pragma once

#include <CurlingEventLog.hpp>
#include <CurlingTypes.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::game::curling {

// The dialog box of the match: the play / rules prompt (KAR_tickYesNoPrompt) and the hint pages
// (KAR_tickHintBox). `page` is MAIN_D_80135250: 0 no box, from 1 the page shown (the prompt's
// options are 3 and 4); a box pending while the opponent or the demonstration plays is page 1.
class PromptBox {
public:
  // UI_BOX_DATA[0].state: the box's open and close animations end on the next frame.
  void advance();
  // 1 play, 2 the rules once the box closed; 0 while it is open.
  std::int8_t tickYesNo(const CurlingButtons& buttons, EventLog& events);
  // Whether the box of hint group `group` is open (or opening); a confirm turns the page.
  bool tickHint(std::int32_t group, const CurlingButtons& buttons, EventLog& events);

  [[nodiscard]] std::int32_t page() const { return page_; }
  void setPage(std::int32_t page) { page_ = page; }
  [[nodiscard]] bool open() const { return state_ == State::Open; }
  // The prompt's highlighted option (0 play, 1 rules), while it is open in the prompt phase.
  [[nodiscard]] std::optional<std::int32_t> promptOption(bool prompting) const;
  // The hint page shown: its group and page (from 1), while a hint box is open.
  [[nodiscard]] std::optional<std::pair<std::int32_t, std::int32_t>> hint(bool prompting) const;

private:
  enum class State : std::uint8_t { Closed, Opening, Open, Closing };

  std::int32_t page_ = 0;
  State state_ = State::Closed;
  std::int32_t group_ = -1;
};

} // namespace dwe::game::curling
