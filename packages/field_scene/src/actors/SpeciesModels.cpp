#include "actors/SpeciesModels.hpp"

#include <AnimationClipSampling.hpp>
#include <AnimationClipSynthesis.hpp>
#include <AnimationPlayer.hpp>
#include <AssetId.hpp>
#include <AssetsPartnerClips.hpp>
#include <BattleClips.hpp>
#include <CharacterModel.hpp>
#include <ChibiStyle.hpp>
#include <ClipMotion.hpp>
#include <ContentId.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldActor.hpp>
#include <FieldNpcs.hpp>
#include <FieldRules.hpp>
#include <FieldSceneMessages.hpp>
#include <ModelData.hpp>
#include <PartnerClipFallbacks.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "actors/ActorPoses.hpp"
#include "actors/FieldCast.hpp"
#include "actors/PartnerFollowLook.hpp"
#include "actors/PartnerSceneClip.hpp"
#include "actors/SpriteStandIns.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// Dresses the loaded tamer in the look's parts; a part that cannot be worn leaves the rest on.
void dressTamer(assets::ModelData& model, const std::vector<const TamerLookPart*>& parts,
                const assets::VirtualFileSystem& files) {
  if (parts.empty()) {
    return;
  }
  const auto dressed = dressModel(model, parts, [&files](std::string_view part) {
    auto partId = assets::AssetId::parse(part);
    if (!partId) {
      return core::Result<assets::ModelData>{std::unexpected{partId.error()}};
    }
    return assets::loadModel(files, *partId);
  });
  if (!dressed) {
    core::logWarning("field: {}; the tamer wears the rest of the look", dressed.error().message);
  }
}

// The parts the look wears, from the table read on first use.
std::vector<const TamerLookPart*> lookParts(SpeciesModelsState& state,
                                            const assets::VirtualFileSystem& files,
                                            const session::TamerLook& look) {
  if (look.empty()) {
    return {};
  }
  if (!state.lookBook) {
    auto book = loadTamerLooks(files);
    if (!book) {
      core::logWarning("field: {}; the tamer wears the base look", book.error().message);
    }
    state.lookBook = book ? std::move(*book) : std::nullopt;
  }
  return *state.lookBook ? wornParts(**state.lookBook, look) : std::vector<const TamerLookPart*>{};
}

// A species' model is digimon/<species>/model (dwx: digimonSlug), digimon/<pack>/<name>/model for a
// species a pack adds (assets::ContentId::assetPath).
constexpr std::string_view SpeciesModelFolder = "digimon/";
constexpr std::string_view SpeciesModelName = "/model";

// A species a pack or the player adds, whose model has only the clips its contract asks for.
bool addedSpecies(std::string_view species) {
  const auto id = assets::ContentId::parse(species);
  return id && id->isNamespaced();
}

// The clips the model still lacks, each a copy of the nearest it has: the scene clips for an added
// species, then the field's.
void addNearestClips(const assets::CharacterModel& character, assets::ModelData& model,
                     bool added) {
  std::vector<std::uint32_t> standIns;
  if (added) {
    standIns = addSceneClipStandIns(model);
    for (const std::uint32_t clip : standIns) {
      core::logDebug("field: {} has no clip {}: the partner plays {} instead",
                     character.model.str(), clip, model.findClip(clip)->name);
    }
  }
  const auto fallbacks = partnerClipFallbacks(
      character, [&](std::uint32_t clip) { return model.findClip(clip) != nullptr; });
  for (const std::uint32_t clip : assets::addClipStandIns(model, fallbacks)) {
    core::logDebug("field: {} has no clip {}: the partner plays {} instead", character.model.str(),
                   clip, fallbacks.at(clip));
    standIns.push_back(clip);
  }
  if (added) {
    markStandInSounds(model, standIns);
  }
}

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
    core_.field->actors().spacing().setPartnerRadius(state_.speciesRadius(drawn) *
                                                     state_.partnerSpeciesScale);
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
  core_.field->actors().partner().setClips(battleClipsOf(*cast_.partnerActor->model));
  core_.field->actors().partner().cues().setMood(partnerFollowLook_.partnerMood());
  return {};
}

