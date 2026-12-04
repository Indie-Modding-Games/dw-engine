#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/game/partner/poop_piles.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/poop_adapter.hpp>
#include <dwe/session/poop_care_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>

#include "field/FieldFeature.hpp"
#include "field_pile_share.hpp"

namespace dwe::app {

// The partner's poop piles on the field (partner_impl.c: createPoopPile, renderPoop): a pile the
// partner left is placed in front of where it stands, and the piles of the map shown are drawn
// with the `poop_piles` look, at the partner's height. A pile on the field plays its scene first
// (partner.c: tickWildPoop, partner state 7): the player stops and looks, the partner runs up to
// it, squats, leaves the pile with its care effects and plays its after clip; the tamer level may
// drop at the end. A partner that eats piles goes to one near
// the player and eats it (partner_impl.c: tickPoopDetection; partner.c: partnerTickEatShit, state
// 9). The player stands while the game time runs.
class FieldPoop {
public:
  // Everything must outlive this object.
  FieldPoop(session::GameSession& session, session::PoopAdapter& poop, FieldFeature& scene);

  [[nodiscard]] bool active() const { return scene_.step != Step::None; }

  // A guest's piles are the host's: its partner's go to the host, an eat waits for its word.
  void setCoopGuest(bool guest) { coop_.guest = guest; }
  [[nodiscard]] FieldPileShare& pileShare() { return coop_.share; }
  // The poop cleanup learns of each pile the partner leaves.
  void setCare(session::PoopCareAdapter* care) { deps_.care = care; }

  // Keeps the pause menu shut during a scene.
  static constexpr std::string_view Name = "field_poop";
  static constexpr auto routes() {
    return routing::commands(
        routing::hold<contract::CommandId::OpenMenu>(routing::when<&FieldPoop::active>));
  }

  // While the field is idle on a map: places the piles the partner left, a pile on the field with
  // its scene, or sends a partner that eats piles to one near the player.
  void update();

  // One tick while active, the field's and the game time's; true on the tick the partner ate.
  bool tick(float seconds);

  // Hands the scene the piles of the map shown, once a frame.
  void show();

private:
  enum class Step : std::uint8_t { None, RunUp, Squat, After, ToPile, Eat, EatAsked };

  void placeOne();
  void checkEating();
  void finish();
  void leavePile();
  void endScene();
  bool settleEat(float seconds);
  // Sub state 3 of partnerTickEatShit at the clip's end: the pile is eaten, or asked for in co-op.
  bool eatPile(const game::field::Field& field);

  struct Deps {
    session::GameSession* session;
    session::PoopAdapter* poop;
    FieldFeature* field;
    session::PoopCareAdapter* care = nullptr;
  };
  // The scene on the way: its step and the pile the partner goes to eat.
  struct Scene {
    Step step = Step::None;
    game::partner::Tile pileTile{};
    float eatWait = 0.0F;
  };
  struct Coop {
    bool guest = false;
    FieldPileShare share;
  };

  Deps deps_;
  Scene scene_;
  Coop coop_;
};

} // namespace dwe::app
