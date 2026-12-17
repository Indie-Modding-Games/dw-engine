#include "save/machine/SaveMachine.hpp"

#include <BattleAdapter.hpp>
#include <CityAdapter.hpp>
#include <CoreLog.hpp>
#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <MapTable.hpp>
#include <NameKeys.hpp>
#include <PartnerRewind.hpp>
#include <ScreenSettings.hpp>
#include <SessionGameClear.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view SaveMachineRevision = "save_machine.revision";
constexpr std::string_view SaveMachineSlotList = "save_machine.slot";
// The original's frames, 20 a second (3 vblanks each).
constexpr double FrameSeconds = 1.0 / 20.0;

std::string machineText(std::string_view value) {
  return std::string{value};
}

double machineNumber(std::int32_t value) {
  return static_cast<double>(value);
}

SaveMachineFacts factsOf(const session::GameSession& session,
                         const session::PartnerRewind* rewind = nullptr) {
  return {.hasSlot = session.saves().homeSlot().has_value() && session.saves().slots() != nullptr,
          .belowRookie = session.partner().species().level < game::partner::Level::Rookie,
          .canDevolve = rewind != nullptr && rewind->devolveTarget(session).has_value(),
          .canRite = rewind != nullptr && rewind->riteOffered(session),
          .playthrough = {.home = session.saves().homeSlot(),
                          .started = session.saves().playthroughStarted()}};
}

void runExtra(session::GameSession& session, session::PartnerRewind& rewind, PartnerExtra extra) {
  if (extra == PartnerExtra::Rite) {
    rewind.rite(session);
    return;
  }
  if (auto devolved = rewind.devolve(session); !devolved) {
    core::logWarning("[partner_rewind] devolve: {}", devolved.error().message);
  }
}

// Where the ending's save continues: the map of getFileCityTopMap, if the maps name it.
std::optional<std::string> clearedMapOf(const SaveMachine::Desc& desc) {
  if (desc.city == nullptr || desc.maps == nullptr) {
    return std::nullopt;
  }
  const std::optional<std::int32_t> screen = desc.city->clearedMap();
  const assets::MapEntry* entry = screen ? desc.maps->findByOriginalIndex(*screen) : nullptr;
  if (entry == nullptr) {
    core::logWarning("[port:save] gameClearSave (main_menu.c:5324): no map {} to continue on",
                     screen.value_or(-1));
    return std::nullopt;
  }
  return entry->id;
}

} // namespace

SaveMachine::SaveMachine(const Desc& desc)
    : desc_(desc),
      flow_(GameSaves(desc.session->saves().slots(),
                      [session = desc.session](game::save::SlotId slot) {
                        return session->saves().save(slot);
                      }),
            *desc.registry,
            [desc] { return session::registeredPartnerOf(*desc.session, *desc.battle); }),
      document_(*desc.ui, SaveMachineDocument) {}

bool SaveMachine::waitsForCare(Opening opening) {
  if (!desc_.session->autosave().savesWait()) {
    return false;
  }
  if (std::exchange(waiting_, opening) == Opening::None) {
    core::logDebug("{}", messages::SaveMachineWaitsForCare);
  }
  return true;
}

void SaveMachine::open() {
  if (active() || waitsForCare(Opening::Machine)) {
    return;
  }
  // openSaveMachine: MAIN_STATE 1, a story game again.
  desc_.session->progress().resumeStory();
  SaveMachineFacts facts = factsOf(*desc_.session, desc_.rewind);
  if (desc_.rewind != nullptr && (facts.canDevolve || facts.canRite)) {
    facts.intro = desc_.rewind->openIntro();
  }
  flow_.open(facts);
  frameSeconds_ = 0.0;
  follow();
}

void SaveMachine::openClearSave() {
  if (active() || waitsForCare(Opening::ClearSave)) {
    return;
  }
  static const std::optional<session::EndingGift> NoGift;
  const std::optional<session::EndingGift>& gift =
      desc_.scenes != nullptr ? desc_.scenes->rules().ending : NoGift;
  if (auto cleared = session::clearGame(*desc_.session, *desc_.registry, *desc_.battle, gift,
                                        clearedMapOf(desc_));
      !cleared) {
    core::logWarning("[port:save] awardMachinedramonData (main_menu.c:5299): {}",
                     cleared.error().message);
  }
  flow_.openSaveQuestion(factsOf(*desc_.session));
  frameSeconds_ = 0.0;
  // Without a slot nothing opens and the script goes on (scriptTickMainMenu sees CURRENT_MENU -1).
  if (!active()) {
    publishOn(desc_.events, SaveMachineClosed{});
  }
  follow();
}

