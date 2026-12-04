#include "flow/options/NamingBox.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "hangul_input.hpp"
#include "story/commands/StoryCommands.hpp"
#include "story_text_rows.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view Prefix = "naming_box";
constexpr std::string_view RevisionSetting = "naming_box.revision";
constexpr std::string_view TamerTitle = "naming.tamer";
constexpr std::string_view PartnerTitle = "naming.partner";
// A space is an empty cell: it is no letter to start a name with (tickNamingBox: 0x8140 first).
constexpr std::string_view Blank = " ";
constexpr unsigned char ContinuationMask = 0xC0U;
constexpr unsigned char ContinuationBits = 0x80U;
constexpr std::array<std::string_view, 4> MoveActions{"move_up", "move_down", "move_left",
                                                      "move_right"};
// From a button the cursor goes into the grid on this row: right to the left side's first column,
// left to the right side's last (NAMING_ROLLOVER: 0x19, 0x19 + 0x31).
constexpr std::size_t ButtonEntryRow = 5;
constexpr double NoCell = -1.0;
constexpr std::string_view PagePreviousId = "page-previous";
constexpr std::string_view PageNextId = "page-next";

bool isEastAsian(std::string_view letter) {
  if (letter.size() != 3) {
    return false; // every one of them takes three bytes of UTF-8
  }
  const auto byte = [&](std::size_t at) {
    return static_cast<char32_t>(static_cast<unsigned char>(letter[at]));
  };
  const char32_t c = ((byte(0) & 0x0FU) << 12U) | ((byte(1) & 0x3FU) << 6U) | (byte(2) & 0x3FU);
  return (c >= 0x3000U && c <= 0x30FFU) || (c >= 0x3130U && c <= 0x318FU) ||
         (c >= 0x3400U && c <= 0x4DBFU) || (c >= 0x4E00U && c <= 0x9FFFU) ||
         (c >= 0xAC00U && c <= 0xD7A3U) || (c >= 0xF900U && c <= 0xFAFFU);
}

// The letters of a text: one UTF-8 character each.
std::vector<std::string> lettersOf(std::string_view row) {
  std::vector<std::string> letters;
  for (const char c : row) {
    const auto byte = static_cast<unsigned char>(c);
    if ((byte & ContinuationMask) == ContinuationBits && !letters.empty()) {
      letters.back() += c;
    } else {
      letters.emplace_back(1, c);
    }
  }
  return letters;
}

std::vector<std::string> lettersOfName(std::string_view name, std::size_t length) {
  std::vector<std::string> letters = lettersOf(name);
  if (letters.size() > length) {
    letters.resize(length);
  }
  return letters;
}

} // namespace

NamingBox::NamingBox(ui::Ui& ui, NamingRules rules, SceneSounds sounds)
    : ui_(&ui), rules_(std::move(rules)), length_(rules_.length), openLength_(rules_.length),
      sounds_(sounds) {}

void NamingBox::setLongNames(bool on) {
  length_ = nameLength(rules_, on);
}

NamingBox::~NamingBox() {
  close();
}

void NamingBox::open(NameTarget target, std::string_view name) {
  target_ = target;
  openLength_ = length_;
  letters_ = lettersOfName(name, openLength_);
  choosePages();
  side_ = 0;
  row_ = 0;
  column_ = 0;
  button_.reset();
  held_.clear();
  typed_.clear();
  enter_ = false;
  typing_ = false;
  asked_.reset();
  open_ = true;
  core::logDebug("[port:story] setupNameSelectorBox (script_menu.c:2702): the {} name, {} letters",
                 target == NameTarget::Tamer ? "tamer's" : "partner's", letters_.size());
  publish();
  ui_->show(NamingBoxDocument);
}

void NamingBox::close() {
  if (open_) {
    open_ = false;
    ui_->hide(NamingBoxDocument);
  }
}

void NamingBox::type(std::string_view text, bool enter) {
  if (!open_) {
    return;
  }
  typed_ += text;
  enter_ = enter_ || enter;
}

std::string NamingBox::name() const {
  std::string name;
  for (const std::string& letter : letters_) {
    name += letter;
  }
  // terminateNamingBuffer: the spaces at the end are not part of the name.
  while (!name.empty() && name.back() == ' ') {
    name.pop_back();
  }
  return name;
}

