#include "flow/options/NamingEditor.hpp"

#include <CoreLog.hpp>
#include <ScreenSettings.hpp>

#include <format>

namespace dwe::app {
namespace {

constexpr std::string_view RevisionSetting = "naming_box.revision";
constexpr std::string_view TamerTitle = "naming.tamer";
constexpr std::string_view PartnerTitle = "naming.partner";

void playNamingSound(const NamingSetup& setup, const game::story::DialogueSound& sound) {
  if (setup.sound != nullptr) {
    setup.sound->playSound(sound.slot, sound.sound);
  }
}

} // namespace

void NamingEditor::open(std::string_view name) {
  letters_.open(name, setup_->length);
  grid_.choosePages();
  cursor_.reset();
  core::logDebug("[port:story] setupNameSelectorBox (script_menu.c:2702): the {} name, {} letters",
                 setup_->target == NameTarget::Tamer ? "tamer's" : "partner's", letters_.count());
}

void NamingEditor::write(const std::string& letter) {
  const NamingLetters::Write written = letters_.write(letter, grid_.joinsHangul());
  if (written == NamingLetters::Write::Refused) {
    refuse();
    return;
  }
  if (written == NamingLetters::Write::Full) {
    cursor_.goTo(NamingButton::Ok);
  }
  playNamingSound(*setup_, setup_->sounds.confirm);
}

void NamingEditor::deleteLast() {
  if (letters_.deleteLast(grid_.joinsHangul())) {
    playNamingSound(*setup_, setup_->sounds.confirm);
  }
}

bool NamingEditor::accept() {
  if (name().empty() && setup_->target == NameTarget::Partner &&
      setup_->rules.partnerMayStayUnnamed) {
    core::logDebug("naming box: OK with no name keeps the partner's species name");
    playNamingSound(*setup_, setup_->sounds.confirm);
    return true;
  }
  if (name().empty()) {
    core::logDebug("[port:story] tickNamingBox (script_menu.c:2850): OK with no name");
    refuse();
    return false;
  }
  core::logDebug("[port:story] tickNamingBox (script_menu.c:2855): the name is '{}'", name());
  playNamingSound(*setup_, setup_->sounds.confirm);
  return true;
}

void NamingEditor::clear() {
  letters_.clear();
  core::logDebug("[port:story] tickNamingBox (script_menu.c:2794): the name is cleared");
  playNamingSound(*setup_, setup_->sounds.confirm);
}

bool NamingEditor::confirm() {
  const NamingSpot& spot = cursor_.spot();
  if (!spot.button) {
    write(grid_.letterAt(spot.side, spot.row, spot.column));
  } else if (*spot.button == NamingButton::Ok) {
    return accept();
  } else {
    deleteLast();
  }
  return false;
}

void NamingEditor::goTo(NamingButton button) {
  cursor_.goTo(button);
  playNamingSound(*setup_, setup_->sounds.cursor);
}

void NamingEditor::move(std::string_view action) {
  playNamingSound(*setup_, setup_->sounds.cursor);
  cursor_.move(action, grid_.sideRows(), grid_.columns());
}

void NamingEditor::turnPage(int step) {
  if (grid_.turnPage(step)) {
    playNamingSound(*setup_, setup_->sounds.cursor);
  }
}

void NamingEditor::refuse() const {
  playNamingSound(*setup_, setup_->sounds.refused);
}

void NamingEditor::publish() const {
  const std::size_t columns = grid_.columns() * 2;
  screens::ScreenSettings settings{
      {.name = std::format("{}.title", NamingSettingPrefix),
       .value = std::string{setup_->target == NameTarget::Tamer ? TamerTitle : PartnerTitle}},
      {.name = std::format("{}.length", NamingSettingPrefix),
       .value = static_cast<double>(letters_.length())},
      {.name = std::format("{}.rows", NamingSettingPrefix),
       .value = static_cast<double>(grid_.sideRows())},
      {.name = std::format("{}.columns", NamingSettingPrefix),
       .value = static_cast<double>(columns)},
  };
  cursor_.addSettings(settings, grid_.columns());
  grid_.addPageSettings(settings);
  letters_.addSettings(settings);
  grid_.addCellSettings(settings);
  screens::publish(*ui_, settings, RevisionSetting);
}

} // namespace dwe::app
