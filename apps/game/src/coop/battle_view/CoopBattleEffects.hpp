#pragma once

#include <dwe/game/battle/effect_runner.hpp>
#include <dwe/game/battle/hit_particles.hpp>
#include <dwe/game/battle/moves.hpp>
#include <dwe/game/battle/rules.hpp>
#include <dwe/game/battle/state.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/session/battle_effects.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "coop/battle_view/CoopBattleCues.hpp"

namespace dwe::assets {
class VirtualFileSystem;
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::app {

class FieldFeature;

// The guest's view of the host's battle runs the techniques' effects and the hit sparks itself
// from the cues of the host's frames (apps/docs/architecture/coop-combat.md §7.2), on the bodies
// its scene holds for the battle: the starter's partner (fighter 0), the enemies' NPCs, the allies.
class CoopBattleEffects {
public:
  struct Sources {
    const assets::VirtualFileSystem* files = nullptr;
    game::story::SoundPort* sound = nullptr;
    const game::battle::MoveCatalog* moves = nullptr;
    const game::battle::EffectRules* rules = nullptr;
    const assets::DigimonTable* species = nullptr;
  };

  void start(const game::coop::BattleBegin& begin, const Sources& sources, FieldFeature& scene);
  void follow(const game::coop::BattleFrame& frame, FieldFeature& scene);
  void stop(FieldFeature& scene);

private:
  class Bodies final : public game::battle::EffectBodies {
  public:
    Bodies(const FieldFeature& scene, std::vector<std::optional<std::int32_t>> npcs,
           std::vector<game::battle::EffectBody> bodies)
        : scene_(&scene), npcs_(std::move(npcs)), bodies_(std::move(bodies)) {}

    void place(const game::coop::BattleFrame& frame);
    [[nodiscard]] std::optional<game::battle::EffectBody>
    body(game::battle::FighterId fighter) const override;
    [[nodiscard]] std::optional<game::battle::EffectMatrix> node(game::battle::FighterId fighter,
                                                                 std::int32_t index) const override;
    [[nodiscard]] std::vector<game::battle::FighterId> fighters() const override;
    [[nodiscard]] game::battle::Point ground(const game::battle::EffectVector& at) const override;
    [[nodiscard]] std::vector<game::battle::Fighter> standing() const;

  private:
    const FieldFeature* scene_;
    std::vector<std::optional<std::int32_t>> npcs_;
    std::vector<game::battle::EffectBody> bodies_;
  };

  Sources sources_;
  std::optional<Bodies> bodies_;
  std::optional<session::BattleEffects> effects_;
  std::optional<game::battle::HitParticles> particles_;
  CoopCueFollower cues_;
  std::uint64_t frames_ = 0;
};

} // namespace dwe::app