void NamingBox::choosePages() {
  pages_.clear();
  page_ = 0;
  const std::string_view language = ui_->language();
  const std::string_view code = language.substr(0, language.find_first_of("_-"));
  const std::vector<NamingPage>* own = nullptr;
  for (const std::string_view key : {language, code}) {
    if (const auto found = rules_.pages.find(key); found != rules_.pages.end()) {
      own = &found->second;
      break;
    }
  }
  const auto addOwn = [&](bool afterRows) {
    if (own == nullptr) {
      return;
    }
    for (const NamingPage& page : *own) {
      if (page.afterRows == afterRows) {
        pages_.push_back({.name = page.name, .rows = &page.rows});
      }
    }
  };
  addOwn(false);
  pages_.push_back({.name = rules_.rowsPage, .rows = &rules_.rows});
  addOwn(true);
  joinsHangul_ = std::ranges::any_of(pages_, [](const Page& page) {
    return std::ranges::any_of(*page.rows, [](const std::string& row) {
      return std::ranges::any_of(lettersOf(row),
                                 [](const std::string& letter) { return isHangulJamo(letter); });
    });
  });
  typedBeyondPages_ = std::ranges::any_of(rules_.typedBeyondPages, [&](const std::string& typed) {
    return typed == language || typed == code;
  });
}

void NamingBox::turnPage(int step) {
  if (pages_.size() < 2) {
    return;
  }
  const std::size_t count = pages_.size();
  page_ = step > 0 ? (page_ + 1) % count : (page_ + count - 1) % count;
  play(sounds_.cursor);
}

std::string NamingBox::letterAt(std::size_t side, std::size_t row, std::size_t column) const {
  // tickNamingBox: the left side's rows, then the right side's (NAMING_CHAR_PAGES[page * 2 + 1]).
  const std::vector<std::string>& rows = pages_.empty() ? rules_.rows : *pages_.at(page_).rows;
  const std::vector<std::string> letters = lettersOf(rows.at(row + (side * sideRows())));
  return column < letters.size() ? letters[column] : std::string{Blank};
}

bool NamingBox::knows(std::string_view letter) const {
  if (letter == Blank) {
    return true;
  }
  for (const Page& page : pages_) {
    for (const std::string& row : *page.rows) {
      for (const std::string& known : lettersOf(row)) {
        if (known == letter) {
          return true;
        }
      }
    }
  }
  return typedBeyondPages_ && isEastAsian(letter) && ui_->fontsDraw(letter);
}

bool NamingBox::handle(const ui::UiCommand& command) {
  if (!open_) {
    return false;
  }
  const std::optional<NamingAsk> ask = namingAskOf(command);
  if (!ask) {
    if (command.name == NamingWriteCommand) {
      core::logWarning("naming box: {} takes a text", command.name);
      return true;
    }
    return false;
  }
  Asked& asked = asked_ ? *asked_ : asked_.emplace();
  asked.text += ask->text;
  asked.erases += ask->erase ? 1U : 0U;
  asked.accept = asked.accept || ask->accept;
  return true;
}

bool NamingBox::press(const input::InputState& input) {
  if (!open_) {
    return false;
  }
  if (asked_) {
    return takeAsked();
  }
  // The keyboard's text comes first: its keys are also the movement and confirm actions.
  if (!typed_.empty() || (enter_ && typing_)) {
    const bool taken = takeTyping();
    held_.clear();
    publish();
    return taken;
  }
  enter_ = false;
  const bool taken = pressButtons(input);
  publish();
  return taken;
}

bool NamingBox::takeTyping() {
  const std::string typed = std::exchange(typed_, {});
  const bool enter = std::exchange(enter_, false);
  for (const std::string& letter : lettersOf(typed)) {
    if (!knows(letter)) {
      play(sounds_.refused);
      continue;
    }
    typing_ = true;
    write(letter);
  }
  return enter && typing_ && accept();
}

bool NamingBox::takeAsked() {
  const Asked asked = *std::exchange(asked_, std::nullopt);
  for (const std::string& letter : lettersOf(asked.text)) {
    if (!knows(letter)) {
      play(sounds_.refused);
      continue;
    }
    write(letter);
  }
  for (std::size_t erase = 0; erase < asked.erases; ++erase) {
    deleteLast();
  }
  const bool taken = asked.accept && accept();
  held_.clear();
  publish();
  return taken;
}

