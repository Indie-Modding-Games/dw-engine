#include "play/session/DevMenuFeed.hpp"

#include <BagView.hpp>
#include <BattleAdapter.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <MapVisits.hpp>
#include <NameKeys.hpp>
#include <SessionDateJump.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string_view>

#include "Composition.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayParts.hpp"

namespace dwe::app {
namespace {

// The game text's block with the names of the disc's cups, by their number.
constexpr std::string_view CupNamesBlock = "tournament_names";

std::string cupNameKey(const session::OutlookDay& held) {
  if (held.name.empty() || held.added) {
    return held.name;
  }
  return screens::mainLabelKey(CupNamesBlock, static_cast<std::size_t>(held.index));
}

// Whether the species' own model has a walk (anim_02): a map character's copy has one, a story
// scene's has only the scene's clips.
bool walksOnItsOwn(const assets::VirtualFileSystem& files, std::string_view species) {
  const auto id = assets::AssetId::parse(assets::speciesContractId(species));
  if (!id) {
    return false;
  }
  const auto bytes = files.read(*id);
  if (!bytes) {
    return false;
  }
  const auto contract =
      core::parseYaml({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  const core::YamlNode* animations = contract ? contract->find("animations") : nullptr;
  return animations != nullptr && animations->isSequence() &&
         std::ranges::any_of(animations->items(), [](const core::YamlNode& node) {
           return node.isScalar() && node.text() == "anim_02";
         });
}

std::string mapPicture(const assets::VirtualFileSystem& files, std::string_view map) {
  const std::string picture = std::format("map/{}/background_day", map);
  const auto id = assets::AssetId::parse(picture);
  return id && files.resolve(*id) != nullptr ? "/" + picture : std::string{};
}

std::vector<DevMenuEntry> itemEntries(const assets::ItemTable& items,
                                      const screens::NameKeys& names) {
  std::vector<DevMenuEntry> entries;
  for (const assets::ItemEntry& entry : items.entries()) {
    const auto icon = screens::itemIconOf(entry).value_or(screens::ItemIconView{});
    entries.push_back({.id = entry.id,
                       .nameKey = names.item(items.handleOf(entry)),
                       .picture = icon.image,
                       .pictureRect = icon.rect,
                       .group = entry.sortingValue});
  }
  return entries;
}

} // namespace

DevMenuLists devMenuLists(const PlayParts& parts) {
  DevMenuLists lists;
  const assets::DigimonTable* table = parts.core.species.table();
  const assets::ItemTable& items = parts.core.game.systems.raising.inventory->items();
  const screens::NameKeys names{table, &items, nullptr};
  lists.items = itemEntries(items, names);
  // Every species with a model: the forms the partner can evolve into (the virus, item and event
  // forms and a ruleset's Mega step too) and the enemies' and characters', which borrow the rows
  // they lack (StatReferences::cheatReference, the species table's borrowed care).
  const std::vector<std::string> forms =
      parts.core.game.systems.raising.evolution->parts().catalog.cheatTargets();
  const auto nameKey = [&](std::string_view form) { return names.species(form); };
  if (table != nullptr) {
    lists.species = devMenuSpecies(forms, *table, nameKey, [&](std::string_view form) {
      return walksOnItsOwn(parts.core.files, form);
    });
  } else {
    for (const std::string& form : forms) {
      lists.species.push_back({.id = form, .nameKey = nameKey(form)});
    }
  }
  if (const session::MapVisits* visits = parts.core.game.systems.world.mapVisits) {
    for (const std::string& map : visits->maps()) {
      lists.maps.push_back({.id = map,
                            .nameKey = parts.core.scene->queries().nameKeyOf(map),
                            .picture = mapPicture(parts.core.files, map)});
    }
  }
  return lists;
}

void DevMenuFeed::update() {
  DevMenuScreen& menu = parts_.menus.devMenu;
  if (!menu.isOpen()) {
    cupsFor_.clear();
    return;
  }
  session::GameSession& session = *parts_.core.game.session;
  if (!session.playing()) {
    return;
  }
  const bool ran = menu.takeLines();
  lookAtCups(session, ran);
  menu.show(facts());
  if (ran) {
    menu.answer();
  }
}

DevMenuFacts DevMenuFeed::facts() {
  session::GameSession& session = *parts_.core.game.session;
  return {.time = session.clock().time(),
          .daysPerYear = session.clock().rules().daysPerYear,
          .clockSpeed = session.clock().speed(),
          .canJump = session::canJumpToDate(session),
          .money = parts_.core.game.systems.raising.inventory->inventory().money(),
          .map = parts_.core.scene->field().terrain().mapId(),
          .partner = session.care().partnerView(),
          .days = cups_};
}

void DevMenuFeed::lookAtCups(session::GameSession& session, bool again) {
  const std::string& species = session.partner().state().species;
  if (!again && species == cupsFor_) {
    return;
  }
  cupsFor_ = species;
  const auto& systems = parts_.core.game.systems;
  if (!outlook_ && systems.raising.tournament != nullptr) {
    outlook_.emplace(session::TournamentAdapterDesc{.files = &parts_.core.files,
                                                    .story = systems.world.story,
                                                    .battle = systems.raising.battle},
                     systems.raising.tournament->tables());
  }
  cups_.clear();
  if (!outlook_) {
    return;
  }
  const auto cycle = outlook_->days(session);
  const auto year = static_cast<std::size_t>(session.clock().rules().daysPerYear);
  for (std::size_t day = 0; day < year && !cycle.empty(); ++day) {
    const session::OutlookDay& held = cycle[day % cycle.size()];
    cups_.push_back({.cup = cupNameKey(held), .open = held.enterable});
  }
}

} // namespace dwe::app
