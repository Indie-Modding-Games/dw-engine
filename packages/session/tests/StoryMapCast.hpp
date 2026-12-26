#pragma once

#include <FieldNpcs.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SceneWorld.hpp>
#include <StoryAdapter.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "session_fixture.hpp"

namespace story_stages {

// The characters of the maps a story test enters, from the content's own map records: the story
// puts them on the map, as it does on the game's field. A game that enters no map this way has no
// field. It must outlive the story's session.
class StoryMapCast {
public:
  StoryMapCast(const dwe::assets::VirtualFileSystem& files, dwe::session::StoryAdapter& story)
      : files_{&files}, story_{&story} {}

  // The records the head of `map` can spawn, before it runs.
  void enter(std::int32_t map) {
    if (field_ == nullptr) {
      field_ = std::make_unique<Field>(*files_);
      story_->npcs().attachNpcs(&field_->npcs);
    }
    follow(map);
  }

  // The same for a map the story itself goes to, once a map was entered.
  void follow(std::int32_t map) {
    if (field_ == nullptr) {
      return;
    }
    const dwe::assets::MapEntry* entry = field_->table.findByOriginalIndex(map);
    REQUIRE_MESSAGE(entry != nullptr, "map ", map);
    const auto document = dwe::assets::loadMapDocument(*files_, entry->id);
    REQUIRE_MESSAGE(document.has_value(), dwe::session::testing::errorOf(document));
    field_->npcs.enterMap(document->npcs);
  }

  // A battle sends every character off the map, after `bosses` (script ids) were put on it. The
  // bosses' entities, ascending.
  std::vector<std::int64_t> sendOff(std::span<const std::int32_t> bosses) {
    dwe::game::field::FieldNpcs& npcs = field_->npcs;
    std::vector<std::int64_t> entities;
    for (std::size_t slot = 0; const auto* record = npcs.roster().record(slot); ++slot) {
      // Two records can share a script id: the map shows one of them.
      if (std::ranges::contains(bosses, record->scriptId) && !present(record->scriptId)) {
        REQUIRE(story_->npcs().spawnNpc(record->typeId, static_cast<std::int64_t>(slot), false));
      }
    }
    for (const std::int32_t boss : bosses) {
      const std::optional<std::int64_t> entity = story_->npcs().npcEntity(boss);
      REQUIRE_MESSAGE(entity.has_value(), "boss ", boss);
      entities.push_back(*entity);
    }
    for (std::size_t slot = 0; npcs.roster().record(slot) != nullptr; ++slot) {
      static_cast<void>(npcs.absences().takeOffUntilReload(slot));
    }
    REQUIRE(npcs.roster().all().empty());
    std::ranges::sort(entities);
    return entities;
  }

  // The player beats these entities: the battle takes off the ones its section has not.
  void beat(std::span<const std::int64_t> entities) {
    for (const std::int64_t entity : entities) {
      const std::size_t slot =
          static_cast<std::size_t>(entity) - dwe::game::field::FirstNpcInstance;
      static_cast<void>(
          field_->npcs.absences().takeOffUntilReload(slot, dwe::game::field::NpcAbsence::Beaten));
    }
  }

  // The story speaks to a character: true when that put it back on the map.
  bool bringBack(std::int32_t scriptId) { return field_->npcs.absences().bringBack(scriptId); }

  [[nodiscard]] bool present(std::int32_t scriptId) const {
    return field_ != nullptr && field_->npcs.roster().entityOf(scriptId).has_value();
  }

private:
  struct Field {
    explicit Field(const dwe::assets::VirtualFileSystem& files)
        : rules{read(dwe::game::field::loadFieldRules(files))},
          table{read(dwe::assets::loadMapTable(files))},
          npcs{world, rules.npc, rules.transition.frameSeconds} {}

    dwe::game::field::FieldRules rules;
    dwe::assets::MapTable table;
    dwe::scene::World world;
    dwe::game::field::FieldNpcs npcs;
  };

  template <typename Value>
  static Value read(std::expected<Value, dwe::core::Error> result) {
    REQUIRE_MESSAGE(result.has_value(), dwe::session::testing::errorOf(result));
    return std::move(*result);
  }

  const dwe::assets::VirtualFileSystem* files_;
  dwe::session::StoryAdapter* story_;
  std::unique_ptr<Field> field_;
};

} // namespace story_stages
