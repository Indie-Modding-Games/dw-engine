#pragma once

#include <BattleMoves.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EvolutionResult.hpp>
#include <PartnerMoves.hpp>
#include <SaveSections.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
struct DigimonRow;
} // namespace dwe::assets

namespace dwe::session {

class BattleTables;
class GameSession;

// The name of the save section of the partner's moves.
inline constexpr std::string_view MovesSaveName = "moves";

// The partner's moves: the ones it learned and the four places it equips, saved in their section.
class BattleMoveBook final : public game::save::SectionSerializer {
public:
  explicit BattleMoveBook(const BattleTables& tables) : tables_(&tables) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;

  template <class Self>
  [[nodiscard]] auto& moves(this Self& self) {
    return std::forward_like<Self&>(self.moves_);
  }
  // The first partner's moves (partner_impl.c: initializePartner): it equips and learns one
  // technique, its position by species, and equips its finisher.
  core::Result<void> startNewGame(const GameSession& session);
  // A reborn partner equips one move again (evolution.c: reincarnatePartner): moves[0] = 0x2E, the
  // others 0xFF; the learned moves stay.
  void reborn();
  // Equips the species' move at `slot` in one of the four places, or empties it.
  core::Result<void> equip(const GameSession& session, std::size_t place,
                           std::optional<MoveSlot> slot);
  TechniqueToggle toggleTechnique(const GameSession& session, MoveSlot slot);
  [[nodiscard]] bool canFinishTechniqueEdit(const GameSession& session) const;
  // Teaches the partner a move outside battle (the gym's brains course: trn_reward.c:
  // TRN_tryLearnMove), with the moves learned along with it (utils2.c: learnMove). The ids it did
  // not know.
  std::vector<std::string> learnMove(std::string_view move);
  // A debug aid (the console's learn_all): the partner learns every move its species can learn
  // (learnableMoves), each as learnMove teaches it. The ids it did not know; none for a species
  // without a row.
  std::vector<std::string> learnAllMoves(const GameSession& session);
  // The new form's moves after an evolution (evl.c: EVL_applyEvolution): it learns `learned` and
  // the moves learned with it (utils2.c: learnMove), and the original's four places become
  // `equipped`.
  void evolveMoves(const std::optional<std::string>& learned,
                   const game::evolution::EquippedMoves& equipped);
  // A story order: the partner learns the move with this original number and the ones learned
  // with it (utils2.c: learnMove), and whether it knows one (story_orders_partner.cpp).
  core::Result<void> learnMoveNumber(std::int64_t number);
  [[nodiscard]] core::Result<bool> knowsMoveNumber(std::int64_t number) const;
  // The original numbers below ForgettableMoves of the moves the partner knows, from the lowest
  // (script_common.c: lostAllLives's pool, hasMove).
  [[nodiscard]] std::vector<std::int32_t> knownMoveNumbers() const;
  // utils2.c: unlearnMove: the partner forgets the move with this original number, and the first
  // of the four places that holds it empties. The ids it forgot (the original's 16-bit mask also
  // cleared the upper half of the move's word; dwe forgets only the move).
  std::vector<std::string> unlearnMoveNumber(const GameSession& session, std::int32_t number);

  // A loaded partner that knows none of its species' techniques and has none equipped cannot fight
  // or use its menu: it learns and equips the weakest one.
  void teachWithoutTechniques(const GameSession& session);

private:
  // The move catalog once the rules are read; null before.
  [[nodiscard]] const game::battle::MoveCatalog* catalog() const;
  // Empties the first of the four places that holds the move with this original number.
  void emptyPlaceOf(const assets::DigimonRow& row, std::int32_t number);

  const BattleTables* tables_;
  PartnerMoves moves_;
};

} // namespace dwe::session
