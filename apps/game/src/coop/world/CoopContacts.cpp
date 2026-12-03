#include "coop/world/CoopContacts.hpp"

#include <dwe/session/story_adapter.hpp>

#include "coop/battle_view/CoopBattleView.hpp"

namespace dwe::app {

std::vector<game::field::NpcContact> CoopContacts::free(const game::field::Field& field) const {
  return coopContactsBesides(field.npcContacts(), fightersLeftBe_, field.npcs());
}

void CoopContacts::run(const game::field::Field& field, session::StoryAdapter& story) const {
  story.runNpcContacts(free(field), npcsLeftBe_);
}

} // namespace dwe::app
