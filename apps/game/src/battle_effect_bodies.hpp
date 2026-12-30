#pragma once

#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleMotion.hpp>
#include <DigimonTable.hpp>
#include <EffectRunner.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::app {

class FieldFeature;

// What the effects read of a species' row: its size, its joints and where they start on it; nothing
// for one the table lacks.
void setEffectSpecies(game::battle::EffectBody& body, const assets::DigimonTable* table,
                      std::string_view species);
[[nodiscard]] std::optional<std::int32_t> speciesRadius(const assets::DigimonTable* table,
                                                        std::string_view species);

// The battle's fighters as the techniques' effects read them (game::battle::EffectBodies): the
// battle's places and facings, the species table's sizes, and the nodes of the models the field
// draws, all in the console's axes. The partner is fighter 0; enemy k is the NPC enemyNpcs[k - 1].
// It also poses the attackers' models for the flight probe (game::battle::FlightPoses).
class BattleEffectBodies final : public game::battle::EffectBodies,
                                 public game::battle::FlightPoses {
public:
  // All must outlive this; scene and species may be null (then the fighters stand at their places
  // with no nodes and no size).
  BattleEffectBodies(const game::battle::Battle& battle, const FieldFeature* scene,
                     const assets::DigimonTable* species,
                     const std::vector<std::int32_t>& enemyNpcs)
      : battle_(&battle), scene_(scene), species_(species), enemyNpcs_(&enemyNpcs) {}

  [[nodiscard]] std::optional<game::battle::EffectBody>
  body(game::battle::FighterId fighter) const override;
  [[nodiscard]] std::optional<game::battle::EffectMatrix> node(game::battle::FighterId fighter,
                                                               std::int32_t index) const override;
  [[nodiscard]] std::optional<std::int32_t> radiusOf(std::string_view species) const override {
    return speciesRadius(species_, species);
  }
  [[nodiscard]] std::vector<game::battle::FighterId> fighters() const override;
  [[nodiscard]] game::battle::Point ground(const game::battle::EffectVector& at) const override;
  [[nodiscard]] std::optional<game::battle::EffectMatrix>
  node(game::battle::FighterId fighter, std::int32_t clip, std::int32_t frame,
       const game::battle::EffectBody& place, std::int32_t index) const override;
  // The clips of the fighter's model (game::battle::FighterClips); nothing when the field does not
  // draw it.
  [[nodiscard]] std::optional<game::battle::FighterClips>
  clips(game::battle::FighterId fighter) const;

private:
  [[nodiscard]] std::optional<std::optional<std::int32_t>>
  npcOf(game::battle::FighterId fighter) const;

  const game::battle::Battle* battle_;
  const FieldFeature* scene_;
  const assets::DigimonTable* species_;
  const std::vector<std::int32_t>* enemyNpcs_;
};

} // namespace dwe::app
