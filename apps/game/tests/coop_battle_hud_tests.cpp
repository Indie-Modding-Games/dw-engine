// A guest's battle HUD over real links (coop-combat.md §7.1).

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/battle/text_keys.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/GuestBattleCommands.hpp"
#include "coop/battles/GuestBattleDocument.hpp"
#include "packages/game/battle/tests/fixture.hpp"
#include "packages/game/coop/tests/support/coop_room.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "routes/RouteRun.hpp"

namespace coop = dwe::game::coop;
using dwe::game::battle::Battle;
using dwe::game::battle::BattleSetup;
using dwe::game::battle::BattleSystemId;
using dwe::game::battle::FighterId;
using dwe::screens::BattleView;
using dwe::screens::NameKeys;

namespace {

constexpr coop::PlayerId Guest = 1;

dwe::assets::DigimonTable speciesTable() {
  dwe::assets::DigimonTable table;
  for (const auto& [id, index] :
       std::vector<std::pair<std::string, std::int32_t>>{{"hero", 3}, {"foe", 12}, {"buddy", 5}}) {
    dwe::assets::DigimonRow row;
    row.id = id;
    row.index = index;
    table.digimon.push_back(row);
  }
  return table;
}

Battle allyBattle(BattleSystemId system) {
  using namespace battle_test;
  BattleSetup setup =
      duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot", "", "big_finish"});
  setup.system = system;
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(800, 300), {"punch", "shot", "", "big_finish"},
                              {.x = 300, .z = 0}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = Guest});
  return startBattle(std::move(setup), 9);
}

coop::BattleBegin beginOf(const Battle& battle) {
  std::vector<std::string> species;
  for (const auto& fighter : battle.state().fighters) {
    species.push_back(fighter.combatant.species);
  }
  return {.battle = 1,
          .starter = coop::HostPlayerId,
          .ask = 0,
          .mapId = "m",
          .enemyNpcs = {5},
          .species = std::move(species),
          .fixedFight = false,
          .allies = {Guest},
          .folder = battle.system() == BattleSystemId::Folder,
          .moves = dwe::app::coopBattleMovesOf(battle)};
}

template <typename T>
std::optional<T> receiveOf(coop::CoopLink& link) {
  while (auto message = link.receive()) {
    if (auto* found = std::get_if<T>(&*message)) {
      return std::move(*found);
    }
  }
  return std::nullopt;
}

struct GuestSide {
  coop::test::CoopRoom room{{.guests = 1}};
  coop::BattleMirror mirror{Guest};
  std::uint32_t frames = 0;

  GuestSide() { REQUIRE(room.connect()); }

  void begin(const coop::BattleBegin& begin) {
    REQUIRE(room.host(Guest).send(coop::Message{begin}));
    room.pump();
    const auto received = receiveOf<coop::BattleBegin>(room.guest(Guest));
    REQUIRE(received);
    mirror.receive(*received);
  }

  BattleView see(const Battle& battle, FighterId own, const NameKeys& names,
                 std::optional<std::size_t> throwTarget = std::nullopt,
                 const std::function<void(coop::BattleFrame&)>& edit = {}) {
    coop::BattleFrame frame = dwe::app::coopBattleFrameOf(battle, own);
    if (edit) {
      edit(frame);
    }
    frame.battle = mirror.running()->battle;
    frame.frame = ++frames;
    frame.phase = coop::BattlePhase::Fight;
    REQUIRE(room.host(Guest).send(coop::Message{frame}));
    room.pump();
    const auto received = receiveOf<coop::BattleFrame>(room.guest(Guest));
    REQUIRE(received);
    mirror.receive(*received);
    REQUIRE(mirror.frame());
    return dwe::app::coopBattleViewOf({.begin = &*mirror.running(),
                                       .frame = &*mirror.frame(),
                                       .fighters = mirror.frame()->fighters,
                                       .role = *mirror.role(),
                                       .self = Guest,
                                       .partner = nullptr,
                                       .moves = nullptr,
                                       .bagOpen = false,
                                       .throwTarget = throwTarget},
                                      names);
  }
};

struct BattleUi {
  dwe::assets::MemoryFileSystem memory;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
  std::unique_ptr<dwe::localization::Catalog> texts;
  std::unique_ptr<dwe::ui::Ui> ui;
  dwe::input::InputState input{dwe::input::defaultActionMap()};

