#pragma once

#include <CommandId.hpp>
#include <FieldFeature.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <string_view>

#include "partner_walk_up.hpp"

namespace dwe::app {

// Praise and Scold in the pause menu (game_menu.c: the triangle menu's options 4 and 5, partner
// states 15 and 4): the partner walks up to the player and the two turn to each other; a praise
// plays its sound. Then the player gestures and the partner answers (tamer.c:
// tamerTickPraiseScold, where a scold plays its sound); once the player's gesture ends the partner
// is praised or scolded (handlePraiseScold), and the scene ends with the partner's clip (partner.c:
// partnerTickPraiseScold). The game time runs meanwhile; the player waits.
class PraiseScoldCall {
public:
  // The session and the UI must outlive this object.
  PraiseScoldCall(session::GameSession& session, ui::Ui& ui);

  // Whether the scene plays: the player waits meanwhile.
  [[nodiscard]] bool active() const { return step_ != Step::None; }

  static constexpr std::string_view Name = "praise_scold_call";
  // The pause menu's praise and scold; the game's menu does not open while the scene plays.
  static constexpr auto routes() {
    using contract::CommandId;
    using S = PraiseScoldCall;
    return routing::commands(routing::on<CommandId::Praise>(&S::praise),
                             routing::on<CommandId::Scold>(&S::scold),
                             routing::hold<CommandId::OpenMenu>(routing::when<&S::active>));
  }
  void praise() { play(false); }
  void scold() { play(true); }

  // Starts the scene and closes the menu it was asked from. False, and nothing happens, when the
  // field is not free for it or the partner takes neither.
  bool play(bool scold);

  // Once per frame: whether the pause menu could open over the field, which praise and scold need;
  // the menu greys them out for a partner that takes none (pause_menu.praise_enabled).
  void update(bool fieldIdle);

  // One tick while the scene plays; true on the tick the partner is praised or scolded.
  bool tick(FieldFeature& scene, float seconds, const session::FieldItemsAdapter& fieldItems);

private:
  enum class Step : std::uint8_t { None, Walk, Gesture, Answer };

  // The partner is beside the player: the sounds and the clips start.
  void gesture(FieldFeature& scene, const session::FieldItemsRules* rules);
  // handlePraiseScold.
  void apply();
  void finish(FieldFeature& scene);

  session::GameSession* session_;
  ui::Ui* ui_;
  PartnerWalkUp walkUp_;
  Step step_ = Step::None;
  bool scold_ = false;
  bool fieldIdle_ = false;
  bool praiseEnabled_ = true;
};

} // namespace dwe::app
