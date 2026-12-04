#include "UiDemoState.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/bag_view.hpp>

#include <cstddef>
#include <string>

namespace dwe::app {

void DemoBag::publish(ui::Ui& ui) const {
  const screens::NameKeys names{nullptr, &items, nullptr};
  screens::publish(ui,
                   screens::settingsOf(screens::bagViewOf(inventory, items, names,
                                                          game::inventory::UseContext::Field)),
                   screens::BagRevisionSetting);
}

void DemoTechniques::publish(ui::Ui& ui) {
  game::battle::Combatant partner;
  for (std::size_t i = 0; i < moves.equipped.size(); ++i) {
    if (moves.equipped[i]) {
      partner.moves[i] = species.moves[static_cast<std::size_t>(*moves.equipped[i])];
    }
  }
  const screens::NameKeys names{nullptr, nullptr, &catalog};
  status.techniques = screens::equippedTechniqueViewsOf(partner, catalog, names);
  status.techniqueChoices = {};
  screens::setTechniqueChoices(status, species, moves, catalog, partner.moveVariants, names);
  screens::publish(ui, screens::settingsOf(status), screens::PartnerRevisionSetting);
}

void DemoTechniques::toggle(ui::Ui& ui, session::MoveSlot slot) {
  const auto result = session::toggleTechnique(moves, species, catalog, slot);
  core::logInfo("ui demo: technique slot {} outcome {}", slot, static_cast<int>(result));
  ui.setSetting("partner.technique.result",
                std::string{result == session::TechniqueToggle::Full ? "partner_menu.tech.full"
                            : result == session::TechniqueToggle::Unavailable
                                ? "partner_menu.tech.unavailable"
                                : ""});
  publish(ui);
}

} // namespace dwe::app