  BattleUi() {
    const std::filesystem::path pack{DWE_GAME_PACK};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{pack}) {
      if (entry.is_regular_file()) {
        std::ifstream stream{entry.path(), std::ios::binary};
        memory.addFile(
            std::filesystem::path{"packs/game"} / entry.path().lexically_relative(pack),
            std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}});
      }
    }
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    const auto location = [this](std::string_view root) {
      return dwe::assets::PackLocation{.fileSystem = &memory,
                                       .root = std::string{root},
                                       .origin = dwe::assets::PackOrigin::Engine};
    };
    const std::array locations{location("packs/base"), location("packs/game")};
    auto mounted = dwe::assets::VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*mounted));
    auto catalog = dwe::localization::Catalog::load(*files, "en");
    REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
    texts = std::make_unique<dwe::localization::Catalog>(std::move(*catalog));
    auto created = dwe::ui::Ui::create(dwe::ui::UiDesc{.files = files.get(),
                                                       .texts = texts.get(),
                                                       .width = 1280,
                                                       .height = 720,
                                                       .clock = {},
                                                       .scripts = {},
                                                       .cursor = {}});
    REQUIRE_MESSAGE(created.has_value(), created.error().message);
    ui = std::move(*created);
    for (const std::string_view name : {dwe::app::BattleDocument, dwe::app::PartnerMenuDocument}) {
      auto asset = dwe::assets::AssetId::parse("ui/" + std::string{name} + "/document");
      REQUIRE_MESSAGE(asset.has_value(), asset.error().message);
      auto loaded = ui->loadDocument(name, *asset);
      REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    }
  }

  void frames(int count) {
    for (int frame = 0; frame < count; ++frame) {
      ui->tick(input, 1.0 / 60.0);
      ui->update();
      input.endTick();
    }
  }

  // The guest's HUD as GuestBattleHud::publish shows it.
  void showHud(const BattleView& view) {
    dwe::screens::publish(*ui, dwe::screens::settingsOf(view), dwe::screens::BattleRevisionSetting);
    ui->setSetting(dwe::app::BattlePhaseSetting, std::string{dwe::app::FightPhase});
    if (!ui->isVisible(dwe::app::BattleDocument)) {
      ui->setSetting(dwe::app::BattleActiveSetting, true);
      ui->show(dwe::app::BattleDocument, true);
    }
  }
};

dwe::screens::ScreenSettings bagOfMeat(std::int32_t count) {
  dwe::screens::BagView bag;
  bag.slots.push_back({.empty = false,
                       .item = "meat",
                       .nameKey = "meat",
                       .descriptionKey = "meat",
                       .descriptionSpeciesKey = {},
                       .count = count,
                       .dimmed = false,
                       .usable = true,
                       .discardable = false,
                       .itemColor = 1,
                       .icon = {},
                       .iconRect = {},
                       .favorite = false});
  return dwe::screens::settingsOf(bag);
}

void checkSameOrders(const BattleView& guest, const BattleView& host) {
  REQUIRE(guest.allies.size() == host.allies.size());
  for (std::size_t row = 0; row < host.allies.size(); ++row) {
    CHECK(guest.allies[row].orderKey == host.allies[row].orderKey);
  }
}

void checkSameGauge(const BattleView& guest, const BattleView& host) {
  CHECK(host.finisher.goal > 0);
  CHECK(guest.finisher.progress == host.finisher.progress);
  CHECK(guest.finisher.goal == host.finisher.goal);
  CHECK(guest.finisher.ready == host.finisher.ready);
}

} // namespace

TEST_CASE("a guest's battle HUD names the partners' orders and fills its finisher gauge") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  static_cast<void>(battle.command(dwe::game::battle::Command::Technique2));
  for (int step = 0; step < 90; ++step) {
    battle.step();
  }
  GuestSide guest;
  guest.begin(beginOf(battle));
  const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  const BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.allies.size() == 1);
  CHECK_FALSE(host.allies.front().orderKey.empty());
  checkSameOrders(seen, host);
  checkSameGauge(seen, host);
  CHECK_FALSE(seen.folder.has_value());
}