bool NamingBox::pressButtons(const input::InputState& input) {
  // tickNamingBox: the square (`extra`) clears the whole name before anything else.
  if (input.wasPressed("extra")) {
    letters_.clear();
    core::logDebug("[port:story] tickNamingBox (script_menu.c:2794): the name is cleared");
    play(sounds_.confirm);
    return false;
  }
  // The engine's pointer: it takes the cursor to the cell or button it moves over or clicks.
  const bool clicked = input.wasClicked("confirm");
  std::optional<Spot> spot;
  if (const auto pointer = input.pointer(); pointer && (clicked || input.pointerMoved())) {
    spot = spotAt({pointer->x, pointer->y});
  }
  if (spot) {
    button_ = spot->button;
    side_ = spot->side;
    row_ = spot->row;
    column_ = spot->column;
    typing_ = false;
  }
  if (clicked && !spot) {
    const auto pointer = input.pointer();
    for (const auto [id, step] : {std::pair{PagePreviousId, -1}, std::pair{PageNextId, 1}}) {
      const auto rect = ui_->elementRect(NamingBoxDocument, std::string{id});
      if (pointer && rect && rectHolds(*rect, {pointer->x, pointer->y})) {
        turnPage(step);
        return false;
      }
    }
  }
  if (input.wasPressed("tab_next") || input.wasPressed("tab_previous")) {
    turnPage(input.wasPressed("tab_next") ? 1 : -1);
    return false;
  }
  if (input.wasPressedByKeyOrPad("confirm") || (clicked && spot)) {
    if (!button_) {
      write(letterAt(side_, row_, column_));
    } else if (*button_ == Button::Ok) {
      return accept();
    } else {
      deleteLast();
    }
  } else if (input.wasPressed("alt")) {
    // tickNamingBox: the circle (ALT_BUTTON) puts the cursor on Back.
    goTo(Button::Back);
    play(sounds_.cursor);
  } else if (input.wasPressed("cancel")) {
    deleteLast();
  } else if (input.wasPressed("pause") || input.wasPressed("menu")) {
    // tickNamingBox: Start puts the cursor on OK.
    goTo(Button::Ok);
    play(sounds_.cursor);
  } else {
    repeatMoves(input);
  }
  return false;
}

std::optional<NamingBox::Spot> NamingBox::spotAt(glm::vec2 point) const {
  const auto under = [&](const std::string& id) {
    const auto rect = ui_->elementRect(NamingBoxDocument, id);
    return rect && rectHolds(*rect, point);
  };
  if (under("button-back")) {
    return Spot{.button = Button::Back};
  }
  if (under("button-ok")) {
    return Spot{.button = Button::Ok};
  }
  for (std::size_t row = 0; row < sideRows(); ++row) {
    if (!under(std::format("row-{}", row))) {
      continue;
    }
    for (std::size_t column = 0; column < rules_.columns * 2; ++column) {
      if (under(std::format("cell-{}-{}", row, column))) {
        return Spot{.button = std::nullopt,
                    .side = column / rules_.columns,
                    .row = row,
                    .column = column % rules_.columns};
      }
    }
  }
  return std::nullopt;
}

void NamingBox::repeatMoves(const input::InputState& input) {
  for (const std::string_view action : MoveActions) {
    if (input.wasPressed(action)) {
      held_ = action;
      heldTicks_ = 0;
      move(action);
      return;
    }
  }
  if (held_.empty() || !input.isDown(held_)) {
    held_.clear();
    return;
  }
  // script_common.c: a held key moves again after the delay, then every `repeatFrames` frames.
  ++heldTicks_;
  const std::uint64_t delay =
      static_cast<std::uint64_t>(rules_.repeatDelayFrames) * rules_.frameTicks;
  const std::uint64_t period = static_cast<std::uint64_t>(rules_.repeatFrames) * rules_.frameTicks;
  if (heldTicks_ >= delay && (heldTicks_ - delay) % period == 0) {
    move(held_);
  }
}

void NamingBox::move(std::string_view action) {
  // namingSelectionUp, namingSelectionDown, namingSelectionLeft and namingSelectionRight: up and
  // down wrap round each side's rows (namingSelectionDown: the last row to the first) and swap the
  // buttons; right from a side's last column goes to the other side, or from the right side to
  // Back; left from the left side's first column goes to Back, from the right side's to the left
  // side; from a button right enters the left side and left the right side.
  typing_ = false;
  play(sounds_.cursor);
  const std::size_t last = rules_.columns - 1;
  if (button_) {
    if (action == "move_up" || action == "move_down") {
      button_ = *button_ == Button::Back ? Button::Ok : Button::Back;
    } else {
      side_ = action == "move_right" ? 0 : 1;
      column_ = action == "move_right" ? 0 : last;
      row_ = ButtonEntryRow;
      button_.reset();
    }
    return;
  }
  if (action == "move_up") {
    row_ = row_ == 0 ? sideRows() - 1 : row_ - 1;
  } else if (action == "move_down") {
    row_ = row_ + 1 == sideRows() ? 0 : row_ + 1;
  } else if (action == "move_right") {
    if (column_ < last) {
      ++column_;
    } else if (side_ == 0) {
      side_ = 1;
      column_ = 0;
    } else {
      button_ = Button::Back;
    }
  } else if (column_ > 0) {
    --column_;
  } else if (side_ == 1) {
    side_ = 0;
    column_ = last;
  } else {
    button_ = Button::Back;
  }
}

