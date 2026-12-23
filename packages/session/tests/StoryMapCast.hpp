#pragma once

#include <FieldNpcs.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SceneWorld.hpp>
#include <StoryAdapter.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <utility>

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