TEST_CASE("a guest's battle HUD shows its partner's Folder plate as the host reads it") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Folder);
  const FighterId ally = battle.state().allies.front().id;
  REQUIRE(battle.order(1, 1, ally));
  REQUIRE(battle.order(0, 1, ally));
  REQUIRE(battle.order(1, 1, ally));
  REQUIRE(battle.order(0, 1));
  for (int step = 0; step < 12; ++step) {
    battle.step();
  }
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.folder.has_value());
  CHECK(!host.folder->moveKey.empty());
  CHECK_FALSE(host.folder->queue.empty());
  CHECK(seen.folder == host.folder);
  const dwe::screens::ScreenSettings settings = dwe::screens::settingsOf(seen);
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    const auto* on = std::get_if<bool>(&setting.value);
    return setting.name == dwe::screens::FolderActiveSetting && on != nullptr && *on;
  }));
  REQUIRE(seen.fighters.size() == host.fighters.size());
  for (std::size_t index = 0; index < host.fighters.size(); ++index) {
    CHECK(seen.fighters[index].targeted == host.fighters[index].targeted);
    CHECK(seen.fighters[index].queued == host.fighters[index].queued);
  }
  checkSameOrders(seen, host);
  checkSameGauge(seen, host);

  REQUIRE(battle.cancelOrders(ally));
  REQUIRE(battle.setStance(dwe::game::battle::Stance::Guard));
  host = dwe::screens::battleViewOf(battle, names, ally);
  seen = guest.see(battle, ally, names);
  CHECK_FALSE(host.folder->noticeKey.empty());
  CHECK(seen.folder == host.folder);
  checkSameOrders(seen, host);
}

TEST_CASE("a guest's battle HUD shows each foe's HP bar only when the host's shows it") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  const auto checkSameBars = [&] {
    const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
    const BattleView seen = guest.see(battle, ally, names);
    REQUIRE(seen.fighters.size() == host.fighters.size());
    for (std::size_t index = 0; index < host.fighters.size(); ++index) {
      CHECK(seen.fighters[index].hpBarShown == host.fighters[index].hpBarShown);
    }
    return host.fighters.back().hpBarShown;
  };
  CHECK_FALSE(checkSameBars());
  bool hit = false;
  while (!battle.finished() && battle.state().frame < 20000 && !hit) {
    const dwe::game::battle::BattleEvents& events = battle.step();
    hit = std::ranges::any_of(events, [](const dwe::game::battle::BattleEvent& event) {
      return event.kind == dwe::game::battle::EventKind::AttackHit && event.fighter == 1;
    });
  }
  REQUIRE(hit);
  CHECK(checkSameBars());
}

TEST_CASE("a guest picks the partner its items fly to, and its throw names it to the host") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  const coop::BattleBegin& begin = *guest.mirror.running();
  const coop::BattleRole role = *guest.mirror.role();
  REQUIRE(role == coop::BattleRole::Ally);

  // Its own partner first (none picked), then the host's, around both ways.
  const std::optional<std::size_t> host =
      dwe::app::coopNextThrowTarget(begin, role, Guest, std::nullopt, 1);
  CHECK(host == std::optional<std::size_t>{dwe::game::battle::PartnerId});
  CHECK_FALSE(dwe::app::coopNextThrowTarget(begin, role, Guest, host, 1).has_value());
  CHECK(dwe::app::coopNextThrowTarget(begin, role, Guest, std::nullopt, -1) == host);

  BattleView seen = guest.see(battle, ally, names, host);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().throwTarget);
  seen = guest.see(battle, ally, names);
  CHECK_FALSE(seen.allies.front().throwTarget);
  const dwe::screens::ScreenSettings settings =
      dwe::screens::settingsOf(guest.see(battle, ally, names, host));
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    const auto* on = std::get_if<bool>(&setting.value);
    return setting.name == "battle.ally.0.throw_target" && on != nullptr && *on;
  }));

  const auto thrown = guest.mirror.action(coop::BattleActionKind::ThrowItem,
                                          static_cast<std::int32_t>(*host) + 1, "meat");
  REQUIRE(thrown);
  REQUIRE(guest.room.guest(Guest).send(coop::Message{*thrown}));
  guest.room.pump();
  const auto taken = receiveOf<coop::BattleAction>(guest.room.host(Guest));
  REQUIRE(taken);
  CHECK(taken->value == static_cast<std::int32_t>(dwe::game::battle::PartnerId) + 1);
}

