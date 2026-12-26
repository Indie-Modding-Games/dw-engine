#include "battle/screen/BattleStances.hpp"

#include <BattleView.hpp>

#include "battle/screen/BattleScreenCommands.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

bool stancesTakeDirections(const ui::Ui& ui) {
  return ui.isVisible(BattleDocument) && !ui.isVisible(PartnerMenuDocument) &&
         ui.setting(screens::FolderActiveSetting) == ui::UiValue{true};
}

} // namespace dwe::app