void SaveMachine::choose(const ui::UiValue& row) {
  if (const double* number = std::get_if<double>(&row); number != nullptr && *number >= 0.0) {
    flow_.choose(static_cast<std::size_t>(*number));
  }
  follow();
}

void SaveMachine::cancel() {
  flow_.cancel();
  follow();
}

void SaveMachine::tick(double seconds) {
  if (waiting_ != Opening::None && !desc_.session->autosave().savesWait()) {
    const Opening opening = std::exchange(waiting_, Opening::None);
    if (opening == Opening::Machine) {
      open();
    } else {
      openClearSave();
    }
  }
  if (!active()) {
    return;
  }
  frameSeconds_ += seconds;
  while (frameSeconds_ >= FrameSeconds && active()) {
    frameSeconds_ -= FrameSeconds;
    flow_.tick();
  }
  if (!active()) {
    follow();
  }
}

void SaveMachine::follow() {
  if (const auto result = flow_.takeResult()) {
    desc_.ui->setSetting("save.last_result", std::string{saveResultName(*result)});
  }
  if (const auto extra = flow_.takeExtra(); extra && desc_.rewind != nullptr) {
    runExtra(*desc_.session, *desc_.rewind, *extra);
  }
  if (!active()) {
    if (document_.shown()) {
      document_.hide();
      publishOn(desc_.events, SaveMachineClosed{});
    }
    return;
  }
  publish();
  document_.show(true);
}

// main_menu.c: drawMainMenuStrings for the machine's views (14 to 19): the partner's record, the
// registry's rows, the slot chosen and the save's dialog.
void SaveMachine::publish() {
  const session::GameSession& session = *desc_.session;
  const auto* catalog = desc_.battle != nullptr ? &desc_.battle->tables().catalog() : nullptr;
  const screens::NameKeys names{desc_.species, nullptr, catalog};
  screens::ScreenSettings settings{
      {.name = "save_machine.view", .value = machineText(saveMachineViewName(flow_.view()))},
      {.name = "save_machine.chosen_slot", .value = static_cast<double>(flow_.slot())},
      {.name = "save_machine.slots",
       .value = static_cast<double>(session::BattleRegistry::MachineSlots)},
      {.name = "save_machine.name", .value = session.progress().names().partner}};
  if (desc_.rewind != nullptr) {
    const auto target = desc_.rewind->devolveTarget(session);
    settings.push_back(
        {.name = "save_machine.devolve_species", .value = target ? names.species(*target) : ""});
  }
  if (auto partner = session::registeredPartnerOf(session, *desc_.battle); partner) {
    settings.push_back({.name = "save_machine.species", .value = names.species(partner->species)});
    settings.push_back({.name = "save_machine.hp", .value = machineNumber(partner->hp)});
    settings.push_back({.name = "save_machine.mp", .value = machineNumber(partner->mp)});
    settings.push_back({.name = "save_machine.offense", .value = machineNumber(partner->offense)});
    settings.push_back({.name = "save_machine.defense", .value = machineNumber(partner->defense)});
    for (std::size_t place = 0; place < partner->techniques.size(); ++place) {
      const auto& move = partner->techniques.at(place);
      settings.push_back({.name = screens::listEntryName("save_machine.technique", place, "name"),
                          .value = move ? names.move(*move) : std::string{}});
    }
  } else {
    core::logWarning("[port:save] drawMainMenuStrings (main_menu.c:3065): {}",
                     partner.error().message);
  }
  for (std::size_t slot = 0; slot < session::BattleRegistry::MachineSlots; ++slot) {
    const auto& registered = desc_.registry->at(slot);
    settings.push_back({.name = screens::listEntryName(SaveMachineSlotList, slot, "taken"),
                        .value = registered.has_value()});
    settings.push_back({.name = screens::listEntryName(SaveMachineSlotList, slot, "name"),
                        .value = registered ? registered->name : std::string{}});
    settings.push_back({.name = screens::listEntryName(SaveMachineSlotList, slot, "species"),
                        .value = registered ? names.species(registered->species) : std::string{}});
  }
  const auto& dialog = flow_.dialog();
  settings.push_back({.name = "save_machine.dialog_text", .value = dialog ? dialog->text : ""});
  settings.push_back({.name = "save_machine.dialog_file", .value = dialog ? dialog->file : ""});
  settings.push_back({.name = "save_machine.dialog_question", .value = dialog && dialog->question});
  settings.push_back(
      {.name = "save_machine.dialog_start_on_yes", .value = dialog && dialog->startOnYes});
  screens::publish(*desc_.ui, settings, SaveMachineRevision);
}

} // namespace dwe::app