TEST_CASE("a guest's bag opens over its battle HUD with the focus, as the host's does") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  BattleView hud = guest.see(battle, ally, names);
  screen.showHud(hud);
  screen.frames(3);
  REQUIRE_FALSE(screen.ui->focusedElementId(dwe::app::BattleDocument).empty());

  hud.bagOpen = true;
  dwe::app::showCoopHudBag(*screen.ui, bagOfMeat(2), hud);
  // PartnerMenu::update publishes the open bag again in the same tick.
  dwe::screens::publish(*screen.ui, bagOfMeat(3), dwe::screens::BagRevisionSetting);
  screen.frames(3);
  for (int step = 0; step < 6; ++step) {
    battle.step();
  }
  BattleView later = guest.see(battle, ally, names);
  later.bagOpen = true;
  screen.showHud(later);
  screen.frames(10);
  CHECK(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
  CHECK(screen.ui->focusedElementId(dwe::app::BattleDocument).empty());
  CHECK_FALSE(screen.ui->focusedElementId(dwe::app::PartnerMenuDocument).empty());
  CHECK(std::get<bool>(screen.ui->setting(dwe::screens::BagOpenSetting)));
  CHECK(screen.ui->elementShown(dwe::app::PartnerMenuDocument, "throw-hint"));
  CHECK_FALSE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
  BattleView picked = guest.see(battle, ally, names, dwe::game::battle::PartnerId);
  picked.bagOpen = true;
  screen.showHud(picked);
  screen.frames(2);
  CHECK(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
}

TEST_CASE("the ally a guest picked to throw to goes dark once its battle bag closes") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  dwe::app::CoopThrowPick target;
  target.pick(dwe::game::battle::PartnerId);
  BattleView picked = guest.see(battle, ally, names, target.lit());
  picked.bagOpen = true;
  screen.showHud(picked);
  dwe::app::showCoopHudBag(*screen.ui, bagOfMeat(2), picked);
  screen.frames(3);
  REQUIRE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
  REQUIRE(std::get<bool>(screen.ui->setting(dwe::app::BagThrowPickSetting)));

  dwe::app::closeCoopHudBag(*screen.ui, target);
  CHECK_FALSE(target.lit().has_value());
  screen.showHud(guest.see(battle, ally, names, target.lit()));
  screen.frames(3);
  CHECK_FALSE(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
  CHECK_FALSE(std::get<bool>(screen.ui->setting(dwe::app::BagThrowPickSetting)));
  CHECK_FALSE(screen.ui->elementHasClass(dwe::app::BattleDocument, "ally-0", "throw-target"));
}

TEST_CASE("a guest's item used after its bag closed still flies to the ally it picked") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleUi screen;
  dwe::app::CoopThrowPick target;
  const std::optional<std::size_t> host = dwe::app::coopNextThrowTarget(
      *guest.mirror.running(), *guest.mirror.role(), Guest, target.lit(), 1);
  REQUIRE(host == std::optional<std::size_t>{dwe::game::battle::PartnerId});
  target.pick(host);

  // partner_menu/slots.lua closes the bag and only then sends its Use.
  dwe::app::closeCoopHudBag(*screen.ui, target);
  CHECK_FALSE(target.lit().has_value());
  const auto thrown = guest.mirror.action(coop::BattleActionKind::ThrowItem, target.take(), "meat");
  REQUIRE(thrown);
  REQUIRE(guest.room.guest(Guest).send(coop::Message{*thrown}));
  guest.room.pump();
  const auto taken = receiveOf<coop::BattleAction>(guest.room.host(Guest));
  REQUIRE(taken);
  CHECK(taken->value == static_cast<std::int32_t>(dwe::game::battle::PartnerId) + 1);

  // The pick went with that throw: the next one flies to the guest's own partner.
  CHECK(target.take() == 0);
  target.pick(host);
  dwe::app::closeCoopHudBag(*screen.ui, target);
  target.reset();
  CHECK(target.take() == 0);
}

TEST_CASE("the host's battle closes a guest's field bag, never the bag of its battle HUD") {
  BattleUi screen;
  screen.ui->setSetting(dwe::app::PartnerMenuContextSetting, std::string{});
  screen.ui->show(dwe::app::PartnerMenuDocument, true);
  dwe::app::closeFieldBag(*screen.ui);
  CHECK_FALSE(screen.ui->isVisible(dwe::app::PartnerMenuDocument));

  screen.ui->setSetting(dwe::app::PartnerMenuContextSetting,
                        std::string{dwe::app::PartnerMenuBattleContext});
  screen.ui->show(dwe::app::PartnerMenuDocument, true);
  dwe::app::closeFieldBag(*screen.ui);
  CHECK(screen.ui->isVisible(dwe::app::PartnerMenuDocument));
}

TEST_CASE("a guest's battle HUD shows from the host's intro and leaves the end box to its own") {
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Intro) == dwe::app::IntroPhase);
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Fight) == dwe::app::FightPhase);
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Victory) == dwe::app::VictoryPhase);
  CHECK_FALSE(dwe::app::coopHudPhaseOf(coop::BattlePhase::End).has_value());
  CHECK_FALSE(dwe::app::coopHudPhaseOf(coop::BattlePhase::Closing).has_value());
}