void NamingBox::write(const std::string& letter) {
  if (letter == Blank && letters_.empty()) {
    core::logDebug("[port:story] tickNamingBox (script_menu.c:2813): a name starts with no space");
    play(sounds_.refused);
    return;
  }
  if (joinsHangul_ && isHangulJamo(letter) && !letters_.empty()) {
    if (const auto join = joinHangul(letters_.back(), letter);
        join && ui_->fontsDraw(join->joined) &&
        (!join->next || (letters_.size() < openLength_ && ui_->fontsDraw(*join->next)))) {
      letters_.back() = join->joined;
      if (join->next) {
        letters_.push_back(*join->next);
      }
      if (letters_.size() == openLength_ && join->next) {
        goTo(Button::Ok);
      }
      play(sounds_.confirm);
      return;
    }
  }
  // The last letter is written again once the name is full; then the cursor goes to OK.
  if (letters_.size() == openLength_) {
    letters_.back() = letter;
  } else {
    letters_.push_back(letter);
  }
  if (letters_.size() == openLength_) {
    goTo(Button::Ok);
  }
  play(sounds_.confirm);
}

void NamingBox::deleteLast() {
  if (letters_.empty()) {
    return;
  }
  if (const auto fewer = unjoinHangul(letters_.back()); fewer && joinsHangul_) {
    letters_.back() = *fewer;
    play(sounds_.confirm);
    return;
  }
  // namingDeleteLast: the American version steps back before it clears, so a full name loses two.
  if (rules_.fullDeleteTakesTwo && letters_.size() == openLength_ && letters_.size() > 1) {
    letters_.resize(letters_.size() - 2);
  } else {
    letters_.pop_back();
  }
  play(sounds_.confirm);
}

bool NamingBox::accept() {
  if (name().empty()) {
    core::logDebug("[port:story] tickNamingBox (script_menu.c:2850): OK with no name");
    play(sounds_.refused);
    return false;
  }
  core::logDebug("[port:story] tickNamingBox (script_menu.c:2855): the name is '{}'", name());
  play(sounds_.confirm);
  return true;
}

void NamingBox::goTo(Button button) {
  button_ = button;
}

void NamingBox::play(const game::story::DialogueSound& sound) {
  if (sound_ != nullptr) {
    sound_->playSound(sound.slot, sound.sound);
  }
}

void NamingBox::publish() {
  const std::size_t columns = rules_.columns * 2;
  screens::ScreenSettings settings{
      {.name = std::format("{}.title", Prefix),
       .value = std::string{target_ == NameTarget::Tamer ? TamerTitle : PartnerTitle}},
      {.name = std::format("{}.length", Prefix), .value = static_cast<double>(openLength_)},
      {.name = std::format("{}.rows", Prefix), .value = static_cast<double>(sideRows())},
      {.name = std::format("{}.columns", Prefix), .value = static_cast<double>(columns)},
      {.name = std::format("{}.cursor_row", Prefix),
       .value = button_ ? NoCell : static_cast<double>(row_)},
      {.name = std::format("{}.cursor_column", Prefix),
       .value = button_ ? NoCell : static_cast<double>((side_ * rules_.columns) + column_)},
      {.name = std::format("{}.cursor_button", Prefix),
       .value = button_ ? static_cast<double>(std::to_underlying(*button_)) : NoCell},
      {.name = std::format("{}.pages", Prefix), .value = static_cast<double>(pages_.size())},
      {.name = std::format("{}.page", Prefix), .value = static_cast<double>(page_)},
      {.name = std::format("{}.page_name", Prefix),
       .value = pages_.empty() ? std::string{} : std::string{pages_.at(page_).name}},
  };
  // script_menu.c: renderNameDisplayBox: the name's box shows the letters so far, one per place,
  // and the skin draws the underscore under the next one.
  for (std::size_t letter = 0; letter < openLength_; ++letter) {
    settings.push_back({.name = std::format("{}.name.{}", Prefix, letter),
                        .value = letter < letters_.size() ? letters_[letter] : std::string{}});
  }
  for (std::size_t row = 0; row < sideRows(); ++row) {
    for (std::size_t column = 0; column < columns; ++column) {
      settings.push_back(
          {.name = std::format("{}.cell.{}.{}", Prefix, row, column),
           .value = letterAt(column / rules_.columns, row, column % rules_.columns)});
    }
  }
  screens::publish(*ui_, settings, RevisionSetting);
}

} // namespace dwe::app
