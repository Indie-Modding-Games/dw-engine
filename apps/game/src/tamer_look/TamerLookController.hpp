#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <SessionRecords.hpp>
#include <Ui.hpp>
#include <UiValue.hpp>

#include <optional>
#include <string_view>

#include "actors/TamerLooks.hpp"
#include "flow/PlayFlow.hpp"

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

class NewGameLook;

inline constexpr std::string_view TamerLookDocument = "tamer_look";
inline constexpr std::string_view TamerLookOfferedSetting = "tamer_look.offered";

// The packs' look table, or nothing when there is none or it does not read (logged).
[[nodiscard]] std::optional<TamerLookBook> readTamerLooks(const assets::VirtualFileSystem& files);
// Publishes what the look page shows: each slot's worn part and how many looks it offers.
void publishTamerLook(ui::Ui& ui, const TamerLookBook& book, const session::TamerLook& look);
// The look with the slot's next part (direction 1) or previous (-1); past either end, the base
// tamer's.
[[nodiscard]] session::TamerLook steppedLook(const TamerLookBook& book, session::TamerLook look,
                                             std::string_view slot, int direction);

// The tamer's look page (apps/docs/modding/tamer-looks.md): asked after the opening's questions of
// a new game (NewGameFlow) and from the player page later; each change is worn at once.
class TamerLookController {
public:
  struct Deps {
    ui::Ui& ui;
    const assets::VirtualFileSystem& files;
    const PlayFlow& flow;
    NewGameLook& newGameLook;
  };

  static constexpr std::string_view Name = "tamer_look";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = TamerLookController;
    return routing::commands(routing::on<CommandId::TamerLookOpen>(&C::open),
                             routing::on<CommandId::TamerLookNext>(&C::next),
                             routing::on<CommandId::TamerLookPrevious>(&C::previous),
                             routing::on<CommandId::TamerLookDone>(&C::done));
  }

  explicit TamerLookController(const Deps& deps) : deps_{deps} {}
  void open();
  void next(const ui::UiValue& slot);
  void previous(const ui::UiValue& slot);
  void done();

private:
  void step(const ui::UiValue& slot, int direction);
  [[nodiscard]] std::optional<session::TamerLook> worn() const;
  void wear(const session::TamerLook& look);

  Deps deps_;
  std::optional<TamerLookBook> book_;
};

} // namespace dwe::app
