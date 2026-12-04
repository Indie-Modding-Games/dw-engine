#include "field/actors/SpeciesModels.hpp"

#include <dwe/animation/animation_player.hpp>
#include <dwe/animation/clip_sampling.hpp>
#include <dwe/animation/clip_synthesis.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/character_model.hpp>
#include <dwe/assets/content_id.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/partner_clips.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/scene/world.hpp>

#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "battle_motion.hpp"
#include "chibi_style.hpp"
#include "core/ui/Messages.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/PartnerFollowLook.hpp"
#include "field/actors/PartnerSceneClip.hpp"
#include "field/actors/SpriteStandIns.hpp"
#include "field/scene/FieldCore.hpp"
#include "partner_clip_fallbacks.hpp"

namespace dwe::app {

namespace {

// A species' model is digimon/<species>/model (dwx: digimonSlug), digimon/<pack>/<name>/model for a
// species a pack adds (assets::ContentId::assetPath).
constexpr std::string_view SpeciesModelFolder = "digimon/";
constexpr std::string_view SpeciesModelName = "/model";

} // namespace

std::string speciesModelOf(std::string_view species) {
  std::string id{SpeciesModelFolder};
  id.append(assets::contentAssetPath(species)).append(SpeciesModelName);
  return id;
}

core::Result<void> SpeciesModels::showPartnerSpecies(std::string_view species) {
  const std::string drawn = drawnSpeciesOf(species);
  // map.c and partner.c size the partner by its species' radius in the species table.
  state_.partnerSpeciesScale = state_.speciesScale ? state_.speciesScale(drawn) : 1.0F;
  if (state_.speciesRadius) {
    core_.field->setPartnerRadius(state_.speciesRadius(drawn) * state_.partnerSpeciesScale);
  }
  auto model = assets::AssetId::parse(speciesModelOf(drawn));
  if (!model) {
    return std::unexpected{model.error()};
  }
  if (model->str() == partnerModel().str()) {
    return {};
  }
  if (drawn != species) {
    core::logWarning("{}", core::formatMessage(messages::PartnerDrawnAs, species, drawn));
  }
  const ClipStandIns standIns = state_.speciesClips ? state_.speciesClips(drawn) : ClipStandIns{};
  auto partner = loadActor(PartnerCharacter, cast_.partnerActor->entity, state_.partnerMover,
                           *model, MissingClips::StandIn, standIns, drawn);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  core_.models->remove(cast_.partnerActor->handle);
  cast_.partnerActor = std::move(*partner);
  partnerSceneClipState_.partnerClipStarted = false;
  core_.field->setPartnerClips(battleClipsOf(*cast_.partnerActor->model));
  core_.field->setPartnerMood(partnerFollowLook_.partnerMood());
  return {};
}

core::Result<std::unique_ptr<FieldActor>> SpeciesModels::loadActor(
    std::string_view characterId, scene::Entity entity, const game::field::MoverRules& rules,
    const std::optional<assets::AssetId>& otherModel, MissingClips missingClips,
    const ClipStandIns& standIns, std::string_view species) {
  const auto id = assets::AssetId::parse(characterId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto character = assets::loadCharacterModel(*core_.files, *id);
  if (!character) {
    return core::fail(std::format("{}: {}", characterId, character.error().message));
  }
  if (otherModel) {
    character->model = *otherModel;
  } else if (character->model.str() != rules.model) {
    core::logWarning("field: {} draws {}, but field/rules moves it as {}", characterId,
                     character->model.str(), rules.model);
  }
  auto model = assets::loadModel(*core_.files, character->model);
  if (!model) {
    return core::fail(std::format("{}: {}", character->model.str(), model.error().message));
  }
  std::map<std::int32_t, std::int32_t> effectJoints;
  if (missingClips == MissingClips::StandIn && !species.empty()) {
    effectJoints = addPartnerClips(species, *model);
  }
  for (const std::uint32_t clip : assets::addClipStandIns(*model, standIns)) {
    core::logDebug("field: {} plays clip {} as {}", character->model.str(), clip,
                   standIns.at(clip));
  }
  if (missingClips == MissingClips::StandIn) {
    const auto fallbacks = partnerClipFallbacks(
        *character, [&](std::uint32_t clip) { return model->findClip(clip) != nullptr; });
    for (const std::uint32_t clip : assets::addClipStandIns(*model, fallbacks)) {
      core::logDebug("field: {} has no clip {}: the partner plays {} instead",
                     character->model.str(), clip, fallbacks.at(clip));
    }
  }
  for (const std::string& fix : animation::repairClipTiming(*model)) {
    core::logWarning("field: {}: {}", character->model.str(), fix);
  }
  if (missingClips == MissingClips::Drop) {
    for (const std::string& animation : assets::dropMissingClips(*character, *model)) {
      core::logDebug("[port:field] {} has no clip for '{}': drawn without it",
                     character->model.str(), animation);
    }
  } else if (auto checked = assets::checkCharacterModel(*character, *model); !checked) {
    return core::fail(std::format("{}: {}", characterId, checked.error().message));
  }
  auto handle = core_.models->add(*model);
  if (!handle) {
    return std::unexpected{handle.error()};
  }
  const assets::AssetSource* source = core_.files->resolve(character->model);
  core::logInfo("field: {} is {} from pack {}", characterId, character->model.str(),
                source != nullptr ? source->packId : "?");
  auto actor = std::make_unique<FieldActor>(FieldActor{
      .character = std::move(*character),
      .model = std::make_unique<assets::ModelData>(std::move(*model)),
      .handle = *handle,
      .player = nullptr,
      .entity = entity,
      .walkSpeed = rules.walkSpeed,
      .runSpeed = rules.runSpeed,
      .motion = std::nullopt,
      .motionClip = std::nullopt,
      .scriptedClip = std::nullopt,
      .heldClip = std::nullopt,
      .fighter = std::nullopt,
      .fighterSlot = std::nullopt,
  });
  actor->player = std::make_unique<animation::AnimationPlayer>(*actor->model);
  actor->originalModel = isOriginalModel(*core_.files, actor->character.model);
  actor->chibi = chibiRigOf(actor->character.model, *actor->model, actorPosesState_.chibiStyle,
                            actor->originalModel);
  actor->effectJoints = std::move(effectJoints);
  return actor;
}

std::map<std::int32_t, std::int32_t> SpeciesModels::addPartnerClips(std::string_view species,
                                                                    assets::ModelData& model) {
  if (!state_.partnerClipBook) {
    const auto bookId = assets::AssetId::parse(assets::PartnerClipBookAsset);
    auto book = bookId ? assets::loadPartnerClipBook(*core_.files, *bookId)
                       : core::Result<assets::PartnerClipBook>{std::unexpected{bookId.error()}};
    if (!book) {
      core::logWarning("field: no partner clip recipes: {}", book.error().message);
      state_.partnerClipBook.emplace(std::nullopt);
    } else {
      state_.partnerClipBook.emplace(std::move(*book));
    }
  }
  const assets::PartnerClipBook* book =
      state_.partnerClipBook->has_value() ? &**state_.partnerClipBook : nullptr;
  const assets::PartnerClipRecipe* recipe = book != nullptr ? book->find(species) : nullptr;
  if (recipe == nullptr) {
    return {};
  }
  auto donor = animation::partnerDonor(
      *book, *recipe, [&](std::string_view id) -> core::Result<assets::ModelData> {
        const auto asset = assets::AssetId::parse(speciesModelOf(id));
        if (!asset) {
          return std::unexpected{asset.error()};
        }
        return assets::loadModel(*core_.files, *asset);
      });
  if (!donor) {
    core::logWarning("field: {} gets no partner clips: donor {}: {}", species, recipe->donor,
                     donor.error().message);
    return {};
  }
  auto made = animation::addPartnerClips(model, *donor, *book, *recipe);
  if (!made) {
    core::logWarning("field: {} gets no partner clips from {}: {}", species, recipe->donor,
                     made.error().message);
    return {};
  }
  std::string unmade;
  for (const std::uint32_t clip : made->unmade) {
    unmade += std::format(" {}", clip);
  }
  core::logInfo("field: {} gets {} partner clips from {} ({}); not made:{}", species,
                made->made.size(), recipe->donor,
                recipe->mode == assets::PartnerClipMode::Retarget ? "moved" : "made",
                unmade.empty() ? std::string{" none"} : unmade);
  return std::move(made->effectJoints);
}

} // namespace dwe::app
