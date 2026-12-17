#include "partner_events.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldParts.hpp>
#include <LocalizationCatalog.hpp>
#include <NameKeys.hpp>

#include <algorithm>
#include <string>

#include "core/ui/Messages.hpp"

namespace dwe::app {

using PartnerEventKind = game::partner::EventKind;

void showPartnerEvents(std::span<const game::partner::PartnerEvent> events,
                       const session::GameSession& session, FieldFeature& scene) {
  for (const game::partner::PartnerEvent& event : events) {
    switch (event.kind) {
    case PartnerEventKind::GotSick:
      // Its notice is the award box's (AwardScreen::noteSickness).
      break;
    case PartnerEventKind::Evolved:
    case PartnerEventKind::Reborn: {
      const std::string species = session.care().partnerView().species;
      if (auto shown = scene.parts().actors.speciesModels.showPartnerSpecies(species); !shown) {
        core::logWarning("{}", core::formatMessage(messages::PartnerModelNotShown, species,
                                                   shown.error().message));
      }
      break;
    }
    default:
      core::logDebug("{}", core::formatMessage(messages::PartnerEventNotShown,
                                               static_cast<int>(event.kind), event.value));
      break;
    }
  }
}

bool fellSick(std::span<const game::partner::PartnerEvent> events) {
  return std::ranges::any_of(events, [](const game::partner::PartnerEvent& event) {
    return event.kind == PartnerEventKind::GotSick;
  });
}

std::string partnerNameOf(const session::GameSession& session,
                          const assets::DigimonTable* species) {
  if (std::string name = session.care().partnerView().nickname; !name.empty()) {
    return name;
  }
  const screens::NameKeys names{species, nullptr, nullptr};
  return localization::tr(names.species(session.care().partnerView().species));
}

} // namespace dwe::app
