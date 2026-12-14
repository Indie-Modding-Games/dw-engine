#include "WalkAsRookie.hpp"

#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>

#include <ranges>

#include "play/session/PlayParts.hpp"

namespace dwe::app {

using game::evolution::Level;

std::optional<std::string> walkFormOf(std::string_view species,
                                      std::span<const session::RememberedForm> line,
                                      const LevelOf& levelOf) {
  if (!levelOf || levelOf(species) <= Level::Rookie) {
    return std::nullopt;
  }
  for (const session::RememberedForm& form : line | std::views::reverse) {
    if (levelOf(form.species) == Level::Rookie) {
      return form.species;
    }
  }
  return std::nullopt;
}

void WalkAsRookie::update(PlayParts& parts) {
  const bool walking = on_ && !parts.coop.coopGame && !parts.scenes.battleScreen.active() &&
                       !parts.story.evolutionScene.active() && !parts.story.deathScene.active() &&
                       !parts.menus.gymScreen.active() && !parts.field.fishingScreen.active() &&
                       !parts.field.curlingScreen.active();
  if (!walking && !walking_) {
    return;
  }
  walking_ = walking;
  const session::GameSession& session = *parts.core.game.session;
  const std::string real = session.care().partnerView().species;
  std::optional<std::string> form;
  const auto& raising = parts.core.game.systems.raising;
  if (walking && raising.partnerRewind != nullptr && raising.evolution != nullptr) {
    const session::EvolutionAdapter* evolution = raising.evolution;
    form = walkFormOf(real, raising.partnerRewind->line(), [evolution](std::string_view species) {
      return evolution->parts().catalog.levelOf(species);
    });
  }
  SpeciesModels& models = parts.core.scene->parts().actors.speciesModels;
  const std::string& shown = form ? *form : real;
  if (speciesModelOf(models.drawnSpeciesOf(shown)) == models.partnerModel().str()) {
    return;
  }
  if (auto drawn = models.showPartnerSpecies(shown); !drawn) {
    core::logWarning("walk as rookie: the partner is not drawn as {}: {}", shown,
                     drawn.error().message);
  }
}

} // namespace dwe::app
