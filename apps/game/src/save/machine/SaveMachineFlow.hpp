#pragma once

#include <BattleRegistry.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game_saves.hpp"

namespace dwe::app {

// The boxes of the save machine, as main_menu.c: tickMainMenu's menus 0x3C to 0x46 (the memory
// card's checks, 0x3F to 0x43, are the PC's save to the playthrough's slot).
enum class SaveMachineView : std::uint8_t {
  Closed,
  Register,        // 0x3C: the partner's record, «Do you want to register?»
  Slots,           // 0x3D: «Select registration slot», ten rows of the registry
  ConfirmRegister, // 0x3E: «Do you want to register <name>», the slot's note
  NoSlot,          // 0x44: a playthrough with no slot (no memory card) cannot register
  InTraining,      // 0x46: a partner below Rookie cannot register
  SaveQuestion,    // 0x45: «Do you want to save?»
  SaveDialog,      // 0x42 and the save's notices: a question or a notice of GameSaves
  Devolve,         // an addition: «Devolve <name> to <species>?» (partner_rewind)
  Rite,            // an addition: «Perform the rite of return?» (partner_rewind)
  Intro,           // an addition: the extras' intro lines, once a run (partner_rewind)
};

// What a partner extra the player chose asks of the game, once the machine closed.
enum class PartnerExtra : std::uint8_t { Devolve, Rite };

[[nodiscard]] std::string_view saveMachineViewName(SaveMachineView view);

// What the machine needs to know when it opens (main_menu.c: openSaveMachine).
struct SaveMachineFacts {
  // The playthrough saves to a slot (MEMORY_CARD_ID and MEMORY_CARD_SLOT set).
  bool hasSlot = false;
  // The partner's level is below Rookie (its species' level below 3).
  bool belowRookie = false;
  // The ruleset's partner extras the machine asks first (partner_rewind).
  bool canDevolve = false;
  bool canRite = false;
  // The text keys shown before the extras' first question; empty: none.
  std::vector<std::string> intro{};
  Playthrough playthrough;
};

// The save machine's menus (main_menu.c: openSaveMachine, tickMainMenu 0x3C to 0x46,
// registerBattleData), without UI: which box is open, what each answer does, and the registry and
// save they write. The answers are rows from 0 (yes is 0 and no is 1); cancel is the cancel button.
class SaveMachineFlow {
public:
  // The partner as it is registered now, read when the player registers it.
  using PartnerRecord = std::function<core::Result<session::RegisteredPartner>()>;

  // The no-slot notice closes by itself after this many of the original's frames (main_menu.c:
  // tickMainMenu 0x44, MAIN_MENU_TICKS >= 0x79), one a tick.
  static constexpr std::int32_t NoSlotFrames = 0x79;

  // `registry` must outlive the flow.
  SaveMachineFlow(GameSaves saves, session::BattleRegistry& registry, PartnerRecord partner);

  [[nodiscard]] SaveMachineView view() const { return state_.view; }
  [[nodiscard]] bool active() const { return state_.view != SaveMachineView::Closed; }
  // The registration slot chosen last (from 0), where the slot list's cursor starts.
  [[nodiscard]] std::size_t slot() const { return state_.slot; }
  // The save's dialog on screen in the SaveDialog view, or the intro's line in the Intro view.
  [[nodiscard]] const std::optional<SaveDialog>& dialog() const { return state_.dialog; }

  void open(const SaveMachineFacts& facts);
  // The ending's save (main_menu.c: gameClearSave): straight to the save's question (0x45), or
  // nothing, the machine staying closed, when the playthrough has no slot (TARGET_MENU -1).
  void openSaveQuestion(const SaveMachineFacts& facts);
  // The row confirmed in the open box.
  void choose(std::size_t row);
  void cancel();
  // One of the original's frames (20 a second).
  void tick();
  // How the save ended once the machine wrote, once.
  [[nodiscard]] std::optional<SaveResult> takeResult() { return std::exchange(state_.result, {}); }
  [[nodiscard]] std::optional<PartnerExtra> takeExtra() { return std::exchange(state_.extra, {}); }

private:
  void registerAndSave();
  void chooseExtra(bool yes);
  void save();
  void follow(const SaveStep& step);
  void close();

  // Where the machine writes: the playthrough's saves, the registry and the partner's record.
  struct Writes {
    GameSaves saves;
    session::BattleRegistry* registry;
    PartnerRecord partner;
  };
  struct State {
    Playthrough playthrough;
    SaveMachineView view = SaveMachineView::Closed;
    std::size_t slot = 0;
    std::int32_t frames = 0;
    std::optional<SaveDialog> dialog;
    std::optional<SaveResult> result;
    // The view the extras' questions lead to, whether the rite is asked after Devolve, and the
    // extra chosen.
    SaveMachineView next = SaveMachineView::Closed;
    bool rite = false;
    std::optional<PartnerExtra> extra;
    // The intro's lines, the one on screen and the question after them.
    std::vector<std::string> intro;
    std::size_t introLine = 0;
    SaveMachineView afterIntro = SaveMachineView::Closed;
    // The record the registration replaced, put back when the save after it does not happen.
    std::optional<std::optional<session::RegisteredPartner>> replaced;
  };

  Writes writes_;
  State state_;
};

} // namespace dwe::app
