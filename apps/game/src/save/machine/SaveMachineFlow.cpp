#include "save/machine/SaveMachineFlow.hpp"

#include <CoreLog.hpp>

#include <string>
#include <utility>

namespace dwe::app {

namespace {

constexpr std::size_t SaveMachineYes = 0;

} // namespace

std::string_view saveMachineViewName(SaveMachineView view) {
  switch (view) {
  case SaveMachineView::Closed:
    return "closed";
  case SaveMachineView::Register:
    return "register";
  case SaveMachineView::Slots:
    return "slots";
  case SaveMachineView::ConfirmRegister:
    return "confirm_register";
  case SaveMachineView::NoSlot:
    return "no_slot";
  case SaveMachineView::InTraining:
    return "in_training";
  case SaveMachineView::Devolve:
    return "devolve";
  case SaveMachineView::Rite:
    return "rite";
  case SaveMachineView::Intro:
    return "intro";
  case SaveMachineView::SaveQuestion:
    return "save_question";
  case SaveMachineView::SaveDialog:
    return "save_dialog";
  }
  return "closed";
}

SaveMachineFlow::SaveMachineFlow(GameSaves saves, session::BattleRegistry& registry,
                                 PartnerRecord partner)
    : writes_{.saves = std::move(saves), .registry = &registry, .partner = std::move(partner)} {}

void SaveMachineFlow::open(const SaveMachineFacts& facts) {
  if (active()) {
    return;
  }
  // main_menu.c: openSaveMachine: the registration (0x3C), or its notice below Rookie (0x46); with
  // no card or slot, the notice of 0x44 whatever the partner.
  state_.playthrough = facts.playthrough;
  state_.slot = 0;
  state_.frames = 0;
  state_.dialog.reset();
  state_.replaced.reset();
  state_.extra.reset();
  state_.next = !facts.hasSlot      ? SaveMachineView::NoSlot
                : facts.belowRookie ? SaveMachineView::InTraining
                                    : SaveMachineView::Register;
  state_.rite = facts.canRite;
  state_.view = facts.canDevolve ? SaveMachineView::Devolve
                : facts.canRite  ? SaveMachineView::Rite
                                 : state_.next;
  state_.intro.clear();
  state_.introLine = 0;
  if ((facts.canDevolve || facts.canRite) && !facts.intro.empty()) {
    state_.intro = facts.intro;
    state_.afterIntro = state_.view;
    state_.view = SaveMachineView::Intro;
    state_.dialog = SaveDialog{.text = state_.intro.front(), .file = {}};
  }
  core::logDebug("[port:save] openSaveMachine (main_menu.c:5273): {}",
                 saveMachineViewName(state_.view));
}

void SaveMachineFlow::openSaveQuestion(const SaveMachineFacts& facts) {
  if (active()) {
    return;
  }
  state_.playthrough = facts.playthrough;
  state_.frames = 0;
  state_.dialog.reset();
  state_.replaced.reset();
  state_.view = facts.hasSlot ? SaveMachineView::SaveQuestion : SaveMachineView::Closed;
  core::logDebug("[port:save] gameClearSave (main_menu.c:5323): {}",
                 saveMachineViewName(state_.view));
}

void SaveMachineFlow::choose(std::size_t row) {
  switch (state_.view) {
  case SaveMachineView::Register:
    // 0x3C: yes lists the slots, no goes on to the save's question.
    state_.view = row == SaveMachineYes ? SaveMachineView::Slots : SaveMachineView::SaveQuestion;
    break;
  case SaveMachineView::Slots:
    // 0x3D: the slot under the cursor (BATTLE_REGISTRATION_SLOT).
    if (row < session::BattleRegistry::MachineSlots) {
      state_.slot = row;
      state_.view = SaveMachineView::ConfirmRegister;
    }
    break;
  case SaveMachineView::ConfirmRegister:
    // 0x3E: yes registers and saves (0x3F on), no goes back to the list.
    if (row == SaveMachineYes) {
      registerAndSave();
    } else {
      state_.view = SaveMachineView::Slots;
    }
    break;
  case SaveMachineView::SaveQuestion:
    // 0x45: yes saves, no closes the machine.
    if (row == SaveMachineYes) {
      save();
    } else {
      close();
    }
    break;
  case SaveMachineView::NoSlot:
    // 0x44: any button closes the notice.
    close();
    break;
  case SaveMachineView::InTraining:
    // 0x46: any button goes on to the save's question.
    state_.view = SaveMachineView::SaveQuestion;
    break;
  case SaveMachineView::SaveDialog:
    state_.dialog.reset();
    follow(writes_.saves.answer(row == SaveMachineYes));
    break;
  case SaveMachineView::Devolve:
  case SaveMachineView::Rite:
    chooseExtra(row == SaveMachineYes);
    break;
  case SaveMachineView::Intro:
    if (++state_.introLine < state_.intro.size()) {
      state_.dialog = SaveDialog{.text = state_.intro.at(state_.introLine), .file = {}};
    } else {
      state_.dialog.reset();
      state_.view = state_.afterIntro;
    }
    break;
  case SaveMachineView::Closed:
    break;
  }
}

void SaveMachineFlow::chooseExtra(bool yes) {
  const bool devolve = state_.view == SaveMachineView::Devolve;
  if (yes) {
    state_.extra = devolve ? PartnerExtra::Devolve : PartnerExtra::Rite;
    close();
    return;
  }
  state_.view = devolve && state_.rite ? SaveMachineView::Rite : state_.next;
}

void SaveMachineFlow::cancel() {
  switch (state_.view) {
  case SaveMachineView::Register:
    state_.view = SaveMachineView::SaveQuestion;
    break;
  case SaveMachineView::Slots:
  case SaveMachineView::ConfirmRegister:
    state_.view = SaveMachineView::Register;
    break;
  case SaveMachineView::NoSlot:
  case SaveMachineView::InTraining:
  case SaveMachineView::SaveDialog:
  case SaveMachineView::Devolve:
  case SaveMachineView::Rite:
    choose(1);
    break;
  case SaveMachineView::Intro:
    choose(SaveMachineYes);
    break;
  case SaveMachineView::SaveQuestion:
    // 0x45 takes no cancel: the player answers yes or no.
  case SaveMachineView::Closed:
    break;
  }
}

void SaveMachineFlow::tick() {
  if (state_.view == SaveMachineView::NoSlot && ++state_.frames >= NoSlotFrames) {
    close();
  }
}

void SaveMachineFlow::registerAndSave() {
  auto partner = writes_.partner();
  if (!partner) {
    core::logWarning("[port:save] registerBattleData (main_menu.c:5230): {}",
                     partner.error().message);
    save();
    return;
  }
  std::optional<session::RegisteredPartner> before = writes_.registry->at(state_.slot);
  if (auto registered = writes_.registry->registerAt(state_.slot, std::move(*partner));
      !registered) {
    core::logWarning("{}", registered.error().message);
    save();
    return;
  }
  state_.replaced = std::move(before);
  save();
}

void SaveMachineFlow::save() {
  follow(writes_.saves.save(state_.playthrough));
}

void SaveMachineFlow::follow(const SaveStep& step) {
  core::logDebug("[port:save] tickMainMenu (main_menu.c:4259): machine save: result {}, dialog {}",
                 step.result ? saveResultName(*step.result) : "pending",
                 step.dialog ? step.dialog->text : std::string{"none"});
  if (step.result) {
    state_.result = step.result;
    // The registration lives in the save (SAVE_FILE.saves[0]): one that was not written is undone.
    if (*step.result != SaveResult::Saved && state_.replaced) {
      if (auto restored = std::move(*state_.replaced)) {
        static_cast<void>(writes_.registry->registerAt(state_.slot, std::move(*restored)));
      } else {
        writes_.registry->clear(state_.slot);
      }
    }
    state_.replaced.reset();
  }
  if (step.dialog) {
    state_.dialog = step.dialog;
    state_.view = SaveMachineView::SaveDialog;
  } else {
    close();
  }
}

void SaveMachineFlow::close() {
  core::logDebug("[port:save] tickSaveMachine (main_menu.c:5288): save machine closed");
  state_.view = SaveMachineView::Closed;
  state_.dialog.reset();
}

} // namespace dwe::app
