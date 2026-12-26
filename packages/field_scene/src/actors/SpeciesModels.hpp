#pragma once

#include <AssetId.hpp>
#include <AssetsPartnerClips.hpp>
#include <CoreError.hpp>
#include <FieldActor.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <ModelData.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "actors/FieldCast.hpp"
#include "actors/TamerLooks.hpp"

namespace dwe::app {

// The packs' models of the player and of the partner.
inline constexpr std::string_view PlayerCharacter = "models/tamer";
inline constexpr std::string_view PartnerCharacter = "models/partner";

struct ActorPosesState;
struct FieldCast;
struct FieldCore;
class PartnerFollowLook;
struct PartnerSceneClipState;

// The character document the map's NPCs are drawn with: their species' model with the partner's
// animations, whose clip ids every species shares (as SpeciesModels::showPartnerSpecies draws the
// partner); those a model lacks are left out.
inline constexpr std::string_view NpcCharacter = "models/partner";
// The model id a species is drawn with (the species folder's model).
[[nodiscard]] std::string speciesModelOf(std::string_view species);
// Changes a map's NPCs as it loads, before the field places them (a randomized run's enemies).
using MapNpcsHook = std::function<void(std::string_view map, std::span<assets::MapNpc> npcs)>;

// The species another one is seen as.
struct SpeciesLooks {
  // Unset, each species draws as itself; a form with no model as its origin.
  std::function<std::string(std::string_view)> drawn;
  // The one in place of a species this game does not have; nothing for any other.
  std::function<std::optional<std::string>(std::string_view)> standIn;

  // The species itself, or its stand-in.
  [[nodiscard]] std::string shownOf(std::string_view species) const {
    const auto other = standIn ? standIn(species) : std::nullopt;
    return other.value_or(std::string{species});
  }
  // The species whose model it is drawn with.
  [[nodiscard]] std::string drawnOf(std::string_view species) const {
    const std::string shown = shownOf(species);
    return drawn ? drawn(shown) : shown;
  }
};

struct SpeciesModelsState {
  // The field rules' partner mover, for a partner loaded again with another species' model.
  game::field::MoverRules partnerMover;
  std::function<float(std::string_view)> speciesRadius;
  std::function<ClipStandIns(std::string_view)> speciesClips;
  // The game pack's partner clip recipes, read on the first partner that needs them; nothing when
  // the pack has none or they do not read.
  std::optional<std::optional<assets::PartnerClipBook>> partnerClipBook;
  std::function<float(std::string_view)> speciesScale;
  SpeciesLooks looks;
  MapNpcsHook mapNpcs;
  // The partner species' size (attachSpeciesScale), times the scenes' partnerScale.
  float partnerSpeciesScale = 1.0F;
  // The look the host's tamer wears, the table it reads, on first use, the look the player is
  // drawn in and the parts loadActor dresses the model it loads in (loadPlayer).
  std::function<session::TamerLook()> tamerLook;
  std::optional<std::optional<TamerLookBook>> lookBook;
  session::TamerLook shownLook;
  std::vector<const TamerLookPart*> dressing;
};

class SpeciesModels {
public:
  SpeciesModels(FieldCore& core, FieldCast& cast, PartnerFollowLook& partnerFollowLook,
                ActorPosesState& actorPosesState, PartnerSceneClipState& partnerSceneClipState,
                SpeciesModelsState& state)
      : core_(core), cast_(cast), partnerFollowLook_(partnerFollowLook),
        actorPosesState_(actorPosesState), partnerSceneClipState_(partnerSceneClipState),
        state_(state) {}
  // Draws the partner as this species (its model in the base pack, digimon/<species>/model) with
  // models/partner's animations, which are the same ids for every partner; nothing changes if it is
  // drawn so already. On a failure the partner keeps its model.
  core::Result<void> showPartnerSpecies(std::string_view species);
  // Draws the map's NPC in slot `npc` as this species, with the same animations (a wild enemy
  // that evolves in battle, and back); nothing changes if it is drawn so already.
  core::Result<void> showNpcSpecies(std::int32_t npc, std::string_view species);
  [[nodiscard]] std::string drawnSpeciesOf(std::string_view species) const {
    return state_.looks.drawnOf(species);
  }
  [[nodiscard]] SpeciesLooks& looks() const { return state_.looks; }
  // The radius of a species in the species table, 0 when unknown: it sizes the partner on the field
  // (showPartnerSpecies). Without it the field keeps the radius of field/rules.
  void attachSpeciesRadius(std::function<float(std::string_view)> radius) {
    state_.speciesRadius = std::move(radius);
  }
  void attachSpeciesClips(std::function<ClipStandIns(std::string_view)> clips) {
    state_.speciesClips = std::move(clips);
  }
  // The size a species' partner is drawn at in the field, 1 for the original's (a ruleset's species
  // patches: field_scale); its radius scales with it.
  void attachSpeciesScale(std::function<float(std::string_view)> scale) {
    state_.speciesScale = std::move(scale);
  }
  void attachMapNpcs(MapNpcsHook hook) { state_.mapNpcs = std::move(hook); }
  // Loads the host's tamer in the attached look; a look that cannot be worn draws the base tamer.
  core::Result<std::unique_ptr<FieldActor>> loadPlayer(scene::Entity entity,
                                                       const game::field::MoverRules& rules);
  // Draws the player in the attached look again when it changed; on a failure it keeps its model.
  core::Result<void> showTamerLook();
  // The model the partner is drawn with.
  [[nodiscard]] const assets::AssetId& partnerModel() const {
    return cast_.partnerActor->character.model;
  }
  // Loads a character; `otherModel` draws it with another model than its document's, with the same
  // animations. The partner (StandIn) drawn as `species` first gets the partner clips its recipe
  // makes (addPartnerClips), then the stand-ins for the rest.
  core::Result<std::unique_ptr<FieldActor>>
  loadActor(std::string_view characterId, scene::Entity entity,
            const game::field::MoverRules& rules,
            const std::optional<assets::AssetId>& otherModel = std::nullopt,
            MissingClips missingClips = MissingClips::Refuse, const ClipStandIns& standIns = {},
            std::string_view species = {});

private:
  // Makes the partner clips of the game pack's recipe for `species` in its model, if it has one
  // (animations/partner_clips.yaml; clip_synthesis.hpp), and returns the effect joints the
  // technique effects use; nothing made, logged, when the book, the donor or the recipe fails.
  std::map<std::int32_t, std::int32_t> addPartnerClips(std::string_view species,
                                                       assets::ModelData& model);
  FieldCore& core_;
  FieldCast& cast_;
  PartnerFollowLook& partnerFollowLook_;
  ActorPosesState& actorPosesState_;
  PartnerSceneClipState& partnerSceneClipState_;
  SpeciesModelsState& state_;
};

} // namespace dwe::app