core::Result<void> SpeciesModels::showNpcSpecies(std::int32_t npc, std::string_view species) {
  const std::optional<scene::Entity> entity =
      npc >= 0 ? core_.field->npcs().roster().entityAt(static_cast<std::size_t>(npc))
               : std::nullopt;
  const auto found = entity ? std::ranges::find(cast_.npcActors, *entity, &FieldActor::entity)
                            : cast_.npcActors.end();
  if (found == cast_.npcActors.end()) {
    return core::fail(core::formatMessage(messages::NoNpcActor, npc));
  }
  const std::string drawn = drawnSpeciesOf(species);
  auto model = assets::AssetId::parse(speciesModelOf(drawn));
  if (!model) {
    return std::unexpected{model.error()};
  }
  if (model->str() == (*found)->character.model.str()) {
    return {};
  }
  const game::field::NpcRules& rules = core_.field->rules().npc;
  auto actor = loadActor(NpcCharacter, *entity,
                         {.model = model->str(),
                          .radius = 0.0F,
                          .walkSpeed = rules.walkSpeed,
                          .runSpeed = rules.runSpeed,
                          .turnSpeed = rules.turnSpeed},
                         *model, MissingClips::Drop);
  if (!actor) {
    return std::unexpected{actor.error()};
  }
  auto& registry = core_.world.registry();
  if (auto* ref = registry.try_get<scene::ModelRef>(*entity); ref != nullptr) {
    ref->asset = model->str();
  }
  registry.emplace_or_replace<game::field::CharacterClipMotions>(
      *entity, std::make_shared<const assets::ClipMotions>(battleClipsOf(*(*actor)->model)));
  core_.models->remove((*found)->handle);
  *found = std::move(*actor);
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
  dressTamer(*model, state_.dressing, *core_.files);
  for (const std::uint32_t clip : assets::addClipStandIns(*model, standIns)) {
    core::logDebug("field: {} plays clip {} as {}", character->model.str(), clip,
                   standIns.at(clip));
  }
  if (missingClips == MissingClips::StandIn) {
    addNearestClips(*character, *model, addedSpecies(species));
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
  actor->chibiOptOut = optsOutOfChibi(actorPosesState_.chibiStyle, actor->character.model);
  actor->chibi = chibiRigOf(actor->character.model, *actor->model, actorPosesState_.chibiStyle,
                            actor->originalModel);
  actor->effectJoints = std::move(effectJoints);
  return actor;
}

core::Result<std::unique_ptr<FieldActor>>
SpeciesModels::loadPlayer(scene::Entity entity, const game::field::MoverRules& rules) {
  const session::TamerLook look = state_.tamerLook ? state_.tamerLook() : session::TamerLook{};
  state_.dressing = lookParts(state_, *core_.files, look);
  std::optional<assets::AssetId> body;
  if (const std::optional<std::string> model = lookModel(state_.dressing)) {
    if (auto parsed = assets::AssetId::parse(*model)) {
      body = *parsed;
    } else {
      core::logWarning("field: look model {}: {}", *model, parsed.error().message);
    }
  }
  auto actor = loadActor(PlayerCharacter, entity, rules, body);
  if (!actor && (body || !state_.dressing.empty())) {
    core::logWarning("field: the look does not load ({}); the tamer wears the base look",
                     actor.error().message);
    state_.dressing.clear();
    actor = loadActor(PlayerCharacter, entity, rules);
  }
  state_.dressing.clear();
  state_.shownLook = actor ? look : session::TamerLook{};
  return actor;
}

core::Result<void> SpeciesModels::showTamerLook() {
  const session::TamerLook look = state_.tamerLook ? state_.tamerLook() : session::TamerLook{};
  if (cast_.playerActor == nullptr || look == state_.shownLook) {
    return {};
  }
  const scene::Entity entity = cast_.playerActor->entity;
  auto player = loadPlayer(entity, core_.field->rules().player);
  if (!player) {
    return std::unexpected{player.error()};
  }
  core_.models->remove(cast_.playerActor->handle);
  cast_.playerActor = std::move(*player);
  core_.world.registry().emplace_or_replace<game::field::CharacterClipMotions>(
      entity,
      std::make_shared<const assets::ClipMotions>(battleClipsOf(*cast_.playerActor->model)));
  return {};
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