TEST_CASE("a guest's ally rows name each partner's status as the host's rows do") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleView seen = guest.see(battle, ally, names);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().statusKey.empty());

  seen = guest.see(battle, ally, names, std::nullopt, [](coop::BattleFrame& frame) {
    frame.fighters.at(dwe::game::battle::PartnerId).status =
        static_cast<std::uint8_t>(dwe::game::battle::StatusEffect::Stun);
  });
  CHECK(seen.allies.front().statusKey ==
        dwe::game::battle::statusTextKey(dwe::game::battle::StatusEffect::Stun));
  const coop::BattleFrame sent = dwe::app::coopBattleFrameOf(battle, ally);
  for (std::size_t index = 0; index < sent.fighters.size(); ++index) {
    CHECK(sent.fighters[index].status == static_cast<std::uint8_t>(dwe::screens::shownStatusOf(
                                             battle.state().fighters.at(index).status)));
  }
}

TEST_CASE("the Use of a guest's battle bag is a throw, even when its bag has already closed") {
  CHECK(dwe::app::coopHudThrownSlot(2.0) == std::optional<std::size_t>{2});
  CHECK(dwe::app::coopHudThrownSlot(0.0) == std::optional<std::size_t>{0});
  CHECK_FALSE(dwe::app::coopHudThrownSlot({}).has_value());
  using dwe::contract::CommandId;
  using Commands = dwe::app::GuestBattleCommands;
  CHECK(dwe::app::routeHas<Commands>(CommandId::BagUse));
  CHECK(dwe::app::routeHas<Commands>(CommandId::BattleThrow));
  CHECK_FALSE(dwe::app::routeHas<Commands>(CommandId::BagDrop));
}

TEST_CASE("a guest's end box says how the battle ended and whom it waits on") {
  CHECK(dwe::app::coopOutcomeName(std::nullopt).empty());
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Victory) == "victory");
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Fled) == "fled");
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Defeat) == "defeat");

  BattleUi screen;
  auto asset = dwe::assets::AssetId::parse("ui/coop_battle/document");
  REQUIRE(asset.has_value());
  REQUIRE(screen.ui->loadDocument(dwe::app::CoopBattleDocument, *asset).has_value());
  const auto showEnd = [&](std::string_view role, std::string_view outcome, bool waiting) {
    dwe::screens::publish(*screen.ui,
                          {{.name = "coop_battle.shown", .value = true},
                           {.name = "coop_battle.role", .value = std::string{role}},
                           {.name = "coop_battle.phase", .value = std::string{"end"}},
                           {.name = "coop_battle.outcome", .value = std::string{outcome}},
                           {.name = "coop_battle.waiting", .value = waiting},
                           {.name = "coop_battle.starter.name", .value = std::string{"Rivarux"}}},
                          dwe::app::CoopBattleRevisionSetting);
    screen.ui->show(dwe::app::CoopBattleDocument, true);
    screen.frames(2);
  };
  const auto text = [&](std::string_view element) {
    return screen.ui->elementText(dwe::app::CoopBattleDocument, element);
  };
  showEnd("helper", "defeat", true);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_defeat"));
  CHECK(text("title") != screen.texts->text("coop_battle.title_helper"));
  CHECK(text("phase").find("Rivarux") != std::string::npos);
  CHECK_FALSE(screen.ui->elementShown(dwe::app::CoopBattleDocument, "close"));

  showEnd("ally", "victory", true);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_victory"));

  showEnd("starter", "defeat", false);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_defeat"));
  CHECK(screen.ui->elementShown(dwe::app::CoopBattleDocument, "close"));
}

TEST_CASE("a guest's strip names its partner's techniques and finisher as the host's does") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  for (const BattleSystemId system : {BattleSystemId::Classic, BattleSystemId::Folder}) {
    CAPTURE(static_cast<int>(system));
    Battle battle = allyBattle(system);
    const FighterId ally = battle.state().allies.front().id;
    GuestSide guest;
    guest.begin(beginOf(battle));
    const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
    const BattleView seen = guest.see(battle, ally, names);
    REQUIRE(seen.menu.size() == host.menu.size());
    CHECK(std::ranges::any_of(host.menu, [](const dwe::screens::CommandEntry& entry) {
      return entry.command == dwe::game::battle::Command::Finisher;
    }));
    for (std::size_t index = 0; index < host.menu.size(); ++index) {
      CAPTURE(index);
      CHECK(seen.menu[index].labelKey == host.menu[index].labelKey);
    }
  }
}

