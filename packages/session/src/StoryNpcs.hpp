#pragma once

#include <DigimonTable.hpp>
#include <FieldNpcs.hpp>
#include <NpcOrders.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace dwe::session {

// The story API names of the NPC orders (story_lua.hpp: story_api), published by
// StoryLuaHost::publishNpcApi.
namespace story_api {
inline constexpr std::string_view LoadSpeciesModel = "load_species_model";
inline constexpr std::string_view SpawnNpc = "spawn_npc";
inline constexpr std::string_view UnloadEntity = "unload_entity";
inline constexpr std::string_view SetAutotalk = "set_autotalk";
inline constexpr std::string_view UnloadSpeciesModel = "unload_species_model";
// The extended dialect's twins (packages/formats: ScriptDialect::Extended), the same orders.
inline constexpr std::string_view LoadSpeciesModelWide = "load_species_model_wide";
inline constexpr std::string_view SpawnNpcWide = "spawn_npc_wide";
inline constexpr std::string_view UnloadSpeciesModelWide = "unload_species_model_wide";

inline constexpr std::array NpcPublished{
    LoadSpeciesModel,     SpawnNpc,     UnloadEntity,          SetAutotalk, UnloadSpeciesModel,
    LoadSpeciesModelWide, SpawnNpcWide, UnloadSpeciesModelWide};
} // namespace story_api

// The story's NPC orders on the field's NPCs (packages/game/field npcs.hpp). Without a field
// attached the orders do nothing and say so in the log; the app attaches the field it plays.
class StoryNpcs final : public game::story::NpcPort {
public:
  StoryNpcs() = default;

  // The field's NPCs, and the species table their size comes from (read live: the owner may read it
  // again); both must outlive the attachment (nullptr detaches).
  void attach(game::field::FieldNpcs* npcs, const std::optional<assets::DigimonTable>* species) {
    npcs_ = npcs;
    species_ = species;
  }

  void loadSpeciesModel(std::string_view species) override;
  void unloadSpeciesModel(std::string_view species) override;
  bool spawnNpc(std::int64_t species, std::int64_t slot, bool autotalk) override;
  bool unloadNpc(std::int64_t scriptId) override;
  bool setAutotalk(std::int64_t scriptId, bool autotalk) override;
  bool holdNpc(std::int64_t scriptId, bool held) override;
  void holdAllNpcs(bool held) override;

  bool bringBack(std::int64_t scriptId) override;
  // The same for a fighter the story picks (NpcAbsences::bringBackToFight).
  bool bringBackToFight(std::int64_t scriptId);

  // The field's NPCs, or nullptr while none is attached.
  [[nodiscard]] const game::field::FieldNpcs* field() const { return npcs_; }

private:
  game::field::FieldNpcs* npcs_ = nullptr;
  const std::optional<assets::DigimonTable>* species_ = nullptr;
  // The models the scripts asked for (LOADED_DIGIMON_MODELS); the app loads a model when an NPC
  // of its species appears, so this is only what the log reports.
  std::multiset<std::string, std::less<>> loadedModels_;
};

} // namespace dwe::session