TEST_CASE("a guest's strip stays the host's while its partner lies fallen") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  BattleSetup setup =
      battle_test::duel(battle_test::evenStats(900, 100), battle_test::evenStats(700, 400),
                        {"punch", "shot", "", "big_finish"});
  setup.system = BattleSystemId::Folder;
  setup.allies.push_back(
      {.partner = battle_test::fighterWith("buddy", battle_test::evenStats(800, 10),
                                           {"punch", "shot", "", "big_finish"}, {.x = 0, .z = 400}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = Guest});
  setup.allies.back().partner.hp = 1;
  Battle battle = battle_test::startBattle(std::move(setup), 9);
  const FighterId ally = battle.state().allies.front().id;
  for (int step = 0; step < 6000 && !battle.state().fighters[ally].fainted; ++step) {
    battle.step();
  }
  REQUIRE(battle.state().fighters[ally].fainted);
  GuestSide guest;
  guest.begin(beginOf(battle));
  const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  const BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.folder.has_value());
  REQUIRE(seen.folder.has_value());
  CHECK_FALSE(host.folder->targetKey.empty());
  CHECK(seen.folder == host.folder);
  REQUIRE(seen.menu.size() == host.menu.size());
  for (std::size_t index = 0; index < host.menu.size(); ++index) {
    CAPTURE(index);
    CHECK(seen.menu[index].labelKey == host.menu[index].labelKey);
  }
}

TEST_CASE("an ally whose player left runs off, then no HUD lists it nor takes its items") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  constexpr coop::PlayerId Leaver = 2;
  BattleSetup setup =
      battle_test::duel(battle_test::evenStats(400, 100), battle_test::evenStats(400, 100));
  for (const coop::PlayerId owner : {Guest, Leaver}) {
    setup.allies.push_back(
        {.partner = battle_test::fighterWith("buddy", battle_test::evenStats(400, 100), {"punch"},
                                             {.x = 300, .z = 0}),
         .condition =
             {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
         .tamer = {.x = 300, .z = -800},
         .owner = owner});
  }
  Battle battle = battle_test::startBattle(std::move(setup), 5);
  const FighterId own = battle.state().allies.front().id;
  const FighterId leaver = battle.state().allies.back().id;
  coop::BattleBegin begin = beginOf(battle);
  begin.allies = {Guest, Leaver};
  GuestSide guest;
  guest.begin(begin);
  REQUIRE(guest.see(battle, own, names).allies.size() == 2);
  const coop::BattleRole role = *guest.mirror.role();
  CHECK(dwe::app::coopNextThrowTarget(*guest.mirror.running(), role, Guest,
                                      dwe::game::battle::PartnerId, 1,
                                      guest.mirror.frame()->fighters) == leaver);

  dwe::app::withdrawCoopAlly(battle, leaver);
  while (!battle.finished() && !battle.state().fighters[leaver].gone() &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE_FALSE(battle.finished());
  REQUIRE(battle.state().fighters[leaver].departure == dwe::game::battle::Departure::Fled);
  const BattleView seen = guest.see(battle, own, names);
  CHECK(guest.mirror.frame()->fighters.at(leaver).ranOff);
  CHECK_FALSE(guest.mirror.frame()->fighters.at(own).ranOff);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().id == dwe::game::battle::PartnerId);
  CHECK_FALSE(dwe::app::coopNextThrowTarget(*guest.mirror.running(), role, Guest,
                                            dwe::game::battle::PartnerId, 1,
                                            guest.mirror.frame()->fighters)
                  .has_value());
  const BattleView host = dwe::screens::battleViewOf(battle, names);
  REQUIRE(host.allies.size() == 1);
  CHECK(host.allies.front().nameKey == names.species("buddy"));
}

TEST_CASE("a guest away from the host's battle takes off its beaten enemies once back on its map") {
  const coop::BattleEnd end{.battle = 3,
                            .outcome = coop::BattleOutcome::Victory,
                            .leftMap = {4, -2, 7},
                            .bits = 0,
                            .spoils = std::nullopt};
  CHECK(dwe::app::coopBeatenNpcsHere(end, "canyon", "canyon") == std::vector<std::size_t>{4, 7});
  CHECK(dwe::app::coopBeatenNpcsHere(end, "canyon", "forest").empty());
  CHECK(dwe::app::coopBeatenNpcsHere(end, "", "").empty());
}
